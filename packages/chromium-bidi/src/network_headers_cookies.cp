// packages/chromium-bidi/src/network_headers_cookies.cp
// RFC 6265 Set-Cookie parser/formatter, HTTP Basic auth codec, RFC 7230 header validation,
// and MIME / Content-Encoding classifiers (`NetworkUtils.js` + `StorageProcessor.js`).

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { BidiCookie, CookieSameSite, sameSiteStr } from "./storage_cookies.cp";

/// Parse an HTTP `Set-Cookie` header string into a `BidiCookie` (`NetworkUtils.js`).
pub fn parseSetCookieHeader(header: string, defaultDomain: string): BidiCookie? {
    let it = std.mem.splitScalar(u8, header, ';');
    const firstPart = trim(it.next() orelse return null);
    const eqPos = std.mem.indexOfScalar(u8, firstPart, '=') orelse return null;
    const name = trim(firstPart[0..eqPos]);
    const val = trim(firstPart[eqPos + 1 ..]);
    if (name.len == 0) return null;

    let cookie = BidiCookie{
        name: name,
        value: val,
        domain: defaultDomain,
        path: "/",
        httpOnly: false,
        secure: false,
        sameSite: CookieSameSite.Lax,
    };

    while (attrRaw := it.next()) {
        const attr = trim(attrRaw);
        if (attr.len == 0) continue;
        if (eqIgnoreCase(attr, "HttpOnly")) {
            cookie.httpOnly = true;
        } else if (eqIgnoreCase(attr, "Secure")) {
            cookie.secure = true;
        } else if (aEq := std.mem.indexOfScalar(u8, attr, '=')) {
            const ak = trim(attr[0..aEq]);
            const av = trim(attr[aEq + 1 ..]);
            if (eqIgnoreCase(ak, "Domain")) {
                cookie.domain = av;
            } else if (eqIgnoreCase(ak, "Path")) {
                cookie.path = av;
            } else if (eqIgnoreCase(ak, "SameSite")) {
                if (eqIgnoreCase(av, "Strict")) {
                    cookie.sameSite = CookieSameSite.Strict;
                } else if (eqIgnoreCase(av, "Lax")) {
                    cookie.sameSite = CookieSameSite.Lax;
                } else if (eqIgnoreCase(av, "None")) {
                    cookie.sameSite = CookieSameSite.None;
                }
            } else if (eqIgnoreCase(ak, "Max-Age")) {
                if (secs := std.fmt.parseInt(u64, av, 10) catch null) {
                    cookie.expiry = secs;
                }
            }
        }
    }
    return cookie;
}

/// Format a `BidiCookie` as an HTTP `Set-Cookie` response header value.
pub fn formatSetCookieHeader(alloc: std.mem.Allocator, c: BidiCookie): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, c.name);
    try out.append(alloc, '=');
    try out.appendSlice(alloc, c.value);
    if (c.domain.len > 0) {
        try out.appendSlice(alloc, "; Domain=");
        try out.appendSlice(alloc, c.domain);
    }
    if (c.path.len > 0) {
        try out.appendSlice(alloc, "; Path=");
        try out.appendSlice(alloc, c.path);
    }
    if (c.secure) try out.appendSlice(alloc, "; Secure");
    if (c.httpOnly) try out.appendSlice(alloc, "; HttpOnly");
    try out.appendSlice(alloc, "; SameSite=");
    try out.appendSlice(alloc, sameSiteStr(c.sameSite));
    return out.toOwnedSlice(alloc);
}

/// Encode HTTP Basic authentication header (`"Basic " + base64(user + ":" + pass)`).
pub fn encodeBasicAuthHeader(alloc: std.mem.Allocator, username: string, password: string): []u8! {
    const raw = try std.fmt.allocPrint(alloc, "{s}:{s}", .{ username, password });
    defer alloc.free(raw);
    const b64 = try Base64.encode(alloc, raw);
    defer alloc.free(b64);
    return std.fmt.allocPrint(alloc, "Basic {s}", .{ b64 });
}

/// Validate an HTTP header name per RFC 7230 token grammar (no whitespace, CTLs, or separators).
pub fn isValidHttpHeaderName(name: string): bool {
    if (name.len == 0) return false;
    let i: usize = 0;
    while (i < name.len) {
        const ch = name[i];
        const ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '!' || ch == '#' || ch == '$' || ch == '%' ||
            ch == '&' || ch == '\'' || ch == '*' || ch == '+' || ch == '^' || ch == '`' || ch == '|' || ch == '~';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Validate an HTTP header value (reject CR/LF injection).
pub fn isValidHttpHeaderValue(val: string): bool {
    let i: usize = 0;
    while (i < val.len) {
        if (val[i] == '\r' || val[i] == '\n' || val[i] == 0) return false;
        i += 1;
    }
    return true;
}

/// Classify whether a MIME type represents textual content (safe for UTF-8 vs base64 encoding).
pub fn isTextualMimeType(mime: string): bool {
    const s = trim(mime);
    if (std.mem.startsWith(u8, s, "text/")) return true;
    if (std.mem.indexOf(u8, s, "json") != null) return true;
    if (std.mem.indexOf(u8, s, "xml") != null) return true;
    if (std.mem.indexOf(u8, s, "javascript") != null) return true;
    if (std.mem.indexOf(u8, s, "ecmascript") != null) return true;
    if (std.mem.indexOf(u8, s, "x-www-form-urlencoded") != null) return true;
    return false;
}
