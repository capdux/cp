// packages/nodemailer/src/mime_advanced.cp
// Advanced MIME utilities: RFC 2047 word decoder, RFC 2231 continuation
// parameter builder/decoder, RFC 2369 List-* header formatter, filename
// sanitizer, raw RFC 5322 MIME parser & multipart splitter, and S/MIME helpers.

import { trim } from "cap:ascii";
import { base64Decode, qpDecode } from "./encoding_codecs.cp";
import { MimeHeader, MimeNode } from "./mime_node.cp";

const std = @import("std");

/// Decode RFC 2047 encoded-words (`=?charset?Q?...?=` and `=?charset?B?...?=`).
pub fn decodeMimeWords(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (i + 2 < input.len and input[i] == '=' and input[i + 1] == '?') {
            if (q1 := std.mem.indexOfScalarPos(u8, input, i + 2, '?')) {
                if (q2 := std.mem.indexOfScalarPos(u8, input, q1 + 1, '?')) {
                    if (end := std.mem.indexOfPos(u8, input, q2 + 1, "?=")) {
                        const enc = input[q1 + 1 .. q2];
                        const body = input[q2 + 1 .. end];
                        if (enc.len == 1 and (enc[0] == 'B' or enc[0] == 'b')) {
                            if (decoded := base64Decode(alloc, body) catch null) {
                                defer alloc.free(decoded);
                                try out.appendSlice(alloc, decoded);
                                i = end + 2;
                                let ws = i;
                                while (ws < input.len and (input[ws] == ' ' or input[ws] == '\t')) ws += 1;
                                if (ws + 2 < input.len and input[ws] == '=' and input[ws + 1] == '?') i = ws;
                                continue;
                            }
                        } else if (enc.len == 1 and (enc[0] == 'Q' or enc[0] == 'q')) {
                            let q_buf = try alloc.alloc(u8, body.len);
                            defer alloc.free(q_buf);
                            for (k of 0..body.len) {
                                q_buf[k] = if (body[k] == '_') ' ' else body[k];
                            }
                            if (decoded := qpDecode(alloc, q_buf) catch null) {
                                defer alloc.free(decoded);
                                try out.appendSlice(alloc, decoded);
                                i = end + 2;
                                let ws = i;
                                while (ws < input.len and (input[ws] == ' ' or input[ws] == '\t')) ws += 1;
                                if (ws + 2 < input.len and input[ws] == '=' and input[ws + 1] == '?') i = ws;
                                continue;
                            }
                        }
                    }
                }
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Sanitize attachment filename to prevent path traversal and header injection.
pub fn sanitizeFilename(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let base = raw;
    if (sl := std.mem.lastIndexOfScalar(u8, base, '/')) base = base[sl + 1 ..];
    if (bs := std.mem.lastIndexOfScalar(u8, base, '\\')) base = base[bs + 1 ..];

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of base) {
        if (c < 0x20 or c == 0x7F or c == '"' or c == ';' or c == '\r' or c == '\n') {
            try out.append(alloc, '_');
        } else {
            try out.append(alloc, c);
        }
    }
    if (out.items.len == 0) return try alloc.dupe(u8, "attachment.bin");
    return try out.toOwnedSlice(alloc);
}

/// Build RFC 2231 multi-line continuation parameters for long values.
pub fn buildRfc2231Continuation(
    alloc: std.mem.Allocator,
    param_name: []const u8,
    value: []const u8,
    max_chunk_len: usize,
): ![]u8 {
    const limit = if (max_chunk_len < 16) 50 else max_chunk_len;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    if (value.len <= limit) {
        try out.appendSlice(alloc, param_name);
        try out.appendSlice(alloc, "=\"");
        try out.appendSlice(alloc, value);
        try out.append(alloc, '"');
        return try out.toOwnedSlice(alloc);
    }

    let seg: usize = 0;
    let pos: usize = 0;
    while (pos < value.len) {
        if (seg > 0) try out.appendSlice(alloc, ";\r\n ");
        const end = @min(pos + limit, value.len);
        let idx_buf: [24]u8 = undefined;
        const idx_str = std.fmt.bufPrint(&idx_buf, "*{d}=\"", .{seg}) catch "*0=\"";
        try out.appendSlice(alloc, param_name);
        try out.appendSlice(alloc, idx_str);
        try out.appendSlice(alloc, value[pos..end]);
        try out.append(alloc, '"');
        pos = end;
        seg += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Format an RFC 2369 List-* header value (`<url> (comment)`).
pub fn formatListHeaderEntry(alloc: std.mem.Allocator, url: []const u8, comment: ([]const u8)?): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '<');
    try out.appendSlice(alloc, url);
    try out.append(alloc, '>');
    if (c := comment) {
        if (c.len > 0) {
            try out.appendSlice(alloc, " (");
            try out.appendSlice(alloc, c);
            try out.append(alloc, ')');
        }
    }
    return try out.toOwnedSlice(alloc);
}

// --- Raw RFC 5322 MIME Message Parser & Multipart Splitter ---

pub const ParsedMimePart = struct {
    headers: std.ArrayList(MimeHeader),
    body: []u8,
    content_type: []u8,
    transfer_encoding: []u8,
    boundary: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        alloc.free(_.body);
        alloc.free(_.content_type);
        alloc.free(_.transfer_encoding);
        if (b := _.boundary) alloc.free(b);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, name)) return h.value;
        }
        return null;
    }

    pub fn decodeBody(alloc: std.mem.Allocator): ![]u8 {
        if (std.ascii.eqlIgnoreCase(_.transfer_encoding, "base64")) {
            return try base64Decode(alloc, _.body);
        }
        if (std.ascii.eqlIgnoreCase(_.transfer_encoding, "quoted-printable")) {
            return try qpDecode(alloc, _.body);
        }
        return try alloc.dupe(u8, _.body);
    }
};

