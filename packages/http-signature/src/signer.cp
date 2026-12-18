// signer.cp — Joyent HTTP Signature RequestSigner, FormatAuthz, and signRequest
const std = @import("std");
import { eqIgnoreCase, strEq } from "cap:ascii";
import { hmacSha256Raw, hmacSha512Raw } from "cap:crypto";
import { encodeAlloc, Base64Variant } from "cap:base64";
import {
    HEADER_SIG,
    HashAlgo,
    AlgorithmSpec,
    HttpRequest,
    HttpSignatureError,
    validateAlgorithm,
    toLowerAlloc,
    formatRfc1123,
} from "./utils.cp";

pub struct AuthzParams {
    pub key_id: ([]const u8)? = null,
    pub algorithm: ([]const u8)? = null,
    pub created: i64? = null,
    pub expires: i64? = null,
    pub opaque_val: ([]const u8)? = null,
    pub headers: ([]const u8)? = null,
    pub signature: ([]const u8)? = null,
}

fn appendStrParam(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), prefix: *[]const u8, name: []const u8, val: ([]const u8)?): !void {
    const v = val orelse return;
    try out.appendSlice(alloc, prefix.*);
    try out.appendSlice(alloc, name);
    try out.appendSlice(alloc, "=\"");
    try out.appendSlice(alloc, v);
    try out.append(alloc, '"');
    prefix.* = ",";
}

fn appendIntParam(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), prefix: *[]const u8, name: []const u8, val: i64?): !void {
    const v = val orelse return;
    let buf: [32]u8 = undefined;
    const ns = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
    try out.appendSlice(alloc, prefix.*);
    try out.appendSlice(alloc, name);
    try out.append(alloc, '=');
    try out.appendSlice(alloc, ns);
    prefix.* = ",";
}

pub fn formatAuthz(alloc: std.mem.Allocator, initial_prefix: []const u8, params: AuthzParams): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let pfx: []const u8 = initial_prefix;
    try appendStrParam(alloc, &out, &pfx, "keyId", params.key_id);
    try appendStrParam(alloc, &out, &pfx, "algorithm", params.algorithm);
    try appendIntParam(alloc, &out, &pfx, "created", params.created);
    try appendIntParam(alloc, &out, &pfx, "expires", params.expires);
    try appendStrParam(alloc, &out, &pfx, "opaque", params.opaque_val);
    try appendStrParam(alloc, &out, &pfx, "headers", params.headers);
    try appendStrParam(alloc, &out, &pfx, "signature", params.signature);
    return try out.toOwnedSlice(alloc);
}

pub fn signHmacBase64(alloc: std.mem.Allocator, hash_algo: HashAlgo, secret: []const u8, data: []const u8): ![]u8 {
    switch (hash_algo) {
        .sha256 => {
            let mac: [32]u8 = undefined;
            hmacSha256Raw(&mac, secret, data);
            return try encodeAlloc(alloc, &mac, Base64Variant.Standard);
        },
        .sha512 => {
            let mac: [64]u8 = undefined;
            hmacSha512Raw(&mac, secret, data);
            return try encodeAlloc(alloc, &mac, Base64Variant.Standard);
        },
        .sha1 => {
            let mac: [20]u8 = undefined;
            std.crypto.auth.hmac.HmacSha1.create(&mac, data, secret);
            return try encodeAlloc(alloc, &mac, Base64Variant.Standard);
        },
    }
}

pub struct SignerOptions {
    pub key_id: []const u8,
    pub key: []const u8,
    pub algorithm: []const u8 = "hmac-sha256",
    pub opaque_val: ([]const u8)? = null,
}

pub struct RequestSigner {
    pub alg: AlgorithmSpec,
    pub key_id: []u8,
    pub key: []u8,
    pub opaque_val: ([]u8)? = null,
    pub headers: std.ArrayListUnmanaged([]u8) = .empty,
    pub lines: std.ArrayListUnmanaged([]u8) = .empty,
    pub created: i64? = null,
    pub expires: i64? = null,

