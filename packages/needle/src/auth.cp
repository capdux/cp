// HTTP Basic and Digest (RFC 2617) authentication header generators for needle.
import { eqIgnoreCase, trim } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct DigestChallenge {
    realm: []const u8 = "",
    nonce: []const u8 = "",
    qop: ([]const u8)? = null,
    opaque_val: ([]const u8)? = null,
    algorithm: ([]const u8)? = null,
}

/// Compute lowercase hex MD5 digest of `input`.
pub fn md5Hex(input: []const u8): [32]u8 {
    let digest: [16]u8 = undefined;
    std.crypto.hash.Md5.hash(input, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let out: [32]u8 = undefined;
    for (i of 0..16) {
        out[i * 2] = hex_chars[digest[i] >> 4];
        out[i * 2 + 1] = hex_chars[digest[i] & 0x0f];
    }
    return out;
}

/// Generate an HTTP Basic Authorization header value (`Basic <base64>`).
pub fn basicAuthHeader(allocator: std.mem.Allocator, user: []const u8, pass: ([]const u8)?): ![]u8 {
    const raw = if (p := pass)
        try std.fmt.allocPrint(allocator, "{s}:{s}", .{ user, p })
    else
        try unsafe { allocator.dupe(u8, user) };
    defer { unsafe { allocator.free(raw); } }

    const enc_len = std.base64.standard.Encoder.calcSize(raw.len);
    const enc = try unsafe { allocator.alloc(u8, enc_len) };
    defer { unsafe { allocator.free(enc); } }
    const b64 = std.base64.standard.Encoder.encode(enc, raw);
    return std.fmt.allocPrint(allocator, "Basic {s}", .{b64});
}

/// Parse a `WWW-Authenticate: Digest ...` challenge header into structured fields.
pub fn parseDigestChallenge(header: []const u8): DigestChallenge {
    let ch = DigestChallenge{};
    let rest = trim(header);
    if (rest.len >= 7 and eqIgnoreCase(rest[0..7], "Digest ")) {
        rest = trim(rest[7..]);
    }

    let i: usize = 0;
    while (i < rest.len) {
        while (i < rest.len and (rest[i] == ' ' or rest[i] == ',' or rest[i] == '\t')) {
            i += 1;
        }
        if (i >= rest.len) break;

        const key_start = i;
        while (i < rest.len and rest[i] != '=' and rest[i] != ',') {
            i += 1;
        }
        const key = trim(rest[key_start..i]);
        if (i >= rest.len or rest[i] != '=') {
            if (i < rest.len) i += 1;
            continue;
        }
        i += 1; // skip '='

        let val: []const u8 = "";
        if (i < rest.len and rest[i] == '"') {
            i += 1;
            const val_start = i;
            while (i < rest.len and rest[i] != '"') {
                i += 1;
            }
            val = rest[val_start..i];
            if (i < rest.len and rest[i] == '"') i += 1;
        } else {
            const val_start = i;
            while (i < rest.len and rest[i] != ',') {
                i += 1;
            }
            val = trim(rest[val_start..i]);
        }

        if (eqIgnoreCase(key, "realm")) {
            ch.realm = val;
        } else if (eqIgnoreCase(key, "nonce")) {
            ch.nonce = val;
        } else if (eqIgnoreCase(key, "qop")) {
            ch.qop = val;
        } else if (eqIgnoreCase(key, "opaque")) {
            ch.opaque_val = val;
        } else if (eqIgnoreCase(key, "algorithm")) {
            ch.algorithm = val;
        }
    }
    return ch;
}

/// Increment and zero-pad the Digest nonce-count (`nc`) to 8 hex/decimal digits.
pub fn updateNc(nc: u32): [8]u8 {
    let next = nc + 1;
    if (next > 99999999) next = 1;
    let buf: [8]u8 = undefined;
    * = std.fmt.bufPrint(&buf, "{d:0>8}", .{next}) catch unreachable;
    return buf;
}

/// Generate an HTTP Digest Authorization header for a given WWW-Authenticate challenge.
pub fn generateDigestHeader(
    allocator: std.mem.Allocator,
    www_authenticate: []const u8,
    user: []const u8,
    pass: []const u8,
    method: []const u8,
    path: []const u8,
    cnonce_override: ([]const u8)?,
    nc_val: u32,
): ![]u8 {
    const ch = parseDigestChallenge(www_authenticate);

    const a1_raw = try std.fmt.allocPrint(allocator, "{s}:{s}:{s}", .{ user, ch.realm, pass });
    defer { unsafe { allocator.free(a1_raw); } }
    const ha1 = md5Hex(a1_raw);

    let upper_method: [16]u8 = undefined;
    const mlen = @min(method.len, upper_method.len);
    for (i of 0..mlen) {
        upper_method[i] = std.ascii.toUpper(method[i]);
    }
    const a2_raw = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ upper_method[0..mlen], path });
    defer { unsafe { allocator.free(a2_raw); } }
    const ha2 = md5Hex(a2_raw);

    let out = OwnedBytes.init(allocator);

    if (qop_raw := ch.qop) {
        const qop = if (std.mem.indexOf(u8, qop_raw, "auth") != null) "auth" else qop_raw;
        const nc = updateNc(nc_val);
        const cnonce = cnonce_override orelse "0a4f113b";
        const resp_raw = try std.fmt.allocPrint(
            allocator,
            "{s}:{s}:{s}:{s}:{s}:{s}",
            .{ ha1[0..], ch.nonce, nc[0..], cnonce, qop, ha2[0..] },
        );
        defer { unsafe { allocator.free(resp_raw); } }
        const response_hash = md5Hex(resp_raw);

        const base = try std.fmt.allocPrint(
            allocator,
            "Digest username=\"{s}\", realm=\"{s}\", nonce=\"{s}\", uri=\"{s}\", qop={s}, nc={s}, cnonce=\"{s}\", response=\"{s}\"",
            .{ user, ch.realm, ch.nonce, path, qop, nc[0..], cnonce, response_hash[0..] },
        );
        defer { unsafe { allocator.free(base); } }
        try out.appendSlice(base);
    } else {
        const resp_raw = try std.fmt.allocPrint(allocator, "{s}:{s}:{s}", .{ ha1[0..], ch.nonce, ha2[0..] });
        defer { unsafe { allocator.free(resp_raw); } }
        const response_hash = md5Hex(resp_raw);

        const base = try std.fmt.allocPrint(
            allocator,
            "Digest username=\"{s}\", realm=\"{s}\", nonce=\"{s}\", uri=\"{s}\", response=\"{s}\"",
            .{ user, ch.realm, ch.nonce, path, response_hash[0..] },
        );
        defer { unsafe { allocator.free(base); } }
        try out.appendSlice(base);
    }

    if (op := ch.opaque_val) {
        const op_part = try std.fmt.allocPrint(allocator, ", opaque=\"{s}\"", .{op});
        defer { unsafe { allocator.free(op_part); } }
        try out.appendSlice(op_part);
    }

    return out.toOwnedSlice();
}

/// Dispatch Basic or Digest Authorization header generation from a `WWW-Authenticate` header.
pub fn getAuthHeader(
    allocator: std.mem.Allocator,
    www_authenticate: []const u8,
    user: []const u8,
    pass: []const u8,
    method: []const u8,
    path: []const u8,
): !([]u8)? {
    const trimmed = trim(www_authenticate);
    if (trimmed.len >= 6 and eqIgnoreCase(trimmed[0..6], "Digest")) {
        return try generateDigestHeader(allocator, trimmed, user, pass, method, path, null, 0);
    }
    if (trimmed.len >= 5 and eqIgnoreCase(trimmed[0..5], "Basic")) {
        return try basicAuthHeader(allocator, user, pass);
    }
    return null;
}