pub fn parseRawMimePart(alloc: std.mem.Allocator, raw: []const u8): !ParsedMimePart {
    let hdr_end: usize = raw.len;
    let body_start: usize = raw.len;
    if (pos := std.mem.indexOf(u8, raw, "\r\n\r\n")) {
        hdr_end = pos;
        body_start = pos + 4;
    } else if (pos := std.mem.indexOf(u8, raw, "\n\n")) {
        hdr_end = pos;
        body_start = pos + 2;
    }

    let headers: std.ArrayList(MimeHeader) = .empty;
    errdefer {
        for (*h of headers.items) h.deinit(alloc);
        headers.deinit(alloc);
    }

    const hdr_block = raw[0..hdr_end];
    let cur_key: std.ArrayList(u8) = .empty;
    defer cur_key.deinit(alloc);
    let cur_val: std.ArrayList(u8) = .empty;
    defer cur_val.deinit(alloc);

    let it = std.mem.splitScalar(u8, hdr_block, '\n');
    while (line_raw := it.next()) {
        const line = if (line_raw.len > 0 and line_raw[line_raw.len - 1] == '\r')
            line_raw[0 .. line_raw.len - 1]
        else
            line_raw;
        if (line.len > 0 and (line[0] == ' ' or line[0] == '\t') and cur_key.items.len > 0) {
            try cur_val.append(alloc, ' ');
            try cur_val.appendSlice(alloc, trim(line));
        } else {
            if (cur_key.items.len > 0) {
                const dk = try alloc.dupe(u8, cur_key.items);
                errdefer alloc.free(dk);
                const dv = try alloc.dupe(u8, trim(cur_val.items));
                try headers.append(alloc, .{ key: dk, value: dv });
                cur_key.clearRetainingCapacity();
                cur_val.clearRetainingCapacity();
            }
            if (col := std.mem.indexOfScalar(u8, line, ':')) {
                try cur_key.appendSlice(alloc, trim(line[0..col]));
                try cur_val.appendSlice(alloc, trim(line[col + 1 ..]));
            }
        }
    }
    if (cur_key.items.len > 0) {
        const dk = try alloc.dupe(u8, cur_key.items);
        errdefer alloc.free(dk);
        const dv = try alloc.dupe(u8, trim(cur_val.items));
        try headers.append(alloc, .{ key: dk, value: dv });
    }

    let ct_slice: []const u8 = "text/plain";
    let te_slice: []const u8 = "7bit";
    let boundary: ([]u8)? = null;
    errdefer if (b := boundary) alloc.free(b);

    for (h of headers.items) {
        if (std.ascii.eqlIgnoreCase(h.key, "Content-Type")) {
            ct_slice = h.value;
            if (b := extractBoundaryParam(h.value)) {
                boundary = try alloc.dupe(u8, b);
            }
        } else if (std.ascii.eqlIgnoreCase(h.key, "Content-Transfer-Encoding")) {
            te_slice = h.value;
        }
    }

    const dup_body = try alloc.dupe(u8, raw[body_start..]);
    errdefer alloc.free(dup_body);
    const dup_ct = try alloc.dupe(u8, ct_slice);
    errdefer alloc.free(dup_ct);
    const dup_te = try alloc.dupe(u8, te_slice);

    return .{
        headers: headers,
        body: dup_body,
        content_type: dup_ct,
        transfer_encoding: dup_te,
        boundary: boundary,
    };
}

