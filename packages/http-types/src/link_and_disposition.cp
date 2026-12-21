// RFC 8288 Web Linking (`Link` header) and RFC 6266 `Content-Disposition` header.
// Full parser, builder, parameter accessors, and serializer.

import { eqIgnoreCase } from "cap:ascii";
import { Headers, LINK, CONTENT_DISPOSITION } from "./headers.cp";
import { trimOws, parseQuotedString, isValidToken } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// RFC 8288 Link Header
// ============================================================================

/// A key-value parameter attached to a `LinkValue` (e.g. `rel="next"`, `as="script"`).
pub struct LinkParam {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// A single Web Link entry (`<https://example.com/page/2>; rel="next"; title="Next Page"`).
pub struct LinkValue {
    pub uri_str: []u8,
    pub params: std.ArrayList(LinkParam),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, uri_in: []const u8): !LinkValue {
        const u = try unsafe { allocator.dupe(u8, uri_in) };
        return LinkValue {
            uri_str: u,
            params: std.ArrayList(LinkParam).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.uri_str); }
        let i: usize = 0;
        while (i < _.params.items.len) {
            _.params.items[i].deinit(_.allocator);
            i += 1;
        }
        _.params.deinit(_.allocator);
    }

    pub fn uri(): []const u8 {
        return _.uri_str;
    }

    pub fn setParam(*_, key: []const u8, val: []const u8): !void {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (eqIgnoreCase(_.params.items[i].key, key)) {
                const nv = try unsafe { _.allocator.dupe(u8, val) };
                unsafe { _.allocator.free(_.params.items[i].value); }
                _.params.items[i].value = nv;
                return;
            }
            i += 1;
        }
        const k = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, val) };
        try _.params.append(_.allocator, LinkParam { key: k, value: v });
    }

    pub fn param(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (eqIgnoreCase(_.params.items[i].key, key)) {
                return _.params.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Convenience accessor for the `rel` parameter.
    pub fn rel(): ([]const u8)? {
        return _.param("rel");
    }

    /// Convenience accessor for the `title` parameter.
    pub fn title(): ([]const u8)? {
        return _.param("title");
    }

    /// Convenience accessor for the `type` parameter.
    pub fn mediaType(): ([]const u8)? {
        return _.param("type");
    }

    /// Format this link entry as `"<uri>; key=\"value\""`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.append(allocator, '<');
        try out.appendSlice(allocator, _.uri_str);
        try out.append(allocator, '>');
        let i: usize = 0;
        while (i < _.params.items.len) {
            try out.appendSlice(allocator, "; ");
            try out.appendSlice(allocator, _.params.items[i].key);
            try out.append(allocator, '=');
            const val = _.params.items[i].value;
            if (isValidToken(val) && !eqIgnoreCase(_.params.items[i].key, "rel") && !eqIgnoreCase(_.params.items[i].key, "title")) {
                try out.appendSlice(allocator, val);
            } else {
                try out.append(allocator, '"');
                for (k of 0..val.len) {
                    if (val[k] == '"' || val[k] == '\\') try out.append(allocator, '\\');
                    try out.append(allocator, val[k]);
                }
                try out.append(allocator, '"');
            }
            i += 1;
        }
    }
}

