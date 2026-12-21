// Header iterators (Iter, Names, Values), multi-hop ForwardedList with X-Forwarded-* fallback,
// Accept-Language & Accept-Charset quality-weighted negotiation, and UpgradeSender/Receiver.
// Ported 1:1 from crates.io/http-types@2.12.0 src/headers/{iter,names,values}.rs,
// src/proxies/forwarded.rs, and src/upgrade/{sender,receiver}.rs.

import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    HeaderEntry,
    HeaderName,
    HeaderValue,
    HeaderValues,
    ACCEPT_LANGUAGE,
    ACCEPT_CHARSET,
    FORWARDED,
    X_FORWARDED_FOR,
    X_FORWARDED_HOST,
    X_FORWARDED_PROTO,
} from "./headers.cp";
import { Forwarded, UpgradeConnection } from "./transfer_proxies_security.cp";
import { trimOws, parseWeightedItem, appendQualityParam } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Headers Iterators (from src/headers/iter.rs, names.rs, values.rs)
// ============================================================================

/// Iterator over `(HeaderName, HeaderValues)` entries in a `Headers` map.
pub struct HeadersIter {
    pub entries: []const HeaderEntry,
    pub index: usize,

    pub static fn init(headers: *const Headers): HeadersIter {
        return HeadersIter {
            entries: headers.entries.items,
            index: 0,
        };
    }

    pub fn next(*_): (*const HeaderEntry)? {
        if (_.index >= _.entries.len) return null;
        const ptr = &_.entries[_.index];
        _.index += 1;
        return ptr;
    }

    pub fn remaining(): usize {
        if (_.index >= _.entries.len) return 0;
        return _.entries.len - _.index;
    }
}

/// Iterator over `HeaderName` strings in a `Headers` map (`http_types::headers::Names`).
pub struct HeaderNamesIter {
    pub entries: []const HeaderEntry,
    pub index: usize,

    pub static fn init(headers: *const Headers): HeaderNamesIter {
        return HeaderNamesIter {
            entries: headers.entries.items,
            index: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.index >= _.entries.len) return null;
        const name = _.entries[_.index].name.asStr();
        _.index += 1;
        return name;
    }
}

/// Flat iterator over all individual `HeaderValue`s across all header names
/// (`http_types::headers::Values`).
pub struct HeaderValuesIter {
    pub entries: []const HeaderEntry,
    pub entry_idx: usize,
    pub val_idx: usize,

    pub static fn init(headers: *const Headers): HeaderValuesIter {
        return HeaderValuesIter {
            entries: headers.entries.items,
            entry_idx: 0,
            val_idx: 0,
        };
    }

    pub fn next(*_): ([]const u8)? {
        while (_.entry_idx < _.entries.len) {
            const hv = _.entries[_.entry_idx].values;
            if (_.val_idx < hv.items.items.len) {
                const s = hv.items.items[_.val_idx].asStr();
                _.val_idx += 1;
                return s;
            }
            _.entry_idx += 1;
            _.val_idx = 0;
        }
        return null;
    }
}

// ============================================================================
// Multi-Hop ForwardedList + X-Forwarded-* Fallback (from src/proxies/forwarded.rs)
// ============================================================================

/// Ordered chain of proxy hops parsed from either RFC 7239 `Forwarded` or legacy
/// `X-Forwarded-For` / `X-Forwarded-Host` / `X-Forwarded-Proto` headers.
pub struct ForwardedList {
    pub hops: std.ArrayList(Forwarded),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ForwardedList {
        return ForwardedList {
            hops: std.ArrayList(Forwarded).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.hops.items.len) {
            _.hops.items[i].deinit();
            i += 1;
        }
        _.hops.deinit(_.allocator);
    }

    pub fn push(*_, hop: Forwarded): !void {
        try _.hops.append(_.allocator, hop);
    }

    pub fn len(): usize {
        return _.hops.items.len;
    }

    /// Return the originating client address (first hop's `for`), if available.
    pub fn clientIp(): ([]const u8)? {
        if (_.hops.items.len == 0) return null;
        return _.hops.items[0].forwardedFor();
    }

