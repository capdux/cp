// utils.cp — Algorithm validation, HTTP request container, RFC 1123 date, and SSH fingerprint helpers
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, strEq, toLowerByte, toUpperByte, isDigit } from "cap:ascii";
import { findByteInBytes } from "cap:bin";
import { md5Raw, sha256Raw } from "cap:crypto";
import { encodeAlloc, Base64Variant } from "cap:base64";

pub const HEADER_AUTH: []const u8 = "authorization";
pub const HEADER_SIG: []const u8 = "signature";

pub enum HashAlgo {
    sha1,
    sha256,
    sha512,

    pub fn nameLower(): []const u8 {
        return switch (_) {
            .sha1 => "sha1",
            .sha256 => "sha256",
            .sha512 => "sha512",
        };
    }

    pub fn nameUpper(): []const u8 {
        return switch (_) {
            .sha1 => "SHA1",
            .sha256 => "SHA256",
            .sha512 => "SHA512",
        };
    }
}

pub enum KeyAlgo {
    hmac,
    rsa,
    dsa,
    ecdsa,
    ed25519,

    pub fn nameLower(): []const u8 {
        return switch (_) {
            .hmac => "hmac",
            .rsa => "rsa",
            .dsa => "dsa",
            .ecdsa => "ecdsa",
            .ed25519 => "ed25519",
        };
    }

    pub fn nameUpper(): []const u8 {
        return switch (_) {
            .hmac => "HMAC",
            .rsa => "RSA",
            .dsa => "DSA",
            .ecdsa => "ECDSA",
            .ed25519 => "ED25519",
        };
    }
}

pub struct AlgorithmSpec {
    pub key_algo: KeyAlgo,
    pub hash_algo: HashAlgo,

    pub fn formatLower(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{s}-{s}", .{ _.key_algo.nameLower(), _.hash_algo.nameLower() });
    }

    pub fn formatUpper(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{s}-{s}", .{ _.key_algo.nameUpper(), _.hash_algo.nameUpper() });
    }
}

pub error HttpSignatureError {
    InvalidAlgorithm,
    ExpiredRequest,
    InvalidHeader,
    InvalidParams,
    MissingHeader,
    StrictParsing,
    MissingKey,
    EmptyHeaders,
    UnsupportedAlgorithm,
    InvalidBase64,
    InvalidDate,
}

pub fn isHashAlgo(name: []const u8): bool {
    return eqIgnoreCase(name, "sha1") || eqIgnoreCase(name, "sha256") || eqIgnoreCase(name, "sha512");
}

pub fn isPkAlgo(name: []const u8): bool {
    return eqIgnoreCase(name, "rsa") || eqIgnoreCase(name, "dsa") || eqIgnoreCase(name, "ecdsa") || eqIgnoreCase(name, "ed25519");
}

pub fn validateAlgorithm(algorithm: []const u8): HttpSignatureError!AlgorithmSpec {
    const dash = findByteInBytes(algorithm, '-', 0) orelse return error.InvalidAlgorithm;
    if (findByteInBytes(algorithm, '-', dash + 1) != null) return error.InvalidAlgorithm;

    const k_str = algorithm[0..dash];
    const h_str = algorithm[dash + 1 ..];

    let key_algo: KeyAlgo = undefined;
    if (eqIgnoreCase(k_str, "hmac")) key_algo = .hmac
    else if (eqIgnoreCase(k_str, "rsa")) key_algo = .rsa
    else if (eqIgnoreCase(k_str, "dsa")) key_algo = .dsa
    else if (eqIgnoreCase(k_str, "ecdsa")) key_algo = .ecdsa
    else if (eqIgnoreCase(k_str, "ed25519")) key_algo = .ed25519
    else return error.InvalidAlgorithm;

    let hash_algo: HashAlgo = undefined;
    if (eqIgnoreCase(h_str, "sha1")) hash_algo = .sha1
    else if (eqIgnoreCase(h_str, "sha256")) hash_algo = .sha256
    else if (eqIgnoreCase(h_str, "sha512")) hash_algo = .sha512
    else return error.InvalidAlgorithm;

    return AlgorithmSpec { key_algo: key_algo, hash_algo: hash_algo };
}

pub fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) out[i] = toLowerByte(s[i]);
    return out;
}

pub fn toUpperAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) out[i] = toUpperByte(s[i]);
    return out;
}

pub struct HeaderEntry {
    pub name: []u8,
    pub value: []u8,
}

pub struct HttpRequest {
    pub method: []const u8 = "GET",
    pub url: []const u8 = "/",
    pub http_version: []const u8 = "1.1",
    pub headers: std.ArrayListUnmanaged(HeaderEntry) = .empty,

    pub static fn init(method: []const u8, url: []const u8): HttpRequest {
        return HttpRequest { method: method, url: url };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (h of _.headers.items) {
            unsafe { alloc.free(h.name); }
            unsafe { alloc.free(h.value); }
        }
        _.headers.deinit(alloc);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn hasHeader(name: []const u8): bool {
        return _.getHeader(name) != null;
    }

    pub fn setHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        const lower_name = try toLowerAlloc(alloc, name);
        errdefer { unsafe { alloc.free(lower_name); } }
        const dup_val = try unsafe { alloc.dupe(u8, value) };
        errdefer { unsafe { alloc.free(dup_val); } }
        for (i of 0.._.headers.items.len) {
            if (strEq(_.headers.items[i].name, lower_name)) {
                unsafe { alloc.free(_.headers.items[i].value); }
                unsafe { alloc.free(lower_name); }
                _.headers.items[i].value = dup_val;
                return;
            }
        }
        try _.headers.append(alloc, HeaderEntry { name: lower_name, value: dup_val });
    }
}

