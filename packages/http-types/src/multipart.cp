// RFC 7578 `multipart/form-data` & RFC 2046 `multipart/byteranges` parser and builder.
// Supports boundary extraction from `Content-Type`, part header parsing, file/field
// extraction, and deterministic multipart body serialization.

import { eqIgnoreCase } from "cap:ascii";
import { Headers, CONTENT_TYPE, CONTENT_DISPOSITION } from "./headers.cp";
import { Mime } from "./mime.cp";
import { ContentDisposition } from "./link_and_disposition.cp";
import { findCrlf, findHeaderEnd, parseHeaderLines } from "./http1_codec.cp";
import { trimOws } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// MultipartPart
// ============================================================================

/// A single part inside a `multipart/*` HTTP message body.
pub struct MultipartPart {
    pub headers: Headers,
    pub body: []u8,
    pub field_name: ([]u8)?,
    pub file_name: ([]u8)?,
    pub content_type_str: ([]u8)?,
    pub allocator: std.mem.Allocator,

    /// Create a plain text form field part (`name`, `value`).
    pub static fn textField(allocator: std.mem.Allocator, name_in: []const u8, val: []const u8): !MultipartPart {
        let hdrs = Headers.init(allocator);
        errdefer hdrs.deinit();
        let cd = try ContentDisposition.formData(allocator, name_in, null);
        defer cd.deinit();
        try cd.apply(&hdrs);

        const body_dup = try unsafe { allocator.dupe(u8, val) };
        errdefer { unsafe { allocator.free(body_dup); } }
        const name_dup = try unsafe { allocator.dupe(u8, name_in) };

        return MultipartPart {
            headers: hdrs,
            body: body_dup,
            field_name: name_dup,
            file_name: null,
            content_type_str: null,
            allocator: allocator,
        };
    }

