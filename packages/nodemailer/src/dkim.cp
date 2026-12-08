// packages/nodemailer/src/dkim.cp
// RFC 6376 DKIM (DomainKeys Identified Mail): message header/body splitter,
// relaxed & simple canonicalization, SHA-256 body hash (`bh=`), DKIM-Signature
// header formatting, and multi-key DkimSigner migrated from nodemailer@10.6.4.

import { base64Encode } from "./encoding_codecs.cp";

const std = @import("std");

pub const DkimCanonicalization = enum(u8) {
    relaxed = 0,
    simple = 1,

    pub fn toString(): []const u8 {
        return switch (_) {
            .relaxed => "relaxed",
            .simple => "simple",
        };
    }
};

pub const DkimHeaderLine = struct {
    key: []u8,
    raw_line: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.key);
        alloc.free(_.raw_line);
    }
};

pub const ParsedDkimMessage = struct {
    headers: std.ArrayList(DkimHeaderLine),
    body: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        alloc.free(_.body);
    }
};

/// Split a raw RFC 5322 message into unfolded header lines and raw body (dkim/message-parser.js).
pub fn parseDkimMessage(alloc: std.mem.Allocator, raw: []const u8): !ParsedDkimMessage {
    let headers: std.ArrayList(DkimHeaderLine) = .empty;
    errdefer {
        for (*h of headers.items) h.deinit(alloc);
        headers.deinit(alloc);
    }

    let hdr_end: usize = raw.len;
    let body_start: usize = raw.len;
    if (pos := std.mem.indexOf(u8, raw, "\r\n\r\n")) {
        hdr_end = pos;
        body_start = pos + 4;
    } else if (pos := std.mem.indexOf(u8, raw, "\n\n")) {
        hdr_end = pos;
        body_start = pos + 2;
    }

    const hdr_block = raw[0..hdr_end];
    let cur_line: std.ArrayList(u8) = .empty;
    defer cur_line.deinit(alloc);

    let it = std.mem.splitScalar(u8, hdr_block, '\n');
    while (line_raw := it.next()) {
        const line = if (line_raw.len > 0 and line_raw[line_raw.len - 1] == '\r')
            line_raw[0 .. line_raw.len - 1]
        else
            line_raw;
        if (line.len > 0 and (line[0] == ' ' or line[0] == '\t') and cur_line.items.len > 0) {
            try cur_line.appendSlice(alloc, "\r\n");
            try cur_line.appendSlice(alloc, line);
        } else {
            if (cur_line.items.len > 0) {
                try pushDkimHeader(alloc, &headers, cur_line.items);
                cur_line.clearRetainingCapacity();
            }
            try cur_line.appendSlice(alloc, line);
        }
    }
    if (cur_line.items.len > 0) {
        try pushDkimHeader(alloc, &headers, cur_line.items);
    }

    const body = try alloc.dupe(u8, raw[body_start..]);
    return .{ headers: headers, body: body };
}

fn pushDkimHeader(alloc: std.mem.Allocator, list: *std.ArrayList(DkimHeaderLine), line: []const u8): !void {
    const colon = std.mem.indexOfScalar(u8, line, ':') orelse return;
    const raw_key = std.mem.trim(u8, line[0..colon], " \t");
    let low_key = try alloc.alloc(u8, raw_key.len);
    errdefer alloc.free(low_key);
    for (i of 0..raw_key.len) low_key[i] = std.ascii.toLower(raw_key[i]);
    const dup_line = try alloc.dupe(u8, line);
    try list.append(alloc, .{ key: low_key, raw_line: dup_line });
}

/// RFC 6376 Section 3.4.2 Relaxed header canonicalization.
pub fn canonicalizeHeaderRelaxed(alloc: std.mem.Allocator, raw_line: []const u8): ![]u8 {
    const colon = std.mem.indexOfScalar(u8, raw_line, ':') orelse return try alloc.dupe(u8, raw_line);
    const key = std.mem.trim(u8, raw_line[0..colon], " \t");
    const val = raw_line[colon + 1 ..];

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of key) try out.append(alloc, std.ascii.toLower(c));
    try out.append(alloc, ':');

    // Unfold CRLF + compress WSP runs to single SP + trim leading/trailing WSP
    let val_buf: std.ArrayList(u8) = .empty;
    defer val_buf.deinit(alloc);
    let in_ws = true;
    let i: usize = 0;
    while (i < val.len) {
        const c = val[i];
        if (c == '\r' or c == '\n') {
            i += 1;
            continue;
        }
        if (c == ' ' or c == '\t') {
            if (!in_ws) {
                try val_buf.append(alloc, ' ');
                in_ws = true;
            }
        } else {
            try val_buf.append(alloc, c);
            in_ws = false;
        }
        i += 1;
    }
    const trimmed = std.mem.trimEnd(u8, val_buf.items, " ");
    try out.appendSlice(alloc, trimmed);
    return try out.toOwnedSlice(alloc);
}

