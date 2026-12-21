// packages/unenv/src/util_crypto.cp
// Node.js `crypto` (randomUUID, randomBytes, SHA-256/SHA-512/SHA-1/MD5, HMAC,
// timingSafeEqual) and `util` (MIMEType, MIMEParams, format, TextEncoder/Decoder,
// util/types predicates) shims.

import { ctEqual } from "cap:bin";
import { trim } from "cap:ascii";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// --- crypto (runtime/node/crypto) ---

pub fn timingSafeEqual(a: []const u8, b: []const u8): !bool {
    if (a.len != b.len) return error.LengthMismatch;
    return ctEqual(a, b);
}

pub fn fillRandomBytes(seed: u64, buf: []u8) {
    let state: u64 = seed ^ 0xA0761D6478BD642F;
    if (state == 0) state = 0xE7037ED1A0B428DB;
    for (i of 0..buf.len) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        buf[i] = @truncate(state);
    }
}

pub fn randomUUID(alloc: std.mem.Allocator, seed: u64): ![]u8 {
    let b: [16]u8 = undefined;
    fillRandomBytes(seed, b[0..]);
    b[6] = (b[6] & 0x0F) | 0x40; // UUID v4
    b[8] = (b[8] & 0x3F) | 0x80; // RFC 4122 variant

    const hex = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, 36) };
    let pos: usize = 0;
    for (i of 0..16) {
        if (i == 4 or i == 6 or i == 8 or i == 10) {
            out[pos] = '-';
            pos += 1;
        }
        out[pos] = hex[b[i] >> 4];
        out[pos + 1] = hex[b[i] & 0x0F];
        pos += 2;
    }
    return out;
}

pub const HashAlgorithm = enum(u8) {
    sha256 = 0,
    sha512 = 1,
    sha1 = 2,
    md5 = 3,

    pub fn fromName(name: []const u8): HashAlgorithm? {
        if (std.ascii.eqlIgnoreCase(name, "sha256") or std.ascii.eqlIgnoreCase(name, "sha-256")) return .sha256;
        if (std.ascii.eqlIgnoreCase(name, "sha512") or std.ascii.eqlIgnoreCase(name, "sha-512")) return .sha512;
        if (std.ascii.eqlIgnoreCase(name, "sha1") or std.ascii.eqlIgnoreCase(name, "sha-1")) return .sha1;
        if (std.ascii.eqlIgnoreCase(name, "md5")) return .md5;
        return null;
    }
};

pub fn hashDigestHex(alloc: std.mem.Allocator, algo: HashAlgorithm, data: []const u8): ![]u8 {
    switch (algo) {
        .sha256 => {
            let d: [32]u8 = undefined;
            std.crypto.hash.sha2.Sha256.hash(data, &d, .{});
            return try bytesToHex(alloc, d[0..]);
        },
        .sha512 => {
            let d: [64]u8 = undefined;
            std.crypto.hash.sha2.Sha512.hash(data, &d, .{});
            return try bytesToHex(alloc, d[0..]);
        },
        .sha1 => {
            let d: [20]u8 = undefined;
            std.crypto.hash.Sha1.hash(data, &d, .{});
            return try bytesToHex(alloc, d[0..]);
        },
        .md5 => {
            let d: [16]u8 = undefined;
            std.crypto.hash.Md5.hash(data, &d, .{});
            return try bytesToHex(alloc, d[0..]);
        },
    }
}

pub fn hmacSha256Hex(alloc: std.mem.Allocator, key: []const u8, data: []const u8): ![]u8 {
    let mac: [32]u8 = undefined;
    std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, data, key);
    return try bytesToHex(alloc, mac[0..]);
}

pub fn bytesToHex(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    const hex = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, bytes.len * 2) };
    for (i of 0..bytes.len) {
        out[i * 2] = hex[bytes[i] >> 4];
        out[i * 2 + 1] = hex[bytes[i] & 0x0F];
    }
    return out;
}

// --- util (runtime/node/util) ---

pub const MimeParam = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
};

