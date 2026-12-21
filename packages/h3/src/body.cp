import { eqIgnoreCase, trim } from "cap:ascii";
import { Base64Decoder } from "cap:encoding";
import { sha256 } from "cap:crypto";
import { percentDecode } from "../../srvx/src/index.cp";
import { H3Event, getRequestIP } from "./event.cp";
import { H3Err } from "./error.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct FormField {
    pub key: []u8 = "",
    pub value: []u8 = "",
}

pub struct MultipartPart {
    pub name: []u8 = "",
    pub filename: []u8 = "",
    pub content_type: []u8 = "",
    pub data: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.filename.len > 0) unsafe { allocator.free(_.filename); }
        if (_.content_type.len > 0) unsafe { allocator.free(_.content_type); }
        if (_.data.len > 0) unsafe { allocator.free(_.data); }
    }
}

pub struct BasicAuthCredentials {
    pub username: []u8 = "",
    pub password: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.username.len > 0) unsafe { allocator.free(_.username); }
        if (_.password.len > 0) unsafe { allocator.free(_.password); }
    }
}

pub fn readRawBody(allocator: std.mem.Allocator, event: *const H3Event): !([]u8)? {
    if (event.req.body.len == 0) return null;
    return try unsafe { allocator.dupe(u8, event.req.body) };
}

pub fn readBody(allocator: std.mem.Allocator, event: *const H3Event): !([]u8)? {
    return try readRawBody(allocator, event);
}

pub fn assertBodySize(event: *const H3Event, max_bytes: usize): !void {
    if (event.req.body.len > max_bytes) {
        return H3Err.PayloadTooLarge;
    }
    if (cl_hdr := event.req.headers.get("content-length")) {
        const cl_opt: usize? = std.fmt.parseInt(usize, trim(cl_hdr), 10) catch null;
        if (cl := cl_opt) {
            if (cl > max_bytes) return H3Err.PayloadTooLarge;
        }
    }
}

pub fn requireContentType(event: *const H3Event, expected: []const u8): !void {
    const ct = event.req.headers.get("content-type") orelse return H3Err.UnsupportedMediaType;
    let base_ct = ct;
    if (semi := std.mem.indexOfScalar(u8, ct, ';')) {
        base_ct = trim(ct[0..semi]);
    }
    if (!eqIgnoreCase(base_ct, expected)) {
        return H3Err.UnsupportedMediaType;
    }
}

pub fn readFormDataBody(allocator: std.mem.Allocator, event: *const H3Event): ![]FormField {
    return try parseUrlEncodedForm(allocator, event.req.body);
}

pub fn parseUrlEncodedForm(allocator: std.mem.Allocator, raw: []const u8): ![]FormField {
    let list = std.ArrayList(FormField).empty;
    errdefer {
        for (f of list.items) {
            unsafe { allocator.free(f.key); }
            unsafe { allocator.free(f.value); }
        }
        list.deinit(allocator);
    }
    if (raw.len == 0) return try list.toOwnedSlice(allocator);
    let it = std.mem.splitScalar(u8, raw, '&');
    while (pair := it.next()) {
        if (pair.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            const k = try percentDecode(allocator, pair[0..eq]);
            errdefer { unsafe { allocator.free(k); } }
            const v = try percentDecode(allocator, pair[eq + 1 ..]);
            try list.append(allocator, FormField{ key: k, value: v });
        } else {
            const k = try percentDecode(allocator, pair);
            errdefer { unsafe { allocator.free(k); } }
            try list.append(allocator, FormField{ key: k, value: try unsafe { allocator.alloc(u8, 0) } });
        }
    }
    return try list.toOwnedSlice(allocator);
}

pub fn freeFormFields(allocator: std.mem.Allocator, fields: []FormField) {
    for (f of fields) {
        unsafe { allocator.free(f.key); }
        unsafe { allocator.free(f.value); }
    }
    if (fields.len > 0) unsafe { allocator.free(fields); }
}

pub fn extractMultipartBoundary(content_type: []const u8): ([]const u8)? {
    const idx = std.mem.indexOf(u8, content_type, "boundary=") orelse return null;
    let rest = trim(content_type[idx + 9 ..]);
    if (semi := std.mem.indexOfScalar(u8, rest, ';')) {
        rest = trim(rest[0..semi]);
    }
    if (rest.len >= 2 && rest[0] == '"' && rest[rest.len - 1] == '"') {
        rest = rest[1 .. rest.len - 1];
    }
    if (rest.len == 0) return null;
    return rest;
}

pub fn readMultipartFormData(allocator: std.mem.Allocator, event: *const H3Event): ![]MultipartPart {
    const ct = event.req.headers.get("content-type") orelse return try unsafe { allocator.alloc(MultipartPart, 0) };
    const boundary = extractMultipartBoundary(ct) orelse return try unsafe { allocator.alloc(MultipartPart, 0) };
    return try parseMultipartFormData(allocator, event.req.body, boundary);
}