    /// Return the originating protocol (first hop's `proto`), if available.
    pub fn clientProto(): ([]const u8)? {
        if (_.hops.items.len == 0) return null;
        return _.hops.items[0].proto();
    }

    /// Return the originating host (first hop's `host`), if available.
    pub fn clientHost(): ([]const u8)? {
        if (_.hops.items.len == 0) return null;
        return _.hops.items[0].host();
    }

    /// Parse a comma-separated RFC 7239 `Forwarded` chain.
    pub static fn parseForwarded(allocator: std.mem.Allocator, raw: []const u8): ForwardedList? {
        let list = ForwardedList.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            let in_quotes = false;
            while (end < raw.len) {
                if (raw[end] == '"') in_quotes = !in_quotes;
                if (raw[end] == ',' && !in_quotes) break;
                end += 1;
            }
            const seg = trimOws(raw[start..end]);
            if (seg.len > 0) {
                const hop = Forwarded.parse(allocator, seg) orelse {
                    list.deinit();
                    return null;
                };
                list.push(hop) catch {
                    let tmp = hop;
                    tmp.deinit();
                    list.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        if (list.hops.items.len == 0) {
            list.deinit();
            return null;
        }
        return list;
    }

    /// Extract proxy hops from `Headers`, preferring RFC 7239 `Forwarded` and
    /// falling back to `X-Forwarded-For` + `X-Forwarded-Host` + `X-Forwarded-Proto`.
    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ForwardedList? {
        const fwd_raw = headers.getStr(FORWARDED);
        if (fwd_raw != null) {
            return ForwardedList.parseForwarded(allocator, fwd_raw.?);
        }
        const xff = headers.getStr(X_FORWARDED_FOR);
        const xfh = headers.getStr(X_FORWARDED_HOST);
        const xfp = headers.getStr(X_FORWARDED_PROTO);
        if (xff == null && xfh == null && xfp == null) return null;

        let list = ForwardedList.init(allocator);
        if (xff != null) {
            const s = xff.?;
            let start: usize = 0;
            let first = true;
            while (start <= s.len) {
                let end = start;
                while (end < s.len && s[end] != ',') end += 1;
                const ip = trimOws(s[start..end]);
                if (ip.len > 0) {
                    let hop = Forwarded.init(allocator);
                    hop.setForwardedFor(ip) catch { hop.deinit(); list.deinit(); return null; };
                    if (first) {
                        if (xfh != null) hop.setHost(trimOws(xfh.?)) catch { hop.deinit(); list.deinit(); return null; };
                        if (xfp != null) hop.setProto(trimOws(xfp.?)) catch { hop.deinit(); list.deinit(); return null; };
                        first = false;
                    }
                    list.push(hop) catch { hop.deinit(); list.deinit(); return null; };
                }
                if (end >= s.len) break;
                start = end + 1;
            }
        } else {
            let hop = Forwarded.init(allocator);
            if (xfh != null) hop.setHost(trimOws(xfh.?)) catch { hop.deinit(); list.deinit(); return null; };
            if (xfp != null) hop.setProto(trimOws(xfp.?)) catch { hop.deinit(); list.deinit(); return null; };
            list.push(hop) catch { hop.deinit(); list.deinit(); return null; };
        }
        return list;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.hops.items.len) {
            if (i > 0) try out.appendSlice(", ");
            const s = try _.hops.items[i].toHeaderValue(allocator);
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(s);
            i += 1;
        }
        return out.toOwnedSlice();
    }
}

// ============================================================================
// Accept-Language & Accept-Charset Negotiation
// ============================================================================

/// A weighted language or charset tag entry (e.g. `en-US;q=0.9`).
pub struct WeightedTag {
    pub tag: []u8,
    pub quality: f32?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, tag_in: []const u8, q: f32?): !WeightedTag {
        const dup = try unsafe { allocator.dupe(u8, tag_in) };
        return WeightedTag { tag: dup, quality: q, allocator: allocator };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.tag); }
    }

    pub fn weight(): f32 {
        return _.quality ?? 1.0;
    }
}

