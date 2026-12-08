// RFC 7234 HTTP Cache Freshness, Storeability, Vary Matching, and Conditional
// Request Evaluation Engine.
// Integrates Request, Response, StatusCode, Method, CacheControl, Age, Expires,
// ETag, IfMatch, IfNoneMatch, IfModifiedSince, IfUnmodifiedSince, LastModified, and Vary.

import { eqIgnoreCase } from "cap:ascii";
import { Method } from "./method.cp";
import { StatusCode } from "./status_code.cp";
import { Headers, AUTHORIZATION } from "./headers.cp";
import { Age, Expires, CacheControl, CacheDirectiveKind } from "./cache.cp";
import {
    ETag,
    IfMatch,
    IfNoneMatch,
    IfModifiedSince,
    IfUnmodifiedSince,
    LastModified,
    Vary,
} from "./conditional.cp";
import { DateHeader } from "./transfer_proxies_security.cp";
import { Request, Response } from "./request_response.cp";
import { HttpDateTime } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Cache Storeability & Freshness Evaluation (RFC 7234 Section 3 & 4)
// ============================================================================

/// Outcome of evaluating whether an HTTP response may be stored in a cache.
pub enum CacheStoreDecision {
    /// Response may be stored in both shared (CDN/proxy) and private (browser) caches.
    StorableShared,
    /// Response may only be stored in a private (single-user) cache.
    StorablePrivate,
    /// Response MUST NOT be stored in any cache (`no-store`, uncacheable status, etc.).
    NotStorable,
}

/// Evaluate whether a response to `req_method` may be stored in a cache per RFC 7234 Section 3.
pub fn evaluateResponseStoreability(
    allocator: std.mem.Allocator,
    req_method: Method,
    req_headers: *const Headers,
    res_status: StatusCode,
    res_headers: *const Headers,
): CacheStoreDecision {
    if (!req_method.isCacheable()) {
        return CacheStoreDecision.NotStorable;
    }

    // Check request Cache-Control: no-store
    const req_cc_opt = CacheControl.fromHeaders(allocator, req_headers);
    if (req_cc_opt != null) {
        let req_cc = req_cc_opt.?;
        defer req_cc.deinit();
        if (req_cc.containsKind(CacheDirectiveKind.NoStore)) {
            return CacheStoreDecision.NotStorable;
        }
    }

    let is_private = false;
    let is_public = false;
    let has_explicit_lifetime = false;

    // Check response Cache-Control
    const res_cc_opt = CacheControl.fromHeaders(allocator, res_headers);
    if (res_cc_opt != null) {
        let res_cc = res_cc_opt.?;
        defer res_cc.deinit();
        if (res_cc.containsKind(CacheDirectiveKind.NoStore)) {
            return CacheStoreDecision.NotStorable;
        }
        if (res_cc.containsKind(CacheDirectiveKind.Private)) {
            is_private = true;
        }
        if (res_cc.containsKind(CacheDirectiveKind.Public)) {
            is_public = true;
        }
        if (res_cc.maxAge() != null || res_cc.containsKind(CacheDirectiveKind.SMaxAge)) {
            has_explicit_lifetime = true;
        }
    }

    if (Expires.fromHeaders(res_headers) != null) {
        has_explicit_lifetime = true;
    }

    // Status code must be cacheable by default unless explicit lifetime or public is present
    if (!res_status.isCacheableByDefault() && !has_explicit_lifetime && !is_public) {
        return CacheStoreDecision.NotStorable;
    }

    // Requests with Authorization are not storable in shared caches unless public/must-revalidate/s-maxage
    if (req_headers.contains(AUTHORIZATION) && !is_public) {
        return CacheStoreDecision.StorablePrivate;
    }

    if (is_private) {
        return CacheStoreDecision.StorablePrivate;
    }
    return CacheStoreDecision.StorableShared;
}

