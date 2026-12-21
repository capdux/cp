// packages/nodemailer/src/dkim_verify.cp
// RFC 6376 DKIM verification, simple canonicalization, tag-list parser,
// DNS TXT public-key record parser, body length (`l=`) support, and
// RFC 8601 Authentication-Results header formatter.

import { trim } from "cap:ascii";
import { base64Encode } from "./encoding_codecs.cp";
import { parseDkimMessage, canonicalizeBodyRelaxed } from "./dkim.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// RFC 6376 Section 3.4.3 Simple body canonicalization:
/// ignore all empty lines at the end of the body; empty body becomes "\r\n".
pub fn canonicalizeBodySimple(alloc: std.mem.Allocator, body: []const u8): ![]u8 {
    let norm = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < body.len) {
        if (body[i] == '\r') {
            try norm.appendSlice("\r\n");
            if (i + 1 < body.len and body[i + 1] == '\n') i += 2 else i += 1;
        } else if (body[i] == '\n') {
            try norm.appendSlice("\r\n");
            i += 1;
        } else {
            try norm.appendByte(body[i]);
            i += 1;
        }
    }

    let end = norm.items.len;
    while (end >= 4 and norm.items[end - 4] == '\r' and norm.items[end - 3] == '\n' and
        norm.items[end - 2] == '\r' and norm.items[end - 1] == '\n')
    {
        end -= 2;
    }
    if (end == 0) return try unsafe { alloc.dupe(u8, "\r\n") };
    if (end < 2 or norm.items[end - 2] != '\r' or norm.items[end - 1] != '\n') {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(norm.items[0..end]);
        try out.appendSlice("\r\n");
        return try out.toOwnedSlice();
    }
    return try unsafe { alloc.dupe(u8, norm.items[0..end]) };
}

pub fn computeBodyHashWithLimit(
    alloc: std.mem.Allocator,
    body: []const u8,
    relaxed: bool,
    body_length_limit: usize?,
): ![]u8 {
    const canon = if (relaxed)
        try canonicalizeBodyRelaxed(alloc, body)
    else
        try canonicalizeBodySimple(alloc, body);
    defer { unsafe { alloc.free(canon); } }

    const slice = if (lim := body_length_limit) canon[0..@min(lim, canon.len)] else canon;
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(slice, &digest, .{});
    return try base64Encode(alloc, digest[0..]);
}

pub const ParsedDkimSignature = struct {
    version: []u8,
    algorithm: []u8,
    canonicalization: []u8,
    domain: []u8,
    selector: []u8,
    body_hash: []u8,
    signature: []u8,
    signed_headers: []u8,
    timestamp: i64? = null,
    expiration: i64? = null,
    body_length: usize? = null,
    identity: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.version); }
        unsafe { alloc.free(_.algorithm); }
        unsafe { alloc.free(_.canonicalization); }
        unsafe { alloc.free(_.domain); }
        unsafe { alloc.free(_.selector); }
        unsafe { alloc.free(_.body_hash); }
        unsafe { alloc.free(_.signature); }
        unsafe { alloc.free(_.signed_headers); }
        if (id := _.identity) unsafe { alloc.free(id); }
    }

    pub fn isBodyRelaxed(): bool {
        if (sl := std.mem.indexOfScalar(u8, _.canonicalization, '/')) {
            return std.ascii.eqlIgnoreCase(_.canonicalization[sl + 1 ..], "relaxed");
        }
        return false;
    }

    pub fn isHeaderRelaxed(): bool {
        if (sl := std.mem.indexOfScalar(u8, _.canonicalization, '/')) {
            return std.ascii.eqlIgnoreCase(_.canonicalization[0..sl], "relaxed");
        }
        return std.ascii.eqlIgnoreCase(_.canonicalization, "relaxed");
    }

    pub fn isExpired(now_sec: i64): bool {
        if (exp := _.expiration) return now_sec > exp;
        return false;
    }
};