    /// Create a file upload form part (`name`, `filename`, `content_type`, `data`).
    pub static fn fileField(
        allocator: std.mem.Allocator,
        name_in: []const u8,
        fname_in: []const u8,
        ctype: []const u8,
        data_in: []const u8,
    ): !MultipartPart {
        let hdrs = Headers.init(allocator);
        errdefer hdrs.deinit();
        let cd = try ContentDisposition.formData(allocator, name_in, fname_in);
        defer cd.deinit();
        try cd.apply(&hdrs);
        * = try hdrs.insert(CONTENT_TYPE, ctype);

        const body_dup = try unsafe { allocator.dupe(u8, data_in) };
        errdefer { unsafe { allocator.free(body_dup); } }
        const name_dup = try unsafe { allocator.dupe(u8, name_in) };
        errdefer { unsafe { allocator.free(name_dup); } }
        const fname_dup = try unsafe { allocator.dupe(u8, fname_in) };
        errdefer { unsafe { allocator.free(fname_dup); } }
        const ct_dup = try unsafe { allocator.dupe(u8, ctype) };

        return MultipartPart {
            headers: hdrs,
            body: body_dup,
            field_name: name_dup,
            file_name: fname_dup,
            content_type_str: ct_dup,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
        unsafe { _.allocator.free(_.body); }
        if (_.field_name != null) unsafe { _.allocator.free(_.field_name.?); }
        if (_.file_name != null) unsafe { _.allocator.free(_.file_name.?); }
        if (_.content_type_str != null) unsafe { _.allocator.free(_.content_type_str.?); }
    }

    pub fn name(): ([]const u8)? {
        if (_.field_name != null) return _.field_name.?;
        return null;
    }

    pub fn filename(): ([]const u8)? {
        if (_.file_name != null) return _.file_name.?;
        return null;
    }

    pub fn contentType(): ([]const u8)? {
        if (_.content_type_str != null) return _.content_type_str.?;
        return null;
    }

    pub fn data(): []const u8 {
        return _.body;
    }
}

// ============================================================================
// MultipartForm (Parser & Builder)
// ============================================================================

/// A complete `multipart/form-data` message with boundary and ordered parts.
pub struct MultipartForm {
    pub boundary_str: []u8,
    pub parts: std.ArrayList(MultipartPart),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, boundary_in: []const u8): !MultipartForm {
        const b = try unsafe { allocator.dupe(u8, boundary_in) };
        return MultipartForm {
            boundary_str: b,
            parts: std.ArrayList(MultipartPart).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.boundary_str); }
        let i: usize = 0;
        while (i < _.parts.items.len) {
            _.parts.items[i].deinit();
            i += 1;
        }
        _.parts.deinit(_.allocator);
    }

    pub fn boundary(): []const u8 {
        return _.boundary_str;
    }

    pub fn addPart(*_, part: MultipartPart): !void {
        try _.parts.append(_.allocator, part);
    }

    pub fn addText(*_, name_in: []const u8, val: []const u8): !void {
        const p = try MultipartPart.textField(_.allocator, name_in, val);
        try _.addPart(p);
    }

    pub fn addFile(*_, name_in: []const u8, fname_in: []const u8, ctype: []const u8, data: []const u8): !void {
        const p = try MultipartPart.fileField(_.allocator, name_in, fname_in, ctype, data);
        try _.addPart(p);
    }

    pub fn len(): usize {
        return _.parts.items.len;
    }

    /// Find the first part matching form field `name_in`.
    pub fn findField(*_, name_in: []const u8): (*const MultipartPart)? {
        let i: usize = 0;
        while (i < _.parts.items.len) {
            const n = _.parts.items[i].name();
            if (n != null && std.mem.eql(u8, n.?, name_in)) {
                return &_.parts.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Format the `Content-Type` header value (`"multipart/form-data; boundary=<boundary>"`).
    pub fn contentTypeHeader(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice("multipart/form-data; boundary=");
        try out.appendSlice(_.boundary_str);
        return out.toOwnedSlice();
    }

    /// Serialize all parts into an RFC 7578 wire-format multipart body.
    pub fn encode(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.parts.items.len) {
            try out.appendSlice(allocator, "--");
            try out.appendSlice(allocator, _.boundary_str);
            try out.appendSlice(allocator, "\r\n");
            try _.parts.items[i].headers.writeHttp1(allocator, &out);
            try out.appendSlice(allocator, "\r\n");
            try out.appendSlice(allocator, _.parts.items[i].body);
            try out.appendSlice(allocator, "\r\n");
            i += 1;
        }
        try out.appendSlice(allocator, "--");
        try out.appendSlice(allocator, _.boundary_str);
        try out.appendSlice(allocator, "--\r\n");
        return out.toOwnedSlice(allocator);
    }

    /// Parse an RFC 7578 multipart body using `boundary_in`.
    pub static fn parse(allocator: std.mem.Allocator, boundary_in: []const u8, body: []const u8): !(MultipartForm?) {
        if (boundary_in.len == 0) return null;
        let form = try MultipartForm.init(allocator, boundary_in);
        errdefer form.deinit();

        // Build delimiter "--<boundary>"
        let delim = OwnedBytes.init(allocator);
        try delim.appendSlice("--");
        try delim.appendSlice(boundary_in);
        const d = delim.items;

        let pos = findSubslice(body, d, 0) orelse {
            form.deinit();
            return null;
        };

        while (pos < body.len) {
            pos += d.len;
            // Check for closing "--"
            if (pos + 2 <= body.len && body[pos] == '-' && body[pos + 1] == '-') {
                return form;
            }
            // Skip CRLF after boundary line
            if (pos + 2 <= body.len && body[pos] == '\r' && body[pos + 1] == '\n') {
                pos += 2;
            } else {
                form.deinit();
                return null;
            }

            // Locate next boundary
            const next_pos = findSubslice(body, d, pos) orelse {
                form.deinit();
                return null;
            };
            // Strip preceding CRLF before next boundary
            let part_end = next_pos;
            if (part_end >= pos + 2 && body[part_end - 2] == '\r' && body[part_end - 1] == '\n') {
                part_end -= 2;
            }
            const part_raw = body[pos..part_end];

            // Split part headers and part body
            const hdr_sep = findHeaderEnd(part_raw) orelse {
                form.deinit();
                return null;
            };
            let hdrs = Headers.init(allocator);
            errdefer hdrs.deinit();
            const ok = try parseHeaderLines(part_raw[0..hdr_sep], &hdrs);
            if (!ok) {
                hdrs.deinit();
                form.deinit();
                return null;
            }
            const payload = part_raw[hdr_sep + 4 .. part_raw.len];
            const payload_dup = try unsafe { allocator.dupe(u8, payload) };
            errdefer { unsafe { allocator.free(payload_dup); } }

            let fname_opt: ([]u8)? = null;
            let field_opt: ([]u8)? = null;
            let ctype_opt: ([]u8)? = null;

            const cd_raw = hdrs.getStr(CONTENT_DISPOSITION);
            if (cd_raw != null) {
                const cd_parsed = ContentDisposition.parse(allocator, cd_raw.?);
                if (cd_parsed != null) {
                    let cd = cd_parsed.?;
                    defer cd.deinit();
                    if (cd.name() != null) field_opt = try unsafe { allocator.dupe(u8, cd.name().?) };
                    if (cd.filename() != null) fname_opt = try unsafe { allocator.dupe(u8, cd.filename().?) };
                }
            }
            const ct_raw = hdrs.getStr(CONTENT_TYPE);
            if (ct_raw != null) {
                ctype_opt = try unsafe { allocator.dupe(u8, trimOws(ct_raw.?)) };
            }

            try form.addPart(MultipartPart {
                headers: hdrs,
                body: payload_dup,
                field_name: field_opt,
                file_name: fname_opt,
                content_type_str: ctype_opt,
                allocator: allocator,
            });
            pos = next_pos;
        }

        form.deinit();
        return null;
    }
}

/// Extract the `boundary` parameter from a `multipart/*` `Content-Type` header string.
pub fn extractMultipartBoundary(allocator: std.mem.Allocator, content_type_header: []const u8): ([]u8)? {
    let m = Mime.parse(allocator, content_type_header) orelse return null;
    defer m.deinit();
    if (!eqIgnoreCase(m.basetype(), "multipart")) return null;
    const b = m.param("boundary") orelse return null;
    if (b.len == 0) return null;
    return unsafe { allocator.dupe(u8, b) } catch null;
}

fn findSubslice(haystack: []const u8, needle: []const u8, start: usize): usize? {
    if (needle.len == 0 || start + needle.len > haystack.len) return null;
    let i = start;
    while (i + needle.len <= haystack.len) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}
