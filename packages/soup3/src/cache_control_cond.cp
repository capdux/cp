// packages/soup3/src/cache_control_cond.cp — RFC 9111 Cache-Control, ETag, Vary & Conditional Request Evaluator

const std = @import("std");
import { Cacheability } from "./enums_flags.cp";
import { appendSlice } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";

pub struct CacheControl {
    pub no_cache: bool;
    pub no_store: bool;
    pub no_transform: bool;
    pub only_if_cached: bool;
    pub must_revalidate: bool;
    pub proxy_revalidate: bool;
    pub is_public: bool;
    pub is_private: bool;
    pub immutable: bool;
    pub max_age: (u64)?;
    pub s_maxage: (u64)?;
    pub max_stale: (u64)?;
    pub min_fresh: (u64)?;
    pub stale_while_revalidate: (u64)?;
    pub stale_if_error: (u64)?;

    pub static fn empty(): CacheControl {
        return CacheControl {
            no_cache: false,
            no_store: false,
            no_transform: false,
            only_if_cached: false,
            must_revalidate: false,
            proxy_revalidate: false,
            is_public: false,
            is_private: false,
            immutable: false,
            max_age: null,
            s_maxage: null,
            max_stale: null,
            min_fresh: null,
            stale_while_revalidate: null,
            stale_if_error: null,
        };
    }

    pub static fn parse(header: []const u8): CacheControl {
        let cc = CacheControl.empty();
        let pos: usize = 0;
        while (pos < header.len) {
            const comma = std.mem.indexOfScalarPos(u8, header, pos, ',') orelse header.len;
            const item = std.mem.trim(u8, header[pos..comma], " \t");
            if (item.len > 0) {
                if (eq := std.mem.indexOfScalar(u8, item, '=')) {
                    const k = std.mem.trim(u8, item[0..eq], " \t");
                    const v = std.mem.trim(u8, item[(eq + 1)..], " \t\"");
                    const num = std.fmt.parseInt(u64, v, 10) catch null;
                    if (std.ascii.eqlIgnoreCase(k, "max-age")) { cc.max_age = num; }
                    else if (std.ascii.eqlIgnoreCase(k, "s-maxage")) { cc.s_maxage = num; }
                    else if (std.ascii.eqlIgnoreCase(k, "max-stale")) { cc.max_stale = num; }
                    else if (std.ascii.eqlIgnoreCase(k, "min-fresh")) { cc.min_fresh = num; }
                    else if (std.ascii.eqlIgnoreCase(k, "stale-while-revalidate")) { cc.stale_while_revalidate = num; }
                    else if (std.ascii.eqlIgnoreCase(k, "stale-if-error")) { cc.stale_if_error = num; }
                } else {
                    if (std.ascii.eqlIgnoreCase(item, "no-cache")) { cc.no_cache = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "no-store")) { cc.no_store = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "no-transform")) { cc.no_transform = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "only-if-cached")) { cc.only_if_cached = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "must-revalidate")) { cc.must_revalidate = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "proxy-revalidate")) { cc.proxy_revalidate = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "public")) { cc.is_public = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "private")) { cc.is_private = true; }
                    else if (std.ascii.eqlIgnoreCase(item, "immutable")) { cc.immutable = true; }
                }
            }
            if (comma >= header.len) { break; }
            pos = comma + 1;
        }
        return cc;
    }

    pub fn freshnessLifetime(is_shared_cache: bool): (u64)? {
        if (is_shared_cache) {
            if (sm := _.s_maxage) { return sm; }
        }
        return _.max_age;
    }

    pub fn evaluateCacheability(is_shared_cache: bool, status_code: u32): Cacheability {
        if (_.no_store) {
            return Cacheability.fromBits(Cacheability.UNCACHEABLE);
        }
        if (is_shared_cache && _.is_private) {
            return Cacheability.fromBits(Cacheability.UNCACHEABLE);
        }
        if (status_code == 200 || status_code == 203 || status_code == 204
            || status_code == 206 || status_code == 300 || status_code == 301
            || status_code == 404 || status_code == 405 || status_code == 410)
        {
            let bits = Cacheability.CACHEABLE;
            if (_.no_cache || _.must_revalidate) {
                bits = bits | Cacheability.VALIDATES;
            }
            return Cacheability.fromBits(bits);
        }
        if (_.is_public || _.max_age != null || _.s_maxage != null) {
            return Cacheability.fromBits(Cacheability.CACHEABLE);
        }
        return Cacheability.fromBits(Cacheability.UNCACHEABLE);
    }

    pub fn format(buf: []u8): []const u8 {
        let w: usize = 0;
        let first = true;
        if (_.is_public) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "public");
            first = false;
        }
        if (_.is_private) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "private");
            first = false;
        }
        if (_.no_cache) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "no-cache");
            first = false;
        }
        if (_.no_store) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "no-store");
            first = false;
        }
        if (_.must_revalidate) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "must-revalidate");
            first = false;
        }
        if (_.immutable) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "immutable");
            first = false;
        }
        if (ma := _.max_age) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "max-age=");
            const s = std.fmt.bufPrint(buf[w..], "{d}", .{ma}) catch "";
            w = w + s.len;
            first = false;
        }
        if (sma := _.s_maxage) {
            if (!first) { w = appendSlice(buf, w, ", "); }
            w = appendSlice(buf, w, "s-maxage=");
            const s = std.fmt.bufPrint(buf[w..], "{d}", .{sma}) catch "";
            w = w + s.len;
        }
        return buf[0..w];
    }
}