    pub static fn init(alloc: std.mem.Allocator, opts: SignerOptions): !RequestSigner {
        if (opts.key.len == 0) return error.MissingKey;
        const spec = try validateAlgorithm(opts.algorithm);
        if (spec.key_algo != .hmac) return error.UnsupportedAlgorithm;
        const kid = try alloc.dupe(u8, opts.key_id);
        errdefer alloc.free(kid);
        const k = try alloc.dupe(u8, opts.key);
        errdefer alloc.free(k);
        const op: ([]u8)? = if (o := opts.opaque_val) try alloc.dupe(u8, o) else null;
        return RequestSigner { alg: spec, key_id: kid, key: k, opaque_val: op };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.key_id);
        alloc.free(_.key);
        if (op := _.opaque_val) { alloc.free(op); }
        for (h of _.headers.items) alloc.free(h);
        _.headers.deinit(alloc);
        for (l of _.lines.items) alloc.free(l);
        _.lines.deinit(alloc);
    }

    pub fn writeHeader(*_, alloc: std.mem.Allocator, header: []const u8, value: []const u8): !void {
        const lower = try toLowerAlloc(alloc, header);
        errdefer alloc.free(lower);
        const line = try std.fmt.allocPrint(alloc, "{s}: {s}", .{ lower, value });
        errdefer alloc.free(line);
        try _.headers.append(alloc, lower);
        try _.lines.append(alloc, line);
    }

    pub fn writeDateHeader(*_, alloc: std.mem.Allocator, epoch_sec: i64): ![]u8 {
        const formatted = try formatRfc1123(alloc, epoch_sec);
        errdefer alloc.free(formatted);
        try _.writeHeader(alloc, "date", formatted);
        return formatted;
    }

    pub fn writeTarget(*_, alloc: std.mem.Allocator, method: []const u8, path: []const u8): !void {
        const lower_m = try toLowerAlloc(alloc, method);
        defer alloc.free(lower_m);
        const target = try std.fmt.allocPrint(alloc, "{s} {s}", .{ lower_m, path });
        defer alloc.free(target);
        try _.writeHeader(alloc, "(request-target)", target);
    }

    pub fn buildSigningString(alloc: std.mem.Allocator): ![]u8 {
        if (_.lines.items.len == 0) return error.EmptyHeaders;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (i of 0.._.lines.items.len) {
            if (i > 0) try out.append(alloc, '\n');
            try out.appendSlice(alloc, _.lines.items[i]);
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn sign(alloc: std.mem.Allocator): ![]u8 {
        if (_.headers.items.len == 0) return error.EmptyHeaders;
        const data = try _.buildSigningString(alloc);
        defer alloc.free(data);
        const sig = try signHmacBase64(alloc, _.alg.hash_algo, _.key, data);
        defer alloc.free(sig);
        const alg_str = try _.alg.formatLower(alloc);
        defer alloc.free(alg_str);
        let hdrs_joined: std.ArrayListUnmanaged(u8) = .empty;
        defer hdrs_joined.deinit(alloc);
        for (i of 0.._.headers.items.len) {
            if (i > 0) try hdrs_joined.append(alloc, ' ');
            try hdrs_joined.appendSlice(alloc, _.headers.items[i]);
        }
        return try formatAuthz(alloc, "Signature ", AuthzParams {
            key_id: _.key_id,
            algorithm: alg_str,
            created: _.created,
            expires: _.expires,
            opaque_val: _.opaque_val,
            headers: hdrs_joined.items,
            signature: sig,
        });
    }
}

pub fn createSigner(alloc: std.mem.Allocator, opts: SignerOptions): !RequestSigner {
    return try RequestSigner.init(alloc, opts);
}

pub struct SignOptions {
    pub key_id: []const u8,
    pub key: []const u8,
    pub algorithm: []const u8 = "hmac-sha256",
    pub opaque_val: ([]const u8)? = null,
    pub headers: ([]const []const u8)? = null,
    pub http_version: []const u8 = "1.1",
    pub authorization_header_name: ([]const u8)? = null,
    pub strict: bool = false,
    pub expires_in: i64 = 60,
    pub now_sec: i64? = null,
}

pub fn signRequest(alloc: std.mem.Allocator, request: *HttpRequest, opts: SignOptions): ![]u8 {
    if (opts.key.len == 0) return error.MissingKey;
    const spec = try validateAlgorithm(opts.algorithm);
    if (spec.key_algo != .hmac) return error.UnsupportedAlgorithm;

    const now_sec: i64 = opts.now_sec ?? @as(i64, @intCast(std.Io.Clock.real.now(std.Io.Threaded.global_single_threaded.io()).toSeconds()));
    if (!request.hasHeader("date")) {
        const date_str = try formatRfc1123(alloc, now_sec);
        defer alloc.free(date_str);
        try request.setHeader(alloc, "date", date_str);
    }

    const default_headers: [1][]const u8 = ["date"];
    const hdrs: []const []const u8 = opts.headers ?? &default_headers;

    let params = AuthzParams { key_id: opts.key_id, opaque_val: opts.opaque_val };
    const alg_lower = try spec.formatLower(alloc);
    defer alloc.free(alg_lower);
    params.algorithm = alg_lower;

    let signing: std.ArrayListUnmanaged(u8) = .empty;
    defer signing.deinit(alloc);

    for (i of 0..hdrs.len) {
        const h = try toLowerAlloc(alloc, hdrs[i]);
        defer alloc.free(h);

        if (strEq(h, "request-line")) {
            if (opts.strict) return error.StrictParsing;
            try signing.appendSlice(alloc, request.method);
            try signing.append(alloc, ' ');
            try signing.appendSlice(alloc, request.url);
            try signing.appendSlice(alloc, " HTTP/");
            try signing.appendSlice(alloc, opts.http_version);
        } else if (strEq(h, "(request-target)")) {
            const lower_m = try toLowerAlloc(alloc, request.method);
            defer alloc.free(lower_m);
            try signing.appendSlice(alloc, "(request-target): ");
            try signing.appendSlice(alloc, lower_m);
            try signing.append(alloc, ' ');
            try signing.appendSlice(alloc, request.url);
        } else if (strEq(h, "(keyid)")) {
            try signing.appendSlice(alloc, "(keyid): ");
            try signing.appendSlice(alloc, opts.key_id);
        } else if (strEq(h, "(algorithm)")) {
            try signing.appendSlice(alloc, "(algorithm): ");
            try signing.appendSlice(alloc, alg_lower);
        } else if (strEq(h, "(opaque)")) {
            const op = opts.opaque_val orelse return error.MissingHeader;
            if (op.len == 0) return error.MissingHeader;
            try signing.appendSlice(alloc, "(opaque): ");
            try signing.appendSlice(alloc, op);
        } else if (strEq(h, "(created)")) {
            params.created = now_sec;
            let nbuf: [32]u8 = undefined;
            const ns = std.fmt.bufPrint(&nbuf, "{d}", .{now_sec}) catch unreachable;
            try signing.appendSlice(alloc, "(created): ");
            try signing.appendSlice(alloc, ns);
        } else if (strEq(h, "(expires)")) {
            const exp = now_sec + opts.expires_in;
            params.expires = exp;
            let nbuf: [32]u8 = undefined;
            const ns = std.fmt.bufPrint(&nbuf, "{d}", .{exp}) catch unreachable;
            try signing.appendSlice(alloc, "(expires): ");
            try signing.appendSlice(alloc, ns);
        } else {
            const val = request.getHeader(h) orelse return error.MissingHeader;
            if (val.len == 0) return error.MissingHeader;
            try signing.appendSlice(alloc, h);
            try signing.appendSlice(alloc, ": ");
            try signing.appendSlice(alloc, val);
        }
        if (i + 1 < hdrs.len) try signing.append(alloc, '\n');
    }

    const sig = try signHmacBase64(alloc, spec.hash_algo, opts.key, signing.items);
    defer alloc.free(sig);
    params.signature = sig;

    let joined_hdrs: std.ArrayListUnmanaged(u8) = .empty;
    defer joined_hdrs.deinit(alloc);
    if (opts.headers != null) {
        for (i of 0..hdrs.len) {
            if (i > 0) try joined_hdrs.append(alloc, ' ');
            const lh = try toLowerAlloc(alloc, hdrs[i]);
            defer alloc.free(lh);
            try joined_hdrs.appendSlice(alloc, lh);
        }
        params.headers = joined_hdrs.items;
    }

    const authz_name: []const u8 = opts.authorization_header_name ?? "Authorization";
    const prefix: []const u8 = if (eqIgnoreCase(authz_name, HEADER_SIG)) "" else "Signature ";
    const header_val = try formatAuthz(alloc, prefix, params);
    errdefer alloc.free(header_val);
    try request.setHeader(alloc, authz_name, header_val);
    return header_val;
}
