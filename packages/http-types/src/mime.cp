// IANA Media Types (`Mime`), RFC 2045/6838 parser, file extension mapping, and constants.
// Ported 1:1 from crates.io/http-types@2.12.0 src/mime/mod.rs, parse.rs, constants.rs.

import { eqIgnoreCase, toLowerByte } from "cap:ascii";
import { isValidToken, trimOws, parseQuotedString } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Standard MIME Type String Constants (from src/mime/constants.rs)
// ============================================================================

pub const MIME_ANY: []const u8 = "*/*";
pub const MIME_BYTE_STREAM: []const u8 = "application/octet-stream";
pub const MIME_CSS: []const u8 = "text/css;charset=utf-8";
pub const MIME_FORM: []const u8 = "application/x-www-form-urlencoded";
pub const MIME_HTML: []const u8 = "text/html;charset=utf-8";
pub const MIME_ICO: []const u8 = "image/x-icon";
pub const MIME_JAVASCRIPT: []const u8 = "application/javascript;charset=utf-8";
pub const MIME_JPEG: []const u8 = "image/jpeg";
pub const MIME_JSON: []const u8 = "application/json";
pub const MIME_PLAIN: []const u8 = "text/plain;charset=utf-8";
pub const MIME_PNG: []const u8 = "image/png";
pub const MIME_SSE: []const u8 = "text/event-stream";
pub const MIME_SVG: []const u8 = "image/svg+xml";
pub const MIME_WASM: []const u8 = "application/wasm";
pub const MIME_XML: []const u8 = "application/xml";
pub const MIME_MULTIPART_FORM: []const u8 = "multipart/form-data";
pub const MIME_PDF: []const u8 = "application/pdf";
pub const MIME_GIF: []const u8 = "image/gif";
pub const MIME_WEBP: []const u8 = "image/webp";
pub const MIME_MP4: []const u8 = "video/mp4";
pub const MIME_WEBM: []const u8 = "video/webm";
pub const MIME_OGG: []const u8 = "audio/ogg";
pub const MIME_MP3: []const u8 = "audio/mpeg";
pub const MIME_WAV: []const u8 = "audio/wav";
pub const MIME_WOFF: []const u8 = "font/woff";
pub const MIME_WOFF2: []const u8 = "font/woff2";
pub const MIME_TTF: []const u8 = "font/ttf";
pub const MIME_OTF: []const u8 = "font/otf";
pub const MIME_CSV: []const u8 = "text/csv;charset=utf-8";
pub const MIME_MARKDOWN: []const u8 = "text/markdown;charset=utf-8";
pub const MIME_YAML: []const u8 = "application/yaml";
pub const MIME_TOML: []const u8 = "application/toml";

// ============================================================================
// MimeParam & Mime
// ============================================================================

/// A single `;key=value` parameter attached to a `Mime` media type.
pub struct MimeParam {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.value); }
    }

    pub fn clone(allocator: std.mem.Allocator): !MimeParam {
        const n = try unsafe { allocator.dupe(u8, _.name) };
        errdefer { unsafe { allocator.free(n); } }
        const v = try unsafe { allocator.dupe(u8, _.value) };
        return MimeParam { name: n, value: v };
    }
}

/// An IANA Media Type (MIME type) such as `text/html;charset=utf-8` or `application/json`.
///
/// Mirrors `http_types::Mime`.
pub struct Mime {
    pub basetype_str: []u8,
    pub subtype_str: []u8,
    pub essence_str: []u8,
    pub params: std.ArrayList(MimeParam),
    pub allocator: std.mem.Allocator,

    /// Parse a MIME type string (e.g. `"text/html; charset=utf-8"`).
    /// Normalizes `basetype`, `subtype`, and parameter names to lowercase.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Mime? {
        const trimmed = trimOws(raw);
        if (trimmed.len == 0) return null;

