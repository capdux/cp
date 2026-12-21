// Response content-type classification, charset decoding, and parser dispatch for needle.
import { eqIgnoreCase, trim } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum BodyKind {
    Raw,
    Text,
    Json,
    Xml,
}

pub enum Charset {
    Utf8,
    Latin1,
    Ascii,
    Unknown,
}

/// Strip parameters (everything after `;`) and lowercase/trim media type.
pub fn extractMediaType(content_type: []const u8): []const u8 {
    if (semi := std.mem.indexOfScalar(u8, content_type, ';')) {
        return trim(content_type[0..semi]);
    }
    return trim(content_type);
}

/// Extract `charset=...` parameter from a Content-Type header if present.
pub fn extractCharset(content_type: []const u8): Charset {
    let it = std.mem.splitScalar(u8, content_type, ';');
    * = it.next(); // skip media type
    while (param_raw := it.next()) {
        const param = trim(param_raw);
        if (eq := std.mem.indexOfScalar(u8, param, '=')) {
            const k = trim(param[0..eq]);
            let v = trim(param[eq + 1 ..]);
            if (v.len >= 2 and v[0] == '"' and v[v.len - 1] == '"') {
                v = v[1 .. v.len - 1];
            }
            if (eqIgnoreCase(k, "charset")) {
                if (eqIgnoreCase(v, "utf-8") or eqIgnoreCase(v, "utf8")) return Charset.Utf8;
                if (eqIgnoreCase(v, "iso-8859-1") or eqIgnoreCase(v, "latin1") or eqIgnoreCase(v, "latin-1")) {
                    return Charset.Latin1;
                }
                if (eqIgnoreCase(v, "us-ascii") or eqIgnoreCase(v, "ascii")) return Charset.Ascii;
                return Charset.Unknown;
            }
        }
    }
    return Charset.Utf8;
}

/// Classify Content-Type into Json, Xml, Text, or Raw (matching needle's built-in parser map).
pub fn classifyContentType(content_type: []const u8): BodyKind {
    const mt = extractMediaType(content_type);
    if (eqIgnoreCase(mt, "application/json") or
        eqIgnoreCase(mt, "text/javascript") or
        eqIgnoreCase(mt, "application/javascript") or
        eqIgnoreCase(mt, "application/ld+json") or
        eqIgnoreCase(mt, "application/vnd.api+json") or
        std.mem.endsWith(u8, mt, "+json"))
    {
        return BodyKind.Json;
    }
    if (eqIgnoreCase(mt, "application/xml") or
        eqIgnoreCase(mt, "text/xml") or
        eqIgnoreCase(mt, "application/rss+xml") or
        eqIgnoreCase(mt, "application/atom+xml") or
        std.mem.endsWith(u8, mt, "+xml"))
    {
        return BodyKind.Xml;
    }
    if (std.mem.startsWith(u8, mt, "text/") or eqIgnoreCase(mt, "application/x-www-form-urlencoded")) {
        return BodyKind.Text;
    }
    return BodyKind.Raw;
}

/// Decode a raw byte buffer according to `charset` into a UTF-8 byte slice.
/// Latin-1 (ISO-8859-1) bytes >= 0x80 are transcoded to 2-byte UTF-8 sequences.
pub fn decodeCharset(allocator: std.mem.Allocator, raw: []const u8, charset: Charset): ![]u8 {
    if (charset == Charset.Latin1) {
        let out = OwnedBytes.init(allocator);
        for (b of raw) {
            if (b < 0x80) {
                try out.appendByte(b);
            } else {
                try out.appendByte(0xC0 | (b >> 6));
                try out.appendByte(0x80 | (b & 0x3F));
            }
        }
        return out.toOwnedSlice();
    }
    return unsafe { allocator.dupe(u8, raw) };
}

/// Check if a MIME type should be treated as JSON given parse_response setting.
pub fn shouldParseAsJson(content_type: []const u8, force_json: bool): bool {
    if (force_json) return true;
    return classifyContentType(content_type) == BodyKind.Json;
}

/// Check if a MIME type should be treated as XML given parse_response setting.
pub fn shouldParseAsXml(content_type: []const u8, force_xml: bool): bool {
    if (force_xml) return true;
    return classifyContentType(content_type) == BodyKind.Xml;
}

/// Resolve a redirect Location URL against a base URL (handles absolute, scheme-relative, and path-relative).
pub fn resolveRedirectUrl(allocator: std.mem.Allocator, base_url: []const u8, location: []const u8): ![]u8 {
    if (std.mem.startsWith(u8, location, "http://") or std.mem.startsWith(u8, location, "https://")) {
        return unsafe { allocator.dupe(u8, location) };
    }
    const scheme_end = std.mem.indexOf(u8, base_url, "://") orelse return unsafe { allocator.dupe(u8, location) };
    const scheme = base_url[0..scheme_end];
    if (std.mem.startsWith(u8, location, "//")) {
        return std.fmt.allocPrint(allocator, "{s}:{s}", .{ scheme, location });
    }
    const after_scheme = scheme_end + 3;
    const host_end = std.mem.indexOfScalarPos(u8, base_url, after_scheme, '/') orelse base_url.len;
    const origin = base_url[0..host_end];
    if (location.len > 0 and location[0] == '/') {
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ origin, location });
    }
    const last_slash = std.mem.lastIndexOfScalar(u8, base_url[host_end..], '/') orelse 0;
    const dir_prefix = base_url[0 .. host_end + last_slash + 1];
    return std.fmt.allocPrint(allocator, "{s}{s}", .{ dir_prefix, location });
}

/// Extract the path+query component of a full HTTP URL (e.g. "https://example.com/a/b?x=1" -> "/a/b?x=1").
pub fn extractUrlPath(url: []const u8): []const u8 {
    const scheme_end = std.mem.indexOf(u8, url, "://") orelse return url;
    const after_scheme = scheme_end + 3;
    const slash = std.mem.indexOfScalarPos(u8, url, after_scheme, '/') orelse return "/";
    return url[slash..];
}

/// Normalize a URL by prepending "http://" when no scheme is present (matching needle behavior).
pub fn normalizeUrl(allocator: std.mem.Allocator, raw_url: []const u8): ![]u8 {
    if (std.mem.indexOf(u8, raw_url, "://") != null) {
        return unsafe { allocator.dupe(u8, raw_url) };
    }
    return std.fmt.allocPrint(allocator, "http://{s}", .{raw_url});
}