/// Compute the freshness lifetime in seconds for a cached response per RFC 7234 Section 4.2.1.
/// Precedence: `s-maxage` (if `is_shared`) > `max-age` > `Expires - Date` > heuristic (0).
pub fn computeFreshnessLifetime(
    allocator: std.mem.Allocator,
    res_headers: *const Headers,
    is_shared: bool,
): u64 {
    const cc_opt = CacheControl.fromHeaders(allocator, res_headers);
    if (cc_opt != null) {
        let cc = cc_opt.?;
        defer cc.deinit();
        if (is_shared) {
            let i: usize = 0;
            while (i < cc.directives.items.len) {
                if (cc.directives.items[i].kind == CacheDirectiveKind.SMaxAge) {
                    return cc.directives.items[i].seconds ?? 0;
                }
                i += 1;
            }
        }
        const ma = cc.maxAge();
        if (ma != null) return ma.?;
    }

    const exp_opt = Expires.fromHeaders(res_headers);
    const date_opt = DateHeader.fromHeaders(res_headers);
    if (exp_opt != null && date_opt != null) {
        const diff = exp_opt.?.date.toUnixSeconds() - date_opt.?.date.toUnixSeconds();
        if (diff > 0) return @intCast(diff);
        return 0;
    }

    return 0;
}

/// Compute the current age of a cached response in seconds at `now` per RFC 7234 Section 4.2.3.
pub fn computeCurrentAge(
    res_headers: *const Headers,
    response_received_at: HttpDateTime,
    now: HttpDateTime,
): u64 {
    let apparent_age: i64 = 0;
    const date_opt = DateHeader.fromHeaders(res_headers);
    if (date_opt != null) {
        const diff = response_received_at.toUnixSeconds() - date_opt.?.date.toUnixSeconds();
        if (diff > 0) apparent_age = diff;
    }

    let age_hdr: i64 = 0;
    const age_opt = Age.fromHeaders(res_headers);
    if (age_opt != null) {
        age_hdr = @intCast(age_opt.?.seconds());
    }

    const initial_age = if (age_hdr > apparent_age) age_hdr else apparent_age;
    let resident_time = now.toUnixSeconds() - response_received_at.toUnixSeconds();
    if (resident_time < 0) resident_time = 0;

    const total = initial_age + resident_time;
    if (total < 0) return 0;
    return @intCast(total);
}

/// Freshness state of a cached response.
pub enum FreshnessState {
    Fresh,
    StaleMustRevalidate,
    StaleCanServeWhileRevalidating,
    Stale,
}

/// Determine whether a cached response is fresh or stale at `now`.
pub fn evaluateFreshness(
    allocator: std.mem.Allocator,
    res_headers: *const Headers,
    response_received_at: HttpDateTime,
    now: HttpDateTime,
    is_shared: bool,
): FreshnessState {
    const cc_opt = CacheControl.fromHeaders(allocator, res_headers);
    let must_reval = false;
    let no_cache = false;
    let swr_secs: u64 = 0;

    if (cc_opt != null) {
        let cc = cc_opt.?;
        defer cc.deinit();
        if (cc.containsKind(CacheDirectiveKind.NoCache)) no_cache = true;
        if (cc.containsKind(CacheDirectiveKind.MustRevalidate)) must_reval = true;
        let i: usize = 0;
        while (i < cc.directives.items.len) {
            if (cc.directives.items[i].kind == CacheDirectiveKind.StaleWhileRevalidate) {
                swr_secs = cc.directives.items[i].seconds ?? 0;
            }
            i += 1;
        }
    }

    if (no_cache) return FreshnessState.StaleMustRevalidate;

    const lifetime = computeFreshnessLifetime(allocator, res_headers, is_shared);
    const age = computeCurrentAge(res_headers, response_received_at, now);
    if (age < lifetime) return FreshnessState.Fresh;

    const stale_by = age - lifetime;
    if (swr_secs > 0 && stale_by <= swr_secs) {
        return FreshnessState.StaleCanServeWhileRevalidating;
    }
    if (must_reval) return FreshnessState.StaleMustRevalidate;
    return FreshnessState.Stale;
}