        // Split essence from optional parameters at first ';'
        let semi_pos: usize = trimmed.len;
        let i: usize = 0;
        while (i < trimmed.len) {
            if (trimmed[i] == ';') {
                semi_pos = i;
                break;
            }
            i += 1;
        }
        const essence_raw = trimOws(trimmed[0..semi_pos]);
        // Find '/' separating basetype and subtype
        let slash_pos: usize? = null;
        let j: usize = 0;
        while (j < essence_raw.len) {
            if (essence_raw[j] == '/') {
                slash_pos = j;
                break;
            }
            j += 1;
        }
        if (slash_pos == null) return null;
        const base_raw = essence_raw[0..slash_pos.?];
        const sub_raw = essence_raw[slash_pos.? + 1 .. essence_raw.len];
        if (!isValidMimePart(base_raw) || !isValidMimePart(sub_raw)) return null;

        // Lowercase allocate basetype, subtype, and essence
        let base_buf = unsafe { allocator.alloc(u8, base_raw.len) } catch return null;
        for (k of 0..base_raw.len) {
            base_buf[k] = toLowerByte(base_raw[k]);
        }
        let sub_buf = unsafe { allocator.alloc(u8, sub_raw.len) } catch {
            unsafe { allocator.free(base_buf); }
            return null;
        };
        for (k of 0..sub_raw.len) {
            sub_buf[k] = toLowerByte(sub_raw[k]);
        }
        let ess_buf = unsafe { allocator.alloc(u8, base_raw.len + 1 + sub_raw.len) } catch {
            unsafe { allocator.free(base_buf); }
            unsafe { allocator.free(sub_buf); }
            return null;
        };
        let ek: usize = 0;
        while (ek < base_buf.len) {
            ess_buf[ek] = base_buf[ek];
            ek += 1;
        }
        ess_buf[base_buf.len] = '/';
        ek = 0;
        while (ek < sub_buf.len) {
            ess_buf[base_buf.len + 1 + ek] = sub_buf[ek];
            ek += 1;
        }

        let m = Mime {
            basetype_str: base_buf,
            subtype_str: sub_buf,
            essence_str: ess_buf,
            params: std.ArrayList(MimeParam).empty,
            allocator: allocator,
        };