pub fn parseMultipartFormData(allocator: std.mem.Allocator, body: []const u8, boundary: []const u8): ![]MultipartPart {
    let parts = std.ArrayList(MultipartPart).empty;
    errdefer {
        for (i of 0..parts.items.len) parts.items[@as(usize, @intCast(i))].deinit(allocator);
        parts.deinit(allocator);
    }
    const delim = try std.fmt.allocPrint(allocator, "--{s}", .{boundary});
    defer { unsafe { allocator.free(delim); } }

    let pos: usize = 0;
    while (pos < body.len) {
        const found = std.mem.indexOfPos(u8, body, pos, delim) orelse break;
        let part_start = found + delim.len;
        if (part_start + 2 <= body.len && std.mem.eql(u8, body[part_start .. part_start + 2], "--")) break;
        if (part_start + 2 <= body.len && std.mem.eql(u8, body[part_start .. part_start + 2], "\r\n")) {
            part_start += 2;
        } else if (part_start < body.len && body[part_start] == '\n') {
            part_start += 1;
        }
        const next_delim = std.mem.indexOfPos(u8, body, part_start, delim) orelse break;
        let part_end = next_delim;
        if (part_end >= 2 && std.mem.eql(u8, body[part_end - 2 .. part_end], "\r\n")) {
            part_end -= 2;
        } else if (part_end >= 1 && body[part_end - 1] == '\n') {
            part_end -= 1;
        }
        const chunk = body[part_start..part_end];
        if (sep := std.mem.indexOf(u8, chunk, "\r\n\r\n")) {
            const hdrs = chunk[0..sep];
            const data = chunk[sep + 4 ..];
            let mp = MultipartPart{
                name: "",
                filename: "",
                content_type: "",
                data: try unsafe { allocator.dupe(u8, data) },
            };
            errdefer mp.deinit(allocator);
            if (n := extractQuotedParam(hdrs, "name=\"")) {
                mp.name = try unsafe { allocator.dupe(u8, n) };
            }
            if (fnm := extractQuotedParam(hdrs, "filename=\"")) {
                mp.filename = try unsafe { allocator.dupe(u8, fnm) };
            }
            if (ct_pos := std.mem.indexOf(u8, hdrs, "Content-Type:")) {
                const rest = trim(hdrs[ct_pos + 13 ..]);
                const eol = std.mem.indexOfScalar(u8, rest, '\r') orelse rest.len;
                mp.content_type = try unsafe { allocator.dupe(u8, trim(rest[0..eol])) };
            }
            try parts.append(allocator, mp);
        }
        pos = next_delim;
    }
    return try parts.toOwnedSlice(allocator);
}

fn extractQuotedParam(haystack: []const u8, prefix: []const u8): ([]const u8)? {
    const idx = std.mem.indexOf(u8, haystack, prefix) orelse return null;
    const start = idx + prefix.len;
    const end = std.mem.indexOfScalarPos(u8, haystack, start, '"') orelse return null;
    return haystack[start..end];
}

pub fn freeMultipartParts(allocator: std.mem.Allocator, parts: []MultipartPart) {
    for (i of 0..parts.len) {
        parts[@as(usize, @intCast(i))].deinit(allocator);
    }
    if (parts.len > 0) unsafe { allocator.free(parts); }
}

pub fn parseBasicAuth(allocator: std.mem.Allocator, event: *const H3Event): !BasicAuthCredentials? {
    const auth = event.req.headers.get("authorization") orelse return null;
    if (auth.len < 6 || !eqIgnoreCase(auth[0..6], "Basic ")) return null;
    const b64 = trim(auth[6..]);
    if (b64.len == 0) return null;
    const dec_len = std.base64.standard.Decoder.calcSizeForSlice(b64) catch return null;
    let decoded_buf = try unsafe { allocator.alloc(u8, dec_len) };
    defer { unsafe { allocator.free(decoded_buf); } }
    std.base64.standard.Decoder.decode(decoded_buf, b64) catch return null;
    const decoded = decoded_buf;
    const colon = std.mem.indexOfScalar(u8, decoded, ':') orelse return null;
    return BasicAuthCredentials{
        username: try unsafe { allocator.dupe(u8, decoded[0..colon]) },
        password: try unsafe { allocator.dupe(u8, decoded[colon + 1 ..]) },
    };
}

pub fn requireBasicAuth(
    event: *H3Event,
    allocator: std.mem.Allocator,
    expected_user: []const u8,
    expected_pass: []const u8,
    realm: []const u8,
): !bool {
    if (creds := try parseBasicAuth(allocator, event)) {
        let tmp = creds;
        defer tmp.deinit(allocator);
        if (std.mem.eql(u8, tmp.username, expected_user) && std.mem.eql(u8, tmp.password, expected_pass)) {
            return true;
        }
    }
    const r = if (realm.len > 0) realm else "Restricted";
    const hdr = try std.fmt.allocPrint(allocator, "Basic realm=\"{s}\"", .{r});
    defer { unsafe { allocator.free(hdr); } }
    try event.res.headers.set(allocator, "www-authenticate", hdr);
    event.res.status = 401;
    return false;
}

pub fn getRequestFingerprint(
    allocator: std.mem.Allocator,
    event: *const H3Event,
    include_ip: bool,
    include_method: bool,
    include_path: bool,
    include_user_agent: bool,
): ![]u8 {
    let parts = OwnedBytes.init(allocator);
    if (include_ip) {
        try parts.appendSlice(getRequestIP(event, true) orelse "");
        try parts.appendByte('|');
    }
    if (include_method) {
        try parts.appendSlice(event.req.method);
        try parts.appendByte('|');
    }
    if (include_path) {
        try parts.appendSlice(event.path());
        try parts.appendByte('|');
    }
    if (include_user_agent) {
        try parts.appendSlice(event.req.headers.get("user-agent") orelse "");
    }
    const digest_hex = sha256(parts.items);
    return try unsafe { allocator.dupe(u8, digest_hex) };
}
