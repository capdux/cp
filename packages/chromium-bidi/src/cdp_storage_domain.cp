// packages/chromium-bidi/src/cdp_storage_domain.cp
// CDP Storage & Cookie partition key resolution (`StorageProcessor.js` + `Storage.getCookies`/`setCookies`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { BidiCookie, CookieSameSite, sameSiteStr } from "./storage_cookies.cp";
import { parseBidiUrl } from "./utils_core.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// W3C WebDriver BiDi `storage.PartitionKey` (`userContext` + optional `sourceOrigin`).
pub struct StoragePartitionKey {
    pub userContext: string = "default";
    pub sourceOrigin: string = "";

    pub fn formatJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"userContext\":");
        try appendJsonQuoted(alloc, &out, _.userContext);
        if (_.sourceOrigin.len > 0) {
            try out.appendSlice(alloc, ",\"sourceOrigin\":");
            try appendJsonQuoted(alloc, &out, _.sourceOrigin);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Extract origin (`scheme://host[:port]`) from a full URL for `sourceOrigin` partitioning.
pub fn extractOriginFromUrl(alloc: std.mem.Allocator, url: string): []u8! {
    const p = parseBidiUrl(url);
    if (!p.valid) return unsafe { alloc.dupe(u8, "null") };
    if (p.port.len > 0) {
        return std.fmt.allocPrint(alloc, "{s}://{s}:{s}", .{ p.protocol, p.hostname, p.port });
    }
    return std.fmt.allocPrint(alloc, "{s}://{s}", .{ p.protocol, p.hostname });
}

/// Validate `storage.PartitionDescriptor` (`context` vs `storageKey`) and resolve effective `StoragePartitionKey`.
pub fn resolveStoragePartition(
    contextId: string,
    contextUserContext: string,
    contextOrigin: string,
    explicitUserContext: string,
    explicitSourceOrigin: string,
): StoragePartitionKey {
    if (contextId.len > 0) {
        return StoragePartitionKey{
            userContext: if (contextUserContext.len > 0) contextUserContext else "default",
            sourceOrigin: contextOrigin,
        };
    }
    return StoragePartitionKey{
        userContext: if (explicitUserContext.len > 0) explicitUserContext else "default",
        sourceOrigin: explicitSourceOrigin,
    };
}

/// Format CDP `Storage.getCookies` params JSON for a given `browserContextId`.
pub fn formatCdpStorageGetCookies(alloc: std.mem.Allocator, browserContextId: string): []u8! {
    if (browserContextId.len == 0 || std.mem.eql(u8, browserContextId, "default")) {
        return unsafe { alloc.dupe(u8, "{}") };
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"browserContextId\":");
    try appendJsonQuoted(alloc, &out, browserContextId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format CDP `Storage.clearCookies` params JSON for a given `browserContextId`.
pub fn formatCdpStorageClearCookies(alloc: std.mem.Allocator, browserContextId: string): []u8! {
    return formatCdpStorageGetCookies(alloc, browserContextId);
}

/// Format CDP `Network.deleteCookies` params JSON for deleting a single cookie.
pub fn formatCdpDeleteCookieParams(alloc: std.mem.Allocator, name: string, domain: string, path: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"name\":");
    try appendJsonQuoted(alloc, &out, name);
    if (domain.len > 0) {
        try out.appendSlice(alloc, ",\"domain\":");
        try appendJsonQuoted(alloc, &out, domain);
    }
    if (path.len > 0) {
        try out.appendSlice(alloc, ",\"path\":");
        try appendJsonQuoted(alloc, &out, path);
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Check if a cookie is expired at Unix epoch timestamp `nowSec`.
pub fn isCookieExpired(c: BidiCookie, nowSec: u64): bool {
    if (exp := c.expiry) {
        return exp > 0 && nowSec >= exp;
    }
    return false;
}

/// Check if a cookie path matches a request URL path per RFC 6265 section 5.1.4.
pub fn cookiePathMatches(cookiePath: string, requestPath: string): bool {
    if (cookiePath.len == 0 || std.mem.eql(u8, cookiePath, "/")) return true;
    if (std.mem.eql(u8, cookiePath, requestPath)) return true;
    if (std.mem.startsWith(u8, requestPath, cookiePath)) {
        if (cookiePath[cookiePath.len - 1] == '/') return true;
        if (requestPath.len > cookiePath.len && requestPath[cookiePath.len] == '/') return true;
    }
    return false;
}