        // Parse parameters if present
        if (semi_pos < trimmed.len) {
            const param_src = trimmed[semi_pos + 1 .. trimmed.len];
            let pos: usize = 0;
            while (pos < param_src.len) {
                while (pos < param_src.len && (param_src[pos] == ' ' || param_src[pos] == '\t' || param_src[pos] == ';')) {
                    pos += 1;
                }
                if (pos >= param_src.len) break;
                const cur = param_src[pos..param_src.len];
                // Find '='
                let eq_pos: usize? = null;
                let p: usize = 0;
                while (p < cur.len && cur[p] != ';') {
                    if (cur[p] == '=') {
                        eq_pos = p;
                        break;
                    }
                    p += 1;
                }
                if (eq_pos == null) {
                    m.deinit();
                    return null;
                }
                const pname_raw = trimOws(cur[0..eq_pos.?]);
                if (!isValidToken(pname_raw)) {
                    m.deinit();
                    return null;
                }
                let pname_buf = unsafe { allocator.alloc(u8, pname_raw.len) } catch {
                    m.deinit();
                    return null;
                };
                for (k of 0..pname_raw.len) {
                    pname_buf[k] = toLowerByte(pname_raw[k]);
                }
                let vpos = pos + eq_pos.? + 1;
                while (vpos < param_src.len && (param_src[vpos] == ' ' || param_src[vpos] == '\t')) {
                    vpos += 1;
                }
                let pval_list = std.ArrayList(u8).empty;
                if (vpos < param_src.len && param_src[vpos] == '"') {
                    const after = parseQuotedString(allocator, param_src[vpos..param_src.len], &pval_list);
                    if (after == null) {
                        unsafe { allocator.free(pname_buf); }
                        pval_list.deinit(allocator);
                        m.deinit();
                        return null;
                    }
                    pos = param_src.len - after.?.len;
                } else {
                    let v_end = vpos;
                    while (v_end < param_src.len && param_src[v_end] != ';') {
                        v_end += 1;
                    }
                    const pval_raw = trimOws(param_src[vpos..v_end]);
                    if (pval_raw.len == 0) {
                        unsafe { allocator.free(pname_buf); }
                        pval_list.deinit(allocator);
                        m.deinit();
                        return null;
                    }
                    pval_list.appendSlice(allocator, pval_raw) catch {
                        unsafe { allocator.free(pname_buf); }
                        pval_list.deinit(allocator);
                        m.deinit();
                        return null;
                    };
                    pos = if (v_end < param_src.len) v_end + 1 else param_src.len;
                }
                const pval_owned = pval_list.toOwnedSlice(allocator) catch {
                    unsafe { allocator.free(pname_buf); }
                    pval_list.deinit(allocator);
                    m.deinit();
                    return null;
                };
                m.params.append(allocator, MimeParam {
                    name: pname_buf,
                    value: pval_owned,
                }) catch {
                    unsafe { allocator.free(pname_buf); }
                    unsafe { allocator.free(pval_owned); }
                    m.deinit();
                    return null;
                };
            }
        }
        return m;
    }

    /// Release all memory owned by this `Mime`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.basetype_str); }
        unsafe { _.allocator.free(_.subtype_str); }
        unsafe { _.allocator.free(_.essence_str); }
        let i: usize = 0;
        while (i < _.params.items.len) {
            _.params.items[i].deinit(_.allocator);
            i += 1;
        }
        _.params.deinit(_.allocator);
    }

    /// Deep-clone this `Mime`.
    pub fn clone(allocator: std.mem.Allocator): !Mime {
        const b = try unsafe { allocator.dupe(u8, _.basetype_str) };
        errdefer { unsafe { allocator.free(b); } }
        const s = try unsafe { allocator.dupe(u8, _.subtype_str) };
        errdefer { unsafe { allocator.free(s); } }
        const e = try unsafe { allocator.dupe(u8, _.essence_str) };
        errdefer { unsafe { allocator.free(e); } }
        let out = Mime {
            basetype_str: b,
            subtype_str: s,
            essence_str: e,
            params: std.ArrayList(MimeParam).empty,
            allocator: allocator,
        };
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.params.items.len) {
            const p = try _.params.items[i].clone(allocator);
            try out.params.append(allocator, p);
            i += 1;
        }
        return out;
    }

    /// Return the top-level media type (e.g. `"text"`).
    pub fn basetype(): []const u8 {
        return _.basetype_str;
    }

    /// Return the media subtype (e.g. `"html"`).
    pub fn subtype(): []const u8 {
        return _.subtype_str;
    }

    /// Return the essence `"basetype/subtype"` without parameters (e.g. `"text/html"`).
    pub fn essence(): []const u8 {
        return _.essence_str;
    }

    /// Look up a parameter value by name (case-insensitive), or `null`.
    pub fn param(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (eqIgnoreCase(_.params.items[i].name, name)) {
                return _.params.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Return the `charset` parameter if set.
    pub fn charset(): ([]const u8)? {
        return _.param("charset");
    }

    /// Insert or replace a parameter `(name, value)`.
    pub fn setParam(*_, name: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (eqIgnoreCase(_.params.items[i].name, name)) {
                unsafe { _.allocator.free(_.params.items[i].value); }
                _.params.items[i].value = try unsafe { _.allocator.dupe(u8, value) };
                return;
            }
            i += 1;
        }
        let nbuf = try unsafe { _.allocator.alloc(u8, name.len) };
        for (k of 0..name.len) {
            nbuf[k] = toLowerByte(name[k]);
        }
        errdefer { unsafe { _.allocator.free(nbuf); } }
        const vbuf = try unsafe { _.allocator.dupe(u8, value) };
        try _.params.append(_.allocator, MimeParam { name: nbuf, value: vbuf });
    }

    /// Remove a parameter by name (case-insensitive). Returns `true` if removed.
    pub fn removeParam(*_, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (eqIgnoreCase(_.params.items[i].name, name)) {
                let p = _.params.orderedRemove(i);
                p.deinit(_.allocator);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Check whether this MIME type matches `other` (supporting `*/*` and `type/*` wildcards).
    pub fn matches(other: Mime): bool {
        const base_ok = std.mem.eql(u8, _.basetype_str, "*")
            || std.mem.eql(u8, other.basetype_str, "*")
            || std.mem.eql(u8, _.basetype_str, other.basetype_str);
        if (!base_ok) return false;
        return std.mem.eql(u8, _.subtype_str, "*")
            || std.mem.eql(u8, other.subtype_str, "*")
            || std.mem.eql(u8, _.subtype_str, other.subtype_str);
    }

    /// Compare two `Mime` values by essence (`basetype/subtype`).
    pub fn eqlEssence(other: Mime): bool {
        return std.mem.eql(u8, _.essence_str, other.essence_str);
    }

    /// Format this `Mime` including all parameters into an owned string.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.essence_str);
        let i: usize = 0;
        while (i < _.params.items.len) {
            try out.append(allocator, ';');
            try out.appendSlice(allocator, _.params.items[i].name);
            try out.append(allocator, '=');
            const val = _.params.items[i].value;
            if (isValidToken(val)) {
                try out.appendSlice(allocator, val);
            } else {
                try out.append(allocator, '"');
                for (k of 0..val.len) {
                    if (val[k] == '"' || val[k] == '\\') {
                        try out.append(allocator, '\\');
                    }
                    try out.append(allocator, val[k]);
                }
                try out.append(allocator, '"');
            }
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    /// Guess a `Mime` type from a file extension (e.g. `"html"`, `"json"`, `"png"`).
    pub static fn fromExtension(allocator: std.mem.Allocator, ext: []const u8): Mime? {
        const s = mimeStrFromExtension(ext) orelse return null;
        return Mime.parse(allocator, s);
    }
}

fn isValidMimePart(s: []const u8): bool {
    if (std.mem.eql(u8, s, "*")) return true;
    return isValidToken(s);
}

/// Map a file extension (with or without leading `.`) to its canonical MIME string.
pub fn mimeStrFromExtension(raw_ext: []const u8): ([]const u8)? {
    const ext = if (raw_ext.len > 0 && raw_ext[0] == '.') raw_ext[1..raw_ext.len] else raw_ext;
    if (eqIgnoreCase(ext, "html") || eqIgnoreCase(ext, "htm")) return MIME_HTML;
    if (eqIgnoreCase(ext, "css")) return MIME_CSS;
    if (eqIgnoreCase(ext, "js") || eqIgnoreCase(ext, "mjs")) return MIME_JAVASCRIPT;
    if (eqIgnoreCase(ext, "json")) return MIME_JSON;
    if (eqIgnoreCase(ext, "txt") || eqIgnoreCase(ext, "text")) return MIME_PLAIN;
    if (eqIgnoreCase(ext, "xml")) return MIME_XML;
    if (eqIgnoreCase(ext, "svg")) return MIME_SVG;
    if (eqIgnoreCase(ext, "png")) return MIME_PNG;
    if (eqIgnoreCase(ext, "jpg") || eqIgnoreCase(ext, "jpeg")) return MIME_JPEG;
    if (eqIgnoreCase(ext, "gif")) return MIME_GIF;
    if (eqIgnoreCase(ext, "webp")) return MIME_WEBP;
    if (eqIgnoreCase(ext, "ico")) return MIME_ICO;
    if (eqIgnoreCase(ext, "wasm")) return MIME_WASM;
    if (eqIgnoreCase(ext, "pdf")) return MIME_PDF;
    if (eqIgnoreCase(ext, "mp4")) return MIME_MP4;
    if (eqIgnoreCase(ext, "webm")) return MIME_WEBM;
    if (eqIgnoreCase(ext, "ogg")) return MIME_OGG;
    if (eqIgnoreCase(ext, "mp3")) return MIME_MP3;
    if (eqIgnoreCase(ext, "wav")) return MIME_WAV;
    if (eqIgnoreCase(ext, "woff")) return MIME_WOFF;
    if (eqIgnoreCase(ext, "woff2")) return MIME_WOFF2;
    if (eqIgnoreCase(ext, "ttf")) return MIME_TTF;
    if (eqIgnoreCase(ext, "otf")) return MIME_OTF;
    if (eqIgnoreCase(ext, "csv")) return MIME_CSV;
    if (eqIgnoreCase(ext, "md") || eqIgnoreCase(ext, "markdown")) return MIME_MARKDOWN;
    if (eqIgnoreCase(ext, "yaml") || eqIgnoreCase(ext, "yml")) return MIME_YAML;
    if (eqIgnoreCase(ext, "toml")) return MIME_TOML;
    if (eqIgnoreCase(ext, "bin")) return MIME_BYTE_STREAM;
    return null;
}