pub fn extractBoundaryParam(content_type: []const u8): ([]const u8)? {
    const pos = std.mem.indexOf(u8, content_type, "boundary=") orelse return null;
    let rest = trim(content_type[pos + "boundary=".len ..]);
    if (rest.len == 0) return null;
    if (rest[0] == '"') {
        const end = std.mem.indexOfScalarPos(u8, rest, 1, '"') orelse return null;
        return rest[1..end];
    }
    const semi = std.mem.indexOfScalar(u8, rest, ';') orelse rest.len;
    return trim(rest[0..semi]);
}

/// Split a multipart body using `--<boundary>` markers into child ParsedMimeParts.
pub fn splitMultipartBody(alloc: std.mem.Allocator, body: []const u8, boundary: []const u8): !std.ArrayList(ParsedMimePart) {
    let parts: std.ArrayList(ParsedMimePart) = .empty;
    errdefer {
        for (*p of parts.items) p.deinit(alloc);
        parts.deinit(alloc);
    }

    let delim: std.ArrayList(u8) = .empty;
    defer delim.deinit(alloc);
    try delim.appendSlice(alloc, "--");
    try delim.appendSlice(alloc, boundary);

    let pos: usize = 0;
    while (pos < body.len) {
        const next_idx = std.mem.indexOfPos(u8, body, pos, delim.items) orelse break;
        const after_delim = next_idx + delim.items.len;
        if (after_delim + 2 <= body.len and body[after_delim] == '-' and body[after_delim + 1] == '-') {
            break; // Closing delimiter --boundary--
        }
        let part_start = after_delim;
        if (part_start + 1 < body.len and body[part_start] == '\r' and body[part_start + 1] == '\n') {
            part_start += 2;
        } else if (part_start < body.len and body[part_start] == '\n') {
            part_start += 1;
        }
        const next_bound = std.mem.indexOfPos(u8, body, part_start, delim.items) orelse body.len;
        let part_end = next_bound;
        if (part_end >= 2 and body[part_end - 2] == '\r' and body[part_end - 1] == '\n') {
            part_end -= 2;
        } else if (part_end >= 1 and body[part_end - 1] == '\n') {
            part_end -= 1;
        }
        if (part_end > part_start) {
            const parsed = try parseRawMimePart(alloc, body[part_start..part_end]);
            try parts.append(alloc, parsed);
        }
        pos = next_bound;
    }
    return parts;
}

/// Build an S/MIME `multipart/signed` wrapper around an entity and detached signature.
pub fn buildSmimeSignedNode(
    alloc: std.mem.Allocator,
    signed_content_type: []const u8,
    signed_body: []const u8,
    pkcs7_signature: []const u8,
    micalg: []const u8,
): !MimeNode {
    let ct: std.ArrayList(u8) = .empty;
    defer ct.deinit(alloc);
    try ct.appendSlice(alloc, "multipart/signed; protocol=\"application/pkcs7-signature\"; micalg=");
    try ct.appendSlice(alloc, micalg);

    let root = try MimeNode.init(alloc, ct.items, null);
    errdefer root.deinit();

    const body_part = try root.createChild(signed_content_type, null);
    try body_part.setContent(signed_body);

    const sig_part = try root.createChild("application/pkcs7-signature", "smime.p7s");
    try sig_part.setContent(pkcs7_signature);
    return root;
}