// ============================================================================
// Vary Header Matching (RFC 7234 Section 4.1)
// ============================================================================

/// Check whether a new request's headers match a cached request's headers for all
/// selecting header fields listed in the cached response's `Vary` header.
pub fn matchesVary(
    allocator: std.mem.Allocator,
    cached_req_headers: *const Headers,
    incoming_req_headers: *const Headers,
    cached_res_headers: *const Headers,
): bool {
    const vary_opt = Vary.fromHeaders(allocator, cached_res_headers);
    if (vary_opt == null) return true;
    let vary = vary_opt.?;
    defer vary.deinit();

    // `Vary: *` never matches any subsequent request
    if (vary.is_any) return false;

    let i: usize = 0;
    while (i < vary.names.items.len) {
        const hname = vary.names.items[i].asStr();
        const a = cached_req_headers.getStr(hname);
        const b = incoming_req_headers.getStr(hname);
        if (a == null && b == null) {
            i += 1;
            continue;
        }
        if (a == null || b == null) return false;
        if (!eqIgnoreCase(a.?, b.?)) return false;
        i += 1;
    }
    return true;
}

// ============================================================================
// RFC 7232 Section 6 Conditional Request Precondition Evaluation
// ============================================================================

/// Outcome of evaluating RFC 7232 conditional request headers (`If-Match`,
/// `If-Unmodified-Since`, `If-None-Match`, `If-Modified-Since`) against a resource.
pub enum PreconditionOutcome {
    /// Proceed normally with generating the response.
    Proceed,
    /// Respond with `304 Not Modified`.
    NotModified,
    /// Respond with `412 Precondition Failed`.
    PreconditionFailed,
}

/// Evaluate RFC 7232 Section 6 preconditions in exact normative precedence order:
/// 1. `If-Match` -> `412` if mismatch
/// 2. `If-Unmodified-Since` (only if `If-Match` absent) -> `412` if modified
/// 3. `If-None-Match` -> `304` (GET/HEAD) or `412` (other methods) if match
/// 4. `If-Modified-Since` (only if `If-None-Match` absent and GET/HEAD) -> `304` if unmodified
pub fn evaluatePreconditions(
    allocator: std.mem.Allocator,
    method: Method,
    req_headers: *const Headers,
    current_etag: (*const ETag)?,
    last_modified: HttpDateTime?,
): PreconditionOutcome {
    // Step 1: If-Match
    const im_opt = IfMatch.fromHeaders(allocator, req_headers);
    if (im_opt != null) {
        let im = im_opt.?;
        defer im.deinit();
        if (current_etag == null || !im.matches(current_etag.?.*)) {
            return PreconditionOutcome.PreconditionFailed;
        }
    } else {
        // Step 2: If-Unmodified-Since
        const ius_opt = IfUnmodifiedSince.fromHeaders(req_headers);
        if (ius_opt != null && last_modified != null) {
            if (!ius_opt.?.isUnmodified(last_modified.?)) {
                return PreconditionOutcome.PreconditionFailed;
            }
        }
    }

    // Step 3: If-None-Match
    const inm_opt = IfNoneMatch.fromHeaders(allocator, req_headers);
    if (inm_opt != null) {
        let inm = inm_opt.?;
        defer inm.deinit();
        if (current_etag != null && inm.matches(current_etag.?.*)) {
            if (method == Method.Get || method == Method.Head) {
                return PreconditionOutcome.NotModified;
            }
            return PreconditionOutcome.PreconditionFailed;
        }
    } else if (method == Method.Get || method == Method.Head) {
        // Step 4: If-Modified-Since
        const ims_opt = IfModifiedSince.fromHeaders(req_headers);
        if (ims_opt != null && last_modified != null) {
            if (!ims_opt.?.isModified(last_modified.?)) {
                return PreconditionOutcome.NotModified;
            }
        }
    }

    return PreconditionOutcome.Proceed;
}