/// Parse a `DKIM-Signature` header value into structured RFC 6376 tags.
pub fn parseDkimSignature(alloc: std.mem.Allocator, header_val: []const u8): !ParsedDkimSignature {
    let sig = ParsedDkimSignature{
        version: try unsafe { alloc.dupe(u8, "") },
        algorithm: try unsafe { alloc.dupe(u8, "") },
        canonicalization: try unsafe { alloc.dupe(u8, "simple/simple") },
        domain: try unsafe { alloc.dupe(u8, "") },
        selector: try unsafe { alloc.dupe(u8, "") },
        body_hash: try unsafe { alloc.dupe(u8, "") },
        signature: try unsafe { alloc.dupe(u8, "") },
        signed_headers: try unsafe { alloc.dupe(u8, "") },
        timestamp: null,
        expiration: null,
        body_length: null,
        identity: null,
    };
    errdefer sig.deinit(alloc);

    let it = std.mem.splitScalar(u8, header_val, ';');
    while (tag_raw := it.next()) {
        const tag = trim(tag_raw);
        if (tag.len == 0) continue;
        const eq = std.mem.indexOfScalar(u8, tag, '=') orelse continue;
        const k = trim(tag[0..eq]);
        const v = trim(tag[eq + 1 ..]);
        if (std.mem.eql(u8, k, "v")) {
            unsafe { alloc.free(sig.version); }
            sig.version = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "a")) {
            unsafe { alloc.free(sig.algorithm); }
            sig.algorithm = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "c")) {
            unsafe { alloc.free(sig.canonicalization); }
            sig.canonicalization = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "d")) {
            unsafe { alloc.free(sig.domain); }
            sig.domain = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "s")) {
            unsafe { alloc.free(sig.selector); }
            sig.selector = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "bh")) {
            unsafe { alloc.free(sig.body_hash); }
            sig.body_hash = try stripAllWhitespace(alloc, v);
        } else if (std.mem.eql(u8, k, "b")) {
            unsafe { alloc.free(sig.signature); }
            sig.signature = try stripAllWhitespace(alloc, v);
        } else if (std.mem.eql(u8, k, "h")) {
            unsafe { alloc.free(sig.signed_headers); }
            sig.signed_headers = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "t")) {
            sig.timestamp = std.fmt.parseInt(i64, v, 10) catch null;
        } else if (std.mem.eql(u8, k, "x")) {
            sig.expiration = std.fmt.parseInt(i64, v, 10) catch null;
        } else if (std.mem.eql(u8, k, "l")) {
            sig.body_length = std.fmt.parseInt(usize, v, 10) catch null;
        } else if (std.mem.eql(u8, k, "i")) {
            if (old := sig.identity) unsafe { alloc.free(old); }
            sig.identity = try unsafe { alloc.dupe(u8, v) };
        }
    }
    return sig;
}

fn stripAllWhitespace(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (c of s) {
        if (c != ' ' and c != '\t' and c != '\r' and c != '\n') {
            try out.appendByte(c);
        }
    }
    return try out.toOwnedSlice();
}

pub const DkimDnsRecord = struct {
    version: []u8,
    key_type: []u8,
    public_key: []u8,
    testing: bool = false,
    strict_domain: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.version); }
        unsafe { alloc.free(_.key_type); }
        unsafe { alloc.free(_.public_key); }
    }

    pub fn isRevoked(): bool {
        return _.public_key.len == 0;
    }
};

/// Parse a DNS TXT record (`v=DKIM1; k=rsa; p=...; t=y:s`) for `<selector>._domainkey.<domain>`.
pub fn parseDkimDnsRecord(alloc: std.mem.Allocator, txt: []const u8): !DkimDnsRecord {
    let rec = DkimDnsRecord{
        version: try unsafe { alloc.dupe(u8, "DKIM1") },
        key_type: try unsafe { alloc.dupe(u8, "rsa") },
        public_key: try unsafe { alloc.dupe(u8, "") },
        testing: false,
        strict_domain: false,
    };
    errdefer rec.deinit(alloc);

    let it = std.mem.splitScalar(u8, txt, ';');
    while (part_raw := it.next()) {
        const part = trim(part_raw);
        if (part.len == 0) continue;
        const eq = std.mem.indexOfScalar(u8, part, '=') orelse continue;
        const k = trim(part[0..eq]);
        const v = trim(part[eq + 1 ..]);
        if (std.mem.eql(u8, k, "v")) {
            unsafe { alloc.free(rec.version); }
            rec.version = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "k")) {
            unsafe { alloc.free(rec.key_type); }
            rec.key_type = try unsafe { alloc.dupe(u8, v) };
        } else if (std.mem.eql(u8, k, "p")) {
            unsafe { alloc.free(rec.public_key); }
            rec.public_key = try stripAllWhitespace(alloc, v);
        } else if (std.mem.eql(u8, k, "t")) {
            if (std.mem.indexOfScalar(u8, v, 'y') != null) rec.testing = true;
            if (std.mem.indexOfScalar(u8, v, 's') != null) rec.strict_domain = true;
        }
    }
    return rec;
}

pub fn verifyMessageBodyHash(alloc: std.mem.Allocator, raw_signed_msg: []const u8): !bool {
    let parsed = try parseDkimMessage(alloc, raw_signed_msg);
    defer parsed.deinit(alloc);

    for (hdr of parsed.headers.items) {
        if (std.ascii.eqlIgnoreCase(hdr.key, "dkim-signature")) {
            const colon = std.mem.indexOfScalar(u8, hdr.raw_line, ':') orelse continue;
            let sig = try parseDkimSignature(alloc, hdr.raw_line[colon + 1 ..]);
            defer sig.deinit(alloc);
            const computed_bh = try computeBodyHashWithLimit(alloc, parsed.body, sig.isBodyRelaxed(), sig.body_length);
            defer { unsafe { alloc.free(computed_bh); } }
            return std.mem.eql(u8, computed_bh, sig.body_hash);
        }
    }
    return false;
}

pub fn formatAuthenticationResults(
    alloc: std.mem.Allocator,
    authserv_id: []const u8,
    dkim_result: []const u8,
    domain: []const u8,
    selector: []const u8,
): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(authserv_id);
    try out.appendSlice("; dkim=");
    try out.appendSlice(dkim_result);
    try out.appendSlice(" header.d=");
    try out.appendSlice(domain);
    try out.appendSlice(" header.s=");
    try out.appendSlice(selector);
    return try out.toOwnedSlice();
}