// RFC 9110 EntityTag (strong & weak ETags)
pub struct EntityTag {
    pub weak: bool;
    pub tag: []const u8;

    pub static fn strong(tag: []const u8): EntityTag {
        return EntityTag { weak: false, tag: tag };
    }

    pub static fn weakTag(tag: []const u8): EntityTag {
        return EntityTag { weak: true, tag: tag };
    }

    pub static fn parse(raw_in: []const u8): (EntityTag)? {
        const s = std.mem.trim(u8, raw_in, " \t");
        if (s.len < 2) { return null; }
        let weak = false;
        let rest = s;
        if (std.mem.startsWith(u8, rest, "W/")) {
            weak = true;
            rest = rest[2..];
        }
        if (rest.len < 2 || rest[0] != '"' || rest[rest.len - 1] != '"') {
            return null;
        }
        return EntityTag { weak: weak, tag: rest[1..(rest.len - 1)] };
    }

    pub fn strongEqual(other: EntityTag): bool {
        return !_.weak && !other.weak && std.mem.eql(u8, _.tag, other.tag);
    }

    pub fn weakEqual(other: EntityTag): bool {
        return std.mem.eql(u8, _.tag, other.tag);
    }

    pub fn format(buf: []u8): []const u8 {
        let w: usize = 0;
        if (_.weak) { w = appendSlice(buf, w, "W/"); }
        w = appendSlice(buf, w, "\"");
        w = appendSlice(buf, w, _.tag);
        w = appendSlice(buf, w, "\"");
        return buf[0..w];
    }
}

pub enum PreconditionOutcome: u8 {
    Proceed = 0,
    NotModified304 = 1,
    PreconditionFailed412 = 2,
}

pub fn etagListMatches(header: []const u8, current: EntityTag, strong_cmp: bool): bool {
    const trimmed = std.mem.trim(u8, header, " \t");
    if (std.mem.eql(u8, trimmed, "*")) { return true; }
    let pos: usize = 0;
    while (pos < trimmed.len) {
        const comma = std.mem.indexOfScalarPos(u8, trimmed, pos, ',') orelse trimmed.len;
        const part = std.mem.trim(u8, trimmed[pos..comma], " \t");
        if (parsed := EntityTag.parse(part)) {
            if (strong_cmp) {
                if (parsed.strongEqual(current)) { return true; }
            } else {
                if (parsed.weakEqual(current)) { return true; }
            }
        }
        if (comma >= trimmed.len) { break; }
        pos = comma + 1;
    }
    return false;
}

pub fn evaluatePreconditions(
    method: []const u8,
    req_hdrs: MessageHeaders,
    current_etag: (EntityTag)?,
    last_modified_unix: (i64)?,
    if_modified_since_unix: (i64)?,
    if_unmodified_since_unix: (i64)?,
): PreconditionOutcome {
    // 1. If-Match
    if (im := req_hdrs.getOne("If-Match")) {
        if (cur := current_etag) {
            if (!etagListMatches(im, cur, true)) {
                return PreconditionOutcome.PreconditionFailed412;
            }
        } else {
            return PreconditionOutcome.PreconditionFailed412;
        }
    } else if (ius := if_unmodified_since_unix) {
        if (lm := last_modified_unix) {
            if (lm > ius) {
                return PreconditionOutcome.PreconditionFailed412;
            }
        }
    }

    // 2. If-None-Match
    const is_get_or_head = std.mem.eql(u8, method, "GET") || std.mem.eql(u8, method, "HEAD");
    if (inm := req_hdrs.getOne("If-None-Match")) {
        if (cur := current_etag) {
            if (etagListMatches(inm, cur, false)) {
                if (is_get_or_head) {
                    return PreconditionOutcome.NotModified304;
                }
                return PreconditionOutcome.PreconditionFailed412;
            }
        }
    } else if (is_get_or_head) {
        if (ims := if_modified_since_unix) {
            if (lm := last_modified_unix) {
                if (lm <= ims) {
                    return PreconditionOutcome.NotModified304;
                }
            }
        }
    }
    return PreconditionOutcome.Proceed;
}

pub fn varyHeadersMatch(vary_header: []const u8, stored_req: MessageHeaders, incoming_req: MessageHeaders): bool {
    const trimmed = std.mem.trim(u8, vary_header, " \t");
    if (trimmed.len == 0) { return true; }
    if (std.mem.eql(u8, trimmed, "*")) { return false; }
    let pos: usize = 0;
    while (pos < trimmed.len) {
        const comma = std.mem.indexOfScalarPos(u8, trimmed, pos, ',') orelse trimmed.len;
        const field = std.mem.trim(u8, trimmed[pos..comma], " \t");
        if (field.len > 0) {
            const v1 = stored_req.getOne(field) orelse "";
            const v2 = incoming_req.getOne(field) orelse "";
            if (!std.mem.eql(u8, v1, v2)) {
                return false;
            }
        }
        if (comma >= trimmed.len) { break; }
        pos = comma + 1;
    }
    return true;
}