/// The `Link` HTTP header containing one or more RFC 8288 `LinkValue` entries.
pub struct LinkHeader {
    pub links: std.ArrayList(LinkValue),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): LinkHeader {
        return LinkHeader {
            links: std.ArrayList(LinkValue).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.links.items.len) {
            _.links.items[i].deinit();
            i += 1;
        }
        _.links.deinit(_.allocator);
    }

    pub fn push(*_, lv: LinkValue): !void {
        try _.links.append(_.allocator, lv);
    }

    pub fn len(): usize {
        return _.links.items.len;
    }

    /// Find the first `LinkValue` with the given `rel` (e.g. `"next"`, `"prev"`, `"canonical"`).
    pub fn findByRel(*_, rel_name: []const u8): (*const LinkValue)? {
        let i: usize = 0;
        while (i < _.links.items.len) {
            const r = _.links.items[i].rel();
            if (r != null && eqIgnoreCase(r.?, rel_name)) {
                return &_.links.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Parse an RFC 8288 `Link` header value.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): LinkHeader? {
        let lh = LinkHeader.init(allocator);
        let pos: usize = 0;
        while (pos < raw.len) {
            while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t' || raw[pos] == ',')) pos += 1;
            if (pos >= raw.len) break;
            if (raw[pos] != '<') {
                lh.deinit();
                return null;
            }
            pos += 1;
            const uri_start = pos;
            while (pos < raw.len && raw[pos] != '>') pos += 1;
            if (pos >= raw.len) {
                lh.deinit();
                return null;
            }
            const uri_slice = raw[uri_start..pos];
            pos += 1; // skip '>'

            let lv = LinkValue.init(allocator, uri_slice) catch {
                lh.deinit();
                return null;
            };

            // Parse `; key=val` params until `,` or end
            while (pos < raw.len) {
                while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t')) pos += 1;
                if (pos >= raw.len || raw[pos] == ',') {
                    if (pos < raw.len) pos += 1;
                    break;
                }
                if (raw[pos] != ';') {
                    lv.deinit();
                    lh.deinit();
                    return null;
                }
                pos += 1;
                while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t')) pos += 1;
                const k_start = pos;
                while (pos < raw.len && raw[pos] != '=' && raw[pos] != ';' && raw[pos] != ',') pos += 1;
                const pkey = trimOws(raw[k_start..pos]);
                if (pos < raw.len && raw[pos] == '=') {
                    pos += 1;
                    while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t')) pos += 1;
                    let vbuf = std.ArrayList(u8).empty;
                    defer vbuf.deinit(allocator);
                    if (pos < raw.len && raw[pos] == '"') {
                        const after = parseQuotedString(allocator, raw[pos..raw.len], &vbuf) orelse {
                            lv.deinit();
                            lh.deinit();
                            return null;
                        };
                        pos = raw.len - after.len;
                    } else {
                        const v_start = pos;
                        while (pos < raw.len && raw[pos] != ';' && raw[pos] != ',') pos += 1;
                        vbuf.appendSlice(allocator, trimOws(raw[v_start..pos])) catch {
                            lv.deinit();
                            lh.deinit();
                            return null;
                        };
                    }
                    if (pkey.len > 0) {
                        lv.setParam(pkey, vbuf.items) catch {
                            lv.deinit();
                            lh.deinit();
                            return null;
                        };
                    }
                }
            }
            lh.push(lv) catch {
                lv.deinit();
                lh.deinit();
                return null;
            };
        }
        return lh;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): LinkHeader? {
        const val = headers.getStr(LINK) orelse return null;
        return LinkHeader.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.links.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.links.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(LINK, val);
    }
}

// ============================================================================
// RFC 6266 Content-Disposition Header
// ============================================================================

/// Disposition type for the `Content-Disposition` header.
pub enum DispositionType {
    Inline,
    Attachment,
    FormData,

    pub fn asStr(): []const u8 {
        switch (_) {
            DispositionType.Inline => return "inline",
            DispositionType.Attachment => return "attachment",
            DispositionType.FormData => return "form-data",
        }
    }

    pub static fn fromStr(raw: []const u8): DispositionType? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "inline")) return DispositionType.Inline;
        if (eqIgnoreCase(s, "attachment")) return DispositionType.Attachment;
        if (eqIgnoreCase(s, "form-data")) return DispositionType.FormData;
        return null;
    }
}

