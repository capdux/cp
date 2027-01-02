// packages/chromium-bidi/src/storage_cookies.cp
// Pure-CP port of `src/bidiMapper/modules/storage/StorageProcessor.js`:
// RFC 6265 cookie jar, partition keys (userContext + sourceOrigin), getCookies / setCookie / deleteCookies.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

/// WebDriver BiDi `network.SameSite`.
pub enum CookieSameSite {
    Strict = 0,
    Lax = 1,
    None = 2,
    Default = 3,
}

pub fn sameSiteStr(s: CookieSameSite): string {
    return switch (s) {
        CookieSameSite.Strict => "strict",
        CookieSameSite.Lax => "lax",
        CookieSameSite.None => "none",
        CookieSameSite.Default => "default",
    };
}

/// WebDriver BiDi `network.Cookie`.
pub struct BidiCookie {
    pub name: string = "";
    pub value: string = "";
    pub domain: string = "";
    pub path: string = "/";
    pub httpOnly: bool = false;
    pub secure: bool = false;
    pub sameSite: CookieSameSite = CookieSameSite.None;
    pub expiry: u64? = null;
    pub userContextId: string = "default";
    pub sourceOrigin: string = "";

    pub fn byteSize(): usize {
        return _.name.len + _.value.len;
    }
}

/// Filter criteria for `storage.getCookies` and `storage.deleteCookies`.
pub struct CookieFilter {
    pub name: string = "";
    pub value: string = "";
    pub domain: string = "";
    pub path: string = "";
    pub httpOnly: bool? = null;
    pub secure: bool? = null;
    pub sameSite: CookieSameSite? = null;
    pub userContextId: string = "";

    pub fn matches(c: BidiCookie): bool {
        if (_.userContextId.len > 0 && !std.mem.eql(u8, _.userContextId, c.userContextId)) return false;
        if (_.name.len > 0 && !std.mem.eql(u8, _.name, c.name)) return false;
        if (_.value.len > 0 && !std.mem.eql(u8, _.value, c.value)) return false;
        if (_.domain.len > 0 && !domainMatches(c.domain, _.domain)) return false;
        if (_.path.len > 0 && !std.mem.eql(u8, _.path, c.path)) return false;
        if (ho := _.httpOnly) {
            if (c.httpOnly != ho) return false;
        }
        if (sec := _.secure) {
            if (c.secure != sec) return false;
        }
        if (ss := _.sameSite) {
            if (c.sameSite != ss) return false;
        }
        return true;
    }
}

/// RFC 6265 cookie domain matching (exact match or `.example.com` subdomain match).
pub fn domainMatches(cookieDomain: string, targetDomain: string): bool {
    if (eqIgnoreCase(cookieDomain, targetDomain)) return true;
    if (cookieDomain.len > 1 && cookieDomain[0] == '.') {
        const suffix = cookieDomain[1..];
        if (eqIgnoreCase(suffix, targetDomain)) return true;
        if (targetDomain.len > cookieDomain.len &&
            eqIgnoreCase(targetDomain[targetDomain.len - cookieDomain.len ..], cookieDomain)) {
            return true;
        }
    }
    return false;
}

/// Partitioned browser cookie storage (`StorageProcessor.js`).
pub struct CookieStorage {
    pub cookies: ManagedVec<BidiCookie>;

    pub static fn init(): CookieStorage {
        return CookieStorage{ cookies: ManagedVec<BidiCookie>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.cookies.deinit();
    }

    /// Set or replace a cookie (`storage.setCookie`).
    pub fn setCookie(*_, alloc: std.mem.Allocator, cookie: BidiCookie): BidiException?! {
        if (cookie.name.len == 0 || cookie.domain.len == 0) {
            return BidiException{ errorCode: .UnableToSetCookie, message: "Cookie requires non-empty name and domain" };
        }
        if (cookie.sameSite == CookieSameSite.None && !cookie.secure) {
            return BidiException{ errorCode: .UnableToSetCookie, message: "SameSite=None cookies must be Secure" };
        }
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            const c = _.cookies.items[i];
            if (std.mem.eql(u8, c.userContextId, cookie.userContextId) &&
                std.mem.eql(u8, c.name, cookie.name) &&
                eqIgnoreCase(c.domain, cookie.domain) &&
                std.mem.eql(u8, c.path, cookie.path)) {
                _.cookies.items[i] = cookie;
                return null;
            }
            i += 1;
        }
        if (_.cookies.capacity() == 0) _.cookies.alloc = alloc;
        try _.cookies.push(cookie);
        return null;
    }

    /// Retrieve all cookies matching `filter` (`storage.getCookies`).
    pub fn getCookies(alloc: std.mem.Allocator, filter: CookieFilter): ManagedVec<BidiCookie>! {
        let out = ManagedVec<BidiCookie>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (filter.matches(_.cookies.items[i])) {
                try out.push(_.cookies.items[i]);
            }
            i += 1;
        }
        return out;
    }

    /// Delete all cookies matching `filter` (`storage.deleteCookies`) and return count deleted.
    pub fn deleteCookies(*_, filter: CookieFilter): usize {
        let deleted: usize = 0;
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (filter.matches(_.cookies.items[i])) {
                * = _.cookies.orderedRemove(i);
                deleted += 1;
            } else {
                i += 1;
            }
        }
        return deleted;
    }

    pub fn count(): usize {
        return _.cookies.items.len;
    }
}