pub struct MIMEType {
    alloc: std.mem.Allocator,
    media_type: []u8,
    subtype: []u8,
    params: std.ArrayList(MimeParam),

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !MIMEType {
        let it = std.mem.splitScalar(u8, input, ';');
        const ess = trim(it.next() orelse return error.InvalidMimeType);
        const slash = std.mem.indexOfScalar(u8, ess, '/') orelse return error.InvalidMimeType;
        const raw_type = trim(ess[0..slash]);
        const raw_sub = trim(ess[slash + 1 ..]);
        if (raw_type.len == 0 or raw_sub.len == 0) return error.InvalidMimeType;

        let t = try unsafe { alloc.alloc(u8, raw_type.len) };
        errdefer { unsafe { alloc.free(t); } }
        for (i of 0..raw_type.len) t[i] = std.ascii.toLower(raw_type[i]);

        let s = try unsafe { alloc.alloc(u8, raw_sub.len) };
        errdefer { unsafe { alloc.free(s); } }
        for (i of 0..raw_sub.len) s[i] = std.ascii.toLower(raw_sub[i]);

        let mime = MIMEType{
            alloc: alloc,
            media_type: t,
            subtype: s,
            params: .empty,
        };
        errdefer mime.deinit();

        while (raw_p := it.next()) {
            const p = trim(raw_p);
            if (p.len == 0) continue;
            if (eq := std.mem.indexOfScalar(u8, p, '=')) {
                const pk = trim(p[0..eq]);
                let pv = trim(p[eq + 1 ..]);
                if (pv.len >= 2 and pv[0] == '"' and pv[pv.len - 1] == '"') {
                    pv = pv[1 .. pv.len - 1];
                }
                if (pk.len > 0) {
                    try mime.setParam(pk, pv);
                }
            }
        }
        return mime;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.media_type); }
        unsafe { _.alloc.free(_.subtype); }
        for (*p of _.params.items) p.deinit(_.alloc);
        _.params.deinit(_.alloc);
    }

    pub fn setParam(*_, key: []const u8, value: []const u8): !void {
        for (*p of _.params.items) {
            if (std.ascii.eqlIgnoreCase(p.key, key)) {
                unsafe { _.alloc.free(p.value); }
                p.value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
        }
        let k = try unsafe { _.alloc.alloc(u8, key.len) };
        errdefer { unsafe { _.alloc.free(k); } }
        for (i of 0..key.len) k[i] = std.ascii.toLower(key[i]);
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.params.append(_.alloc, .{ key: k, value: v });
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.ascii.eqlIgnoreCase(p.key, key)) return p.value;
        }
        return null;
    }

    pub fn essence(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(_.media_type);
        try out.appendByte('/');
        try out.appendSlice(_.subtype);
        return try out.toOwnedSlice();
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(_.media_type);
        try out.appendByte('/');
        try out.appendSlice(_.subtype);
        for (p of _.params.items) {
            try out.appendSlice(";");
            try out.appendSlice(p.key);
            try out.appendByte('=');
            try out.appendSlice(p.value);
        }
        return try out.toOwnedSlice();
    }
}

/// printf-style util.format supporting %s, %d, %i, %j, and %%.
pub fn utilFormat(alloc: std.mem.Allocator, fmt: []const u8, args: []const []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < fmt.len) {
        if (fmt[i] == '%' and i + 1 < fmt.len) {
            const spec = fmt[i + 1];
            if (spec == '%') {
                try out.appendByte('%');
                i += 2;
                continue;
            }
            if ((spec == 's' or spec == 'd' or spec == 'i' or spec == 'j' or spec == 'o' or spec == 'O') and arg_idx < args.len) {
                try out.appendSlice(args[arg_idx]);
                arg_idx += 1;
                i += 2;
                continue;
            }
        }
        try out.appendByte(fmt[i]);
        i += 1;
    }
    while (arg_idx < args.len) {
        try out.appendByte(' ');
        try out.appendSlice(args[arg_idx]);
        arg_idx += 1;
    }
    return try out.toOwnedSlice();
}

pub const ValueKind = enum(u8) {
    undefined_val = 0,
    null_val = 1,
    boolean_val = 2,
    number_val = 3,
    string_val = 4,
    date_val = 5,
    regexp_val = 6,
    uint8array_val = 7,
    arraybuffer_val = 8,
    promise_val = 9,
    map_val = 10,
    set_val = 11,
};

pub fn isDate(k: ValueKind): bool { return k == .date_val; }
pub fn isRegExp(k: ValueKind): bool { return k == .regexp_val; }
pub fn isUint8Array(k: ValueKind): bool { return k == .uint8array_val; }
pub fn isArrayBuffer(k: ValueKind): bool { return k == .arraybuffer_val; }
pub fn isPromise(k: ValueKind): bool { return k == .promise_val; }
pub fn isMap(k: ValueKind): bool { return k == .map_val; }
pub fn isSet(k: ValueKind): bool { return k == .set_val; }