/// The `Content-Disposition` HTTP header (`inline`, `attachment; filename="report.pdf"`,
/// or `form-data; name="field"; filename="a.txt"`).
pub struct ContentDisposition {
    pub kind: DispositionType,
    pub name_str: ([]u8)?,
    pub filename_str: ([]u8)?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, kind: DispositionType): ContentDisposition {
        return ContentDisposition {
            kind: kind,
            name_str: null,
            filename_str: null,
            allocator: allocator,
        };
    }

    pub static fn attachment(allocator: std.mem.Allocator, fname: []const u8): !ContentDisposition {
        let cd = ContentDisposition.init(allocator, DispositionType.Attachment);
        errdefer cd.deinit();
        try cd.setFilename(fname);
        return cd;
    }

    pub static fn formData(allocator: std.mem.Allocator, field_name: []const u8, fname: ([]const u8)?): !ContentDisposition {
        let cd = ContentDisposition.init(allocator, DispositionType.FormData);
        errdefer cd.deinit();
        try cd.setName(field_name);
        if (fname != null) try cd.setFilename(fname.?);
        return cd;
    }

    pub fn deinit(*_) {
        if (_.name_str != null) unsafe { _.allocator.free(_.name_str.?); }
        if (_.filename_str != null) unsafe { _.allocator.free(_.filename_str.?); }
    }

    pub fn setName(*_, n: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, n) };
        if (_.name_str != null) unsafe { _.allocator.free(_.name_str.?); }
        _.name_str = dup;
    }

    pub fn setFilename(*_, f: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, f) };
        if (_.filename_str != null) unsafe { _.allocator.free(_.filename_str.?); }
        _.filename_str = dup;
    }

    pub fn name(): ([]const u8)? {
        if (_.name_str != null) return _.name_str.?;
        return null;
    }

    pub fn filename(): ([]const u8)? {
        if (_.filename_str != null) return _.filename_str.?;
        return null;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): ContentDisposition? {
        const s = trimOws(raw);
        if (s.len == 0) return null;
        let semi: usize = s.len;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == ';') {
                semi = i;
                break;
            }
            i += 1;
        }
        const dtype = DispositionType.fromStr(s[0..semi]) orelse return null;
        let cd = ContentDisposition.init(allocator, dtype);

        if (semi < s.len) {
            let pos = semi + 1;
            while (pos < s.len) {
                while (pos < s.len && (s[pos] == ' ' || s[pos] == '\t' || s[pos] == ';')) pos += 1;
                if (pos >= s.len) break;
                const k_start = pos;
                while (pos < s.len && s[pos] != '=' && s[pos] != ';') pos += 1;
                if (pos >= s.len || s[pos] != '=') break;
                const pkey = trimOws(s[k_start..pos]);
                pos += 1;
                while (pos < s.len && (s[pos] == ' ' || s[pos] == '\t')) pos += 1;
                let vbuf = std.ArrayList(u8).empty;
                defer vbuf.deinit(allocator);
                if (pos < s.len && s[pos] == '"') {
                    const after = parseQuotedString(allocator, s[pos..s.len], &vbuf) orelse {
                        cd.deinit();
                        return null;
                    };
                    pos = s.len - after.len;
                } else {
                    const v_start = pos;
                    while (pos < s.len && s[pos] != ';') pos += 1;
                    vbuf.appendSlice(allocator, trimOws(s[v_start..pos])) catch {
                        cd.deinit();
                        return null;
                    };
                }
                if (eqIgnoreCase(pkey, "name")) {
                    cd.setName(vbuf.items) catch { cd.deinit(); return null; };
                } else if (eqIgnoreCase(pkey, "filename")) {
                    cd.setFilename(vbuf.items) catch { cd.deinit(); return null; };
                }
            }
        }
        return cd;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ContentDisposition? {
        const val = headers.getStr(CONTENT_DISPOSITION) orelse return null;
        return ContentDisposition.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.kind.asStr());
        if (_.name_str != null) {
            try out.appendSlice(allocator, "; name=\"");
            try out.appendSlice(allocator, _.name_str.?);
            try out.append(allocator, '"');
        }
        if (_.filename_str != null) {
            try out.appendSlice(allocator, "; filename=\"");
            for (k of 0.._.filename_str.?.len) {
                const c = _.filename_str.?[k];
                if (c == '"' || c == '\\') try out.append(allocator, '\\');
                try out.append(allocator, c);
            }
            try out.append(allocator, '"');
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(CONTENT_DISPOSITION, val);
    }
}
