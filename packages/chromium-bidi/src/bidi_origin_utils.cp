// packages/chromium-bidi/src/bidi_origin_utils.cp
// WHATWG URL Origin parsing, Same-Origin / Same-Site comparison, and Potentially Trustworthy origin checks.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { parseBidiUrl, defaultPortForProtocol } from "./utils_core.cp";

/// Parsed tuple origin (`scheme`, `host`, `port`) or opaque `"null"` origin.
pub struct ParsedOrigin {
    pub isOpaque: bool = true;
    pub scheme: string = "";
    pub host: string = "";
    pub port: string = "";

    pub fn format(alloc: std.mem.Allocator): []u8! {
        if (_.isOpaque) return unsafe { alloc.dupe(u8, "null") };
        const defPort = defaultPortForProtocol(_.scheme);
        if (_.port.len > 0 && !std.mem.eql(u8, _.port, defPort)) {
            return std.fmt.allocPrint(alloc, "{s}://{s}:{s}", .{ _.scheme, _.host, _.port });
        }
        return std.fmt.allocPrint(alloc, "{s}://{s}", .{ _.scheme, _.host });
    }
}

/// Parse a URL string into a WHATWG `ParsedOrigin`.
pub fn parseUrlOrigin(url: string): ParsedOrigin {
    const p = parseBidiUrl(url);
    if (!p.valid) return ParsedOrigin{ isOpaque: true };
    const effPort = if (p.port.len > 0) p.port else defaultPortForProtocol(p.protocol);
    return ParsedOrigin{
        isOpaque: false,
        scheme: p.protocol,
        host: p.hostname,
        port: effPort,
    };
}

/// Check if two URLs share the exact same WHATWG tuple origin (scheme, host, effective port).
pub fn isSameOriginUrl(urlA: string, urlB: string): bool {
    const a = parseUrlOrigin(urlA);
    const b = parseUrlOrigin(urlB);
    if (a.isOpaque || b.isOpaque) return false;
    return eqIgnoreCase(a.scheme, b.scheme) &&
        eqIgnoreCase(a.host, b.host) &&
        std.mem.eql(u8, a.port, b.port);
}

/// Check if a URL origin is potentially trustworthy (W3C Secure Contexts: `https:`, `wss:`, `localhost`, `127.0.0.1`, `::1`).
pub fn isPotentiallyTrustworthyUrl(url: string): bool {
    const o = parseUrlOrigin(url);
    if (o.isOpaque) return false;
    if (eqIgnoreCase(o.scheme, "https") || eqIgnoreCase(o.scheme, "wss")) return true;
    if (eqIgnoreCase(o.host, "localhost") || std.mem.endsWith(u8, o.host, ".localhost")) return true;
    if (std.mem.eql(u8, o.host, "127.0.0.1") || std.mem.eql(u8, o.host, "::1") || std.mem.eql(u8, o.host, "[::1]")) {
        return true;
    }
    return false;
}

/// Extract registrable eTLD+1 approximation (last two DNS labels) for schemeful same-site comparison.
pub fn registrableSiteHost(host: string): string {
    const lastDot = std.mem.lastIndexOfScalar(u8, host, '.') orelse return host;
    if (lastDot == 0) return host;
    const prevDot = std.mem.lastIndexOfScalar(u8, host[0..lastDot], '.') orelse return host;
    return host[prevDot + 1 ..];
}

/// Check if two URLs are schemefully same-site (same scheme + same registrable eTLD+1 host).
pub fn isSchemefulSameSite(urlA: string, urlB: string): bool {
    const a = parseUrlOrigin(urlA);
    const b = parseUrlOrigin(urlB);
    if (a.isOpaque || b.isOpaque) return false;
    if (!eqIgnoreCase(a.scheme, b.scheme)) return false;
    return eqIgnoreCase(registrableSiteHost(a.host), registrableSiteHost(b.host));
}