/// The `Accept-Language` HTTP request header with BCP 47 prefix negotiation.
pub struct AcceptLanguage {
    pub entries: std.ArrayList(WeightedTag),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): AcceptLanguage {
        return AcceptLanguage {
            entries: std.ArrayList(WeightedTag).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit();
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): AcceptLanguage? {
        let al = AcceptLanguage.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const wi = parseWeightedItem(part) orelse {
                    al.deinit();
                    return null;
                };
                const wt = WeightedTag.init(allocator, wi.item, wi.quality) catch {
                    al.deinit();
                    return null;
                };
                al.entries.append(allocator, wt) catch {
                    let tmp = wt;
                    tmp.deinit();
                    al.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return al;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): AcceptLanguage? {
        const val = headers.getStr(ACCEPT_LANGUAGE) orelse return null;
        return AcceptLanguage.parse(allocator, val);
    }

    /// Negotiate the best matching language tag from `available` (supporting exact match,
    /// primary subtag prefix match like `en` <-> `en-US`, and `*` wildcard).
    pub fn negotiate(available: []const []const u8): ([]const u8)? {
        let best: ([]const u8)? = null;
        let best_q: f32 = 0.0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const entry = _.entries.items[i];
            const q = entry.weight();
            if (q > best_q) {
                let j: usize = 0;
                while (j < available.len) {
                    if (langMatches(entry.tag, available[j])) {
                        best = available[j];
                        best_q = q;
                        break;
                    }
                    j += 1;
                }
            }
            i += 1;
        }
        return best;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, _.entries.items[i].tag);
            try appendQualityParam(allocator, &out, _.entries.items[i].quality);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ACCEPT_LANGUAGE, val);
    }
}

fn langMatches(range: []const u8, candidate: []const u8): bool {
    if (std.mem.eql(u8, range, "*")) return true;
    if (eqIgnoreCase(range, candidate)) return true;
    // Primary subtag match: e.g. range "en-US" matches candidate "en" or range "en" matches "en-US"
    if (candidate.len > range.len && candidate[range.len] == '-' && eqIgnoreCase(candidate[0..range.len], range)) {
        return true;
    }
    if (range.len > candidate.len && range[candidate.len] == '-' && eqIgnoreCase(range[0..candidate.len], candidate)) {
        return true;
    }
    return false;
}

/// The `Accept-Charset` HTTP request header.
pub struct AcceptCharset {
    pub entries: std.ArrayList(WeightedTag),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): AcceptCharset {
        return AcceptCharset {
            entries: std.ArrayList(WeightedTag).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit();
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): AcceptCharset? {
        let ac = AcceptCharset.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const wi = parseWeightedItem(part) orelse {
                    ac.deinit();
                    return null;
                };
                const wt = WeightedTag.init(allocator, wi.item, wi.quality) catch {
                    ac.deinit();
                    return null;
                };
                ac.entries.append(allocator, wt) catch {
                    let tmp = wt;
                    tmp.deinit();
                    ac.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return ac;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): AcceptCharset? {
        const val = headers.getStr(ACCEPT_CHARSET) orelse return null;
        return AcceptCharset.parse(allocator, val);
    }

    pub fn apply(headers: *Headers): !void {
        let out = std.ArrayList(u8).empty;
        defer out.deinit(headers.allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(headers.allocator, ", ");
            try out.appendSlice(headers.allocator, _.entries.items[i].tag);
            try appendQualityParam(headers.allocator, &out, _.entries.items[i].quality);
            i += 1;
        }
        * = try headers.insert(ACCEPT_CHARSET, out.items);
    }
}

// ============================================================================
// Upgrade Channel (Sender & Receiver from src/upgrade/{sender,receiver}.rs)
// ============================================================================

/// Shared slot for transferring an upgraded `UpgradeConnection` from server to handler.
pub struct UpgradeChannel {
    pub conn: UpgradeConnection?,
    pub closed: bool,

    pub static fn init(): UpgradeChannel {
        return UpgradeChannel { conn: null, closed: false };
    }

    pub fn send(*_, c: UpgradeConnection): bool {
        if (_.closed || _.conn != null) return false;
        _.conn = c;
        return true;
    }

    pub fn recv(*_): UpgradeConnection? {
        const c = _.conn;
        _.conn = null;
        return c;
    }

    pub fn close(*_) {
        _.closed = true;
        if (_.conn != null) {
            _.conn.?.deinit();
            _.conn = null;
        }
    }
}