const WEEKDAYS: [7][]const u8 = ["Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"];
const MONTHS: [12][]const u8 = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];

fn isLeapYear(y: i64): bool {
    return (@mod(y, 4) == 0 && @mod(y, 100) != 0) || (@mod(y, 400) == 0);
}

fn daysInMonth(y: i64, m: usize): i64 {
    const table: [12]i64 = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
    if (m == 1 && isLeapYear(y)) return 29;
    return table[m];
}

pub fn formatRfc1123(alloc: std.mem.Allocator, epoch_sec: i64): ![]u8 {
    let days = @divFloor(epoch_sec, 86400);
    let rem = @mod(epoch_sec, 86400);
    const hour: u64 = @intCast(@divTrunc(rem, 3600));
    rem = @mod(rem, 3600);
    const minute: u64 = @intCast(@divTrunc(rem, 60));
    const second: u64 = @intCast(@mod(rem, 60));

    const wday: usize = @intCast(@mod(days, 7));
    let year: i64 = 1970;
    while (days < 0) {
        year -= 1;
        days += if (isLeapYear(year)) @as(i64, 366) else @as(i64, 365);
    }
    while (true) {
        const yd: i64 = if (isLeapYear(year)) 366 else 365;
        if (days < yd) break;
        days -= yd;
        year += 1;
    }
    let month: usize = 0;
    while (month < 12) {
        const md = daysInMonth(year, month);
        if (days < md) break;
        days -= md;
        month += 1;
    }
    const day: u64 = @intCast(days + 1);
    return try std.fmt.allocPrint(alloc, "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT", .{
        WEEKDAYS[wday], day, MONTHS[month], @as(u64, @intCast(year)), hour, minute, second,
    });
}

fn parseMonthName(s: []const u8): usize? {
    for (i of 0..12) {
        if (eqIgnoreCase(s, MONTHS[i])) return @as(usize, @intCast(i));
    }
    return null;
}

pub fn parseRfc1123(date_str: []const u8): i64? {
    const trimmed = std.mem.trim(u8, date_str, " \t");
    if (trimmed.len < 25) return null;
    const comma = findByteInBytes(trimmed, ',', 0) orelse return null;
    const rest = std.mem.trim(u8, trimmed[comma + 1 ..], " ");
    let it = std.mem.tokenizeScalar(u8, rest, ' ');
    const day_s = it.next() orelse return null;
    const mon_s = it.next() orelse return null;
    const year_s = it.next() orelse return null;
    const time_s = it.next() orelse return null;

    const day = std.fmt.parseInt(i64, day_s, 10) catch return null;
    const month = parseMonthName(mon_s) orelse return null;
    const year = std.fmt.parseInt(i64, year_s, 10) catch return null;
    if (time_s.len != 8 || time_s[2] != ':' || time_s[5] != ':') return null;
    const hour = std.fmt.parseInt(i64, time_s[0..2], 10) catch return null;
    const minute = std.fmt.parseInt(i64, time_s[3..5], 10) catch return null;
    const second = std.fmt.parseInt(i64, time_s[6..8], 10) catch return null;
    if (day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return null;

    let total_days: i64 = 0;
    if (year >= 1970) {
        let y: i64 = 1970;
        while (y < year) { total_days += if (isLeapYear(y)) @as(i64, 366) else @as(i64, 365); y += 1; }
    } else {
        let y: i64 = year;
        while (y < 1970) { total_days -= if (isLeapYear(y)) @as(i64, 366) else @as(i64, 365); y += 1; }
    }
    for (m of 0..month) total_days += daysInMonth(year, m);
    total_days += day - 1;
    return total_days * 86400 + hour * 3600 + minute * 60 + second;
}

pub fn sshKeyFingerprint(alloc: std.mem.Allocator, ssh_key_blob: []const u8, use_sha256: bool): ![]u8 {
    if (use_sha256) {
        let digest: [32]u8 = undefined;
        sha256Raw(&digest, ssh_key_blob);
        const b64 = try encodeAlloc(alloc, &digest, Base64Variant.StandardNoPad);
        defer { unsafe { alloc.free(b64); } }
        return try std.fmt.allocPrint(alloc, "SHA256:{s}", .{b64});
    }
    let digest: [16]u8 = undefined;
    md5Raw(&digest, ssh_key_blob);
    let out = OwnedBytes.init(alloc);
    for (i of 0..16) {
        if (i > 0) try out.appendByte(':');
        let hex_buf: [2]u8 = undefined;
        const hex = std.fmt.bufPrint(&hex_buf, "{x:0>2}", .{digest[i]}) catch unreachable;
        try out.appendSlice(hex);
    }
    return try out.toOwnedSlice();
}