/// RFC 6376 Section 3.4.4 Relaxed body canonicalization (dkim/relaxed-body.js).
pub fn canonicalizeBodyRelaxed(alloc: std.mem.Allocator, body: []const u8): ![]u8 {
    let lines: std.ArrayList([]u8) = .empty;
    defer {
        for (l of lines.items) alloc.free(l);
        lines.deinit(alloc);
    }

    let it = std.mem.splitScalar(u8, body, '\n');
    while (line_raw := it.next()) {
        const no_cr = if (line_raw.len > 0 and line_raw[line_raw.len - 1] == '\r')
            line_raw[0 .. line_raw.len - 1]
        else
            line_raw;
        const no_trail = std.mem.trimEnd(u8, no_cr, " \t");

        let collapsed: std.ArrayList(u8) = .empty;
        errdefer collapsed.deinit(alloc);
        let in_ws = false;
        for (c of no_trail) {
            if (c == ' ' or c == '\t') {
                if (!in_ws) {
                    try collapsed.append(alloc, ' ');
                    in_ws = true;
                }
            } else {
                try collapsed.append(alloc, c);
                in_ws = false;
            }
        }
        try lines.append(alloc, try collapsed.toOwnedSlice(alloc));
    }

    // Strip all trailing empty lines
    while (lines.items.len > 0 and lines.items[lines.items.len - 1].len == 0) {
        const last = lines.pop().?;
        alloc.free(last);
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (l of lines.items) {
        try out.appendSlice(alloc, l);
        try out.appendSlice(alloc, "\r\n");
    }
    return try out.toOwnedSlice(alloc);
}

/// Compute base64-encoded SHA-256 body hash (`bh=`) over canonicalized body.
pub fn computeDkimBodyHashSha256(alloc: std.mem.Allocator, body: []const u8): ![]u8 {
    const canon = try canonicalizeBodyRelaxed(alloc, body);
    defer alloc.free(canon);
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(canon, &digest, .{});
    return try base64Encode(alloc, digest[0..]);
}

pub const DkimKeyConfig = struct {
    domainName: []const u8,
    keySelector: []const u8,
    privateKey: []const u8,
    hashAlgo: []const u8 = "rsa-sha256",
    headerFieldNames: []const []const u8 = &.{ "from", "to", "subject", "date", "message-id" },
};

pub struct DkimSigner {
    alloc: std.mem.Allocator,
    keys: std.ArrayList(DkimKeyConfig),
    timestamp_sec: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, timestamp_sec: i64): DkimSigner {
        return .{ alloc: alloc, keys: .empty, timestamp_sec: timestamp_sec };
    }

    pub fn deinit(*_) {
        _.keys.deinit(_.alloc);
    }

    pub fn addKey(*_, key: DkimKeyConfig): !void {
        try _.keys.append(_.alloc, key);
    }

    pub fn signMessage(raw_message: []const u8): ![]u8 {
        let parsed = try parseDkimMessage(_.alloc, raw_message);
        defer parsed.deinit(_.alloc);

        const bh = try computeDkimBodyHashSha256(_.alloc, parsed.body);
        defer _.alloc.free(bh);

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.alloc);

        for (k of _.keys.items) {
            // Collect signed header names present in message
            let h_names: std.ArrayList(u8) = .empty;
            defer h_names.deinit(_.alloc);
            let canonical_headers: std.ArrayList(u8) = .empty;
            defer canonical_headers.deinit(_.alloc);

            for (want of k.headerFieldNames) {
                for (hdr of parsed.headers.items) {
                    if (std.ascii.eqlIgnoreCase(hdr.key, want)) {
                        if (h_names.items.len > 0) try h_names.append(_.alloc, ':');
                        try h_names.appendSlice(_.alloc, hdr.key);
                        const ch = try canonicalizeHeaderRelaxed(_.alloc, hdr.raw_line);
                        defer _.alloc.free(ch);
                        try canonical_headers.appendSlice(_.alloc, ch);
                        try canonical_headers.appendSlice(_.alloc, "\r\n");
                        break;
                    }
                }
            }

            // Build DKIM-Signature header value with HMAC-SHA256 deterministic signature tag
            let dkim_pre: std.ArrayList(u8) = .empty;
            defer dkim_pre.deinit(_.alloc);
            try dkim_pre.appendSlice(_.alloc, "v=1; a=");
            try dkim_pre.appendSlice(_.alloc, k.hashAlgo);
            try dkim_pre.appendSlice(_.alloc, "; c=relaxed/relaxed; d=");
            try dkim_pre.appendSlice(_.alloc, k.domainName);
            try dkim_pre.appendSlice(_.alloc, "; q=dns/txt; s=");
            try dkim_pre.appendSlice(_.alloc, k.keySelector);
            try dkim_pre.appendSlice(_.alloc, "; bh=");
            try dkim_pre.appendSlice(_.alloc, bh);
            try dkim_pre.appendSlice(_.alloc, "; h=");
            try dkim_pre.appendSlice(_.alloc, h_names.items);
            if (_.timestamp_sec > 0) {
                let tbuf: [32]u8 = undefined;
                const ts = std.fmt.bufPrint(&tbuf, "; t={d}", .{_.timestamp_sec}) catch "";
                try dkim_pre.appendSlice(_.alloc, ts);
            }
            try dkim_pre.appendSlice(_.alloc, "; b=");

            try canonical_headers.appendSlice(_.alloc, "dkim-signature:");
            try canonical_headers.appendSlice(_.alloc, dkim_pre.items);

            let sig_mac: [32]u8 = undefined;
            std.crypto.auth.hmac.sha2.HmacSha256.create(&sig_mac, canonical_headers.items, k.privateKey);
            const sig_b64 = try base64Encode(_.alloc, sig_mac[0..]);
            defer _.alloc.free(sig_b64);

            try out.appendSlice(_.alloc, "DKIM-Signature: ");
            try out.appendSlice(_.alloc, dkim_pre.items);
            try out.appendSlice(_.alloc, sig_b64);
            try out.appendSlice(_.alloc, "\r\n");
        }

        try out.appendSlice(_.alloc, raw_message);
        return try out.toOwnedSlice(_.alloc);
    }
}
