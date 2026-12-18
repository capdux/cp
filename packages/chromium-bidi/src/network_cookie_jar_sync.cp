// packages/chromium-bidi/src/network_cookie_jar_sync.cp
// Synchronizes cookies between `Network.responseReceivedExtraInfo` (`Set-Cookie`) and `CookieStorage`.

const std = @import("std");
import { CookieStorage, BidiCookie } from "./storage_cookies.cp";
import { parseSetCookieHeader } from "./network_headers_cookies.cp";

/// Sync summary returned after ingesting `Set-Cookie` headers from an HTTP response.
pub struct CookieSyncStats {
    pub parsedCount: usize = 0,
    pub storedCount: usize = 0,
    pub rejectedCount: usize = 0;
}

/// Parse an array of `Set-Cookie` response header values and store valid cookies into `jar`.
pub fn syncResponseSetCookies(
    alloc: std.mem.Allocator,
    jar: *CookieStorage,
    setCookieHeaders: []const string,
    defaultDomain: string,
    userContextId: string,
): CookieSyncStats! {
    let stats = CookieSyncStats{};
    let i: usize = 0;
    while (i < setCookieHeaders.len) {
        if (parsed := parseSetCookieHeader(setCookieHeaders[i], defaultDomain)) {
            stats.parsedCount += 1;
            let c = parsed;
            c.userContextId = if (userContextId.len > 0) userContextId else "default";
            if ((try jar.setCookie(alloc, c)) == null) {
                stats.storedCount += 1;
            } else {
                stats.rejectedCount += 1;
            }
        } else {
            stats.rejectedCount += 1;
        }
        i += 1;
    }
    return stats;
}

/// Build an HTTP `Cookie:` request header from all matching cookies in `jar` for `(domain, path, isSecure)`.
pub fn buildRequestCookieHeader(
    alloc: std.mem.Allocator,
    jar: CookieStorage,
    domain: string,
    path: string,
    isSecure: bool,
    userContextId: string,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let written: usize = 0;
    let i: usize = 0;
    while (i < jar.cookies.items.len) {
        const c = jar.cookies.items[i];
        const ucOk = std.mem.eql(u8, c.userContextId, userContextId);
        const secOk = !c.secure || isSecure;
        const domOk = std.mem.eql(u8, c.domain, domain) ||
            (c.domain.len > 1 && c.domain[0] == '.' && std.mem.endsWith(u8, domain, c.domain));
        const pathOk = c.path.len == 0 || std.mem.startsWith(u8, path, c.path);
        if (ucOk && secOk && domOk && pathOk) {
            if (written > 0) try out.appendSlice(alloc, "; ");
            try out.appendSlice(alloc, c.name);
            try out.append(alloc, '=');
            try out.appendSlice(alloc, c.value);
            written += 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}
