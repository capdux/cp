// HTTP Conditional Request & Validator headers: ETag, IfMatch, IfNoneMatch,
// IfModifiedSince, IfUnmodifiedSince, LastModified, Vary.
// Ported 1:1 from crates.io/http-types@2.12.0 src/conditional/*.rs.

import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    HeaderName,
    ETAG,
    IF_MATCH,
    IF_NONE_MATCH,
    IF_MODIFIED_SINCE,
    IF_UNMODIFIED_SINCE,
    LAST_MODIFIED,
    VARY,
} from "./headers.cp";
import { HttpDateTime, trimOws } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// ETag (from src/conditional/etag.rs)
// ============================================================================

/// HTTP `ETag` entity tag validator per RFC 7232 Section 2.3 (`http_types::conditional::ETag`).
pub struct ETag {
    pub tag_str: []u8,
    pub weak: bool,
    pub allocator: std.mem.Allocator,

    /// Construct a strong `ETag` (e.g. `"xyzzy"`).
    pub static fn strong(allocator: std.mem.Allocator, tag_in: []const u8): !ETag {
        const dup = try unsafe { allocator.dupe(u8, tag_in) };
        return ETag { tag_str: dup, weak: false, allocator: allocator };
    }

    /// Construct a weak `ETag` (e.g. `W/"xyzzy"`).
    pub static fn weakTag(allocator: std.mem.Allocator, tag_in: []const u8): !ETag {
        const dup = try unsafe { allocator.dupe(u8, tag_in) };
        return ETag { tag_str: dup, weak: true, allocator: allocator };
    }

    /// Parse an `ETag` header value (`"tag"` or `W/"tag"`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): ETag? {
        let s = trimOws(raw);
        let is_weak = false;
        if (s.len >= 2 && s[0] == 'W' && s[1] == '/') {
            is_weak = true;
            s = s[2..s.len];
        }
        if (s.len < 2 || s[0] != '"' || s[s.len - 1] != '"') return null;
        const inner = s[1 .. s.len - 1];
        // Validate etagc bytes (0x21, 0x23..=0x7E, 0x80..=0xFF)
        let i: usize = 0;
        while (i < inner.len) {
            const b = inner[i];
            if (!(b == 0x21 || (b >= 0x23 && b <= 0x7E) || b >= 0x80)) return null;
            i += 1;
        }
        const dup = unsafe { allocator.dupe(u8, inner) } catch return null;
        return ETag { tag_str: dup, weak: is_weak, allocator: allocator };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ETag? {
        const val = headers.getStr(ETAG) orelse return null;
        return ETag.parse(allocator, val);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.tag_str); }
    }

    pub fn clone(allocator: std.mem.Allocator): !ETag {
        const dup = try unsafe { allocator.dupe(u8, _.tag_str) };
        return ETag { tag_str: dup, weak: _.weak, allocator: allocator };
    }

    pub fn tag(): []const u8 {
        return _.tag_str;
    }

    pub fn isWeak(): bool {
        return _.weak;
    }

    pub fn isStrong(): bool {
        return !_.weak;
    }

    /// RFC 7232 Section 2.3.2 strong comparison: both must be strong and byte-identical.
    pub fn strongEq(other: ETag): bool {
        return !_.weak && !other.weak && std.mem.eql(u8, _.tag_str, other.tag_str);
    }

    /// RFC 7232 Section 2.3.2 weak comparison: opaque tags must be byte-identical regardless of weakness.
    pub fn weakEq(other: ETag): bool {
        return std.mem.eql(u8, _.tag_str, other.tag_str);
    }

    /// Format as `"tag"` or `W/"tag"`.
    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        if (_.weak) try out.appendSlice("W/");
        try out.appendByte('"');
        try out.appendSlice(_.tag_str);
        try out.appendByte('"');
        return out.toOwnedSlice();
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ETAG, val);
    }
}

// ============================================================================
// IfMatch & IfNoneMatch (from src/conditional/if_match.rs & if_none_match.rs)
// ============================================================================

/// Shared entity-tag list backing `If-Match` and `If-None-Match`.
pub struct ETagList {
    pub is_any: bool,
    pub tags: std.ArrayList(ETag),
    pub allocator: std.mem.Allocator,

    pub static fn any(allocator: std.mem.Allocator): ETagList {
        return ETagList {
            is_any: true,
            tags: std.ArrayList(ETag).empty,
            allocator: allocator,
        };
    }

    pub static fn init(allocator: std.mem.Allocator): ETagList {
        return ETagList {
            is_any: false,
            tags: std.ArrayList(ETag).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.tags.items.len) {
            _.tags.items[i].deinit();
            i += 1;
        }
        _.tags.deinit(_.allocator);
    }

    pub fn push(*_, etag: ETag): !void {
        _.is_any = false;
        try _.tags.append(_.allocator, etag);
    }

    /// Parse `*` or a comma-separated list of `ETag`s.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): ETagList? {
        const trimmed = trimOws(raw);
        if (std.mem.eql(u8, trimmed, "*")) {
            return ETagList.any(allocator);
        }
        let list = ETagList.init(allocator);
        let start: usize = 0;
        while (start <= trimmed.len) {
            let end = start;
            let in_quotes = false;
            while (end < trimmed.len) {
                if (trimmed[end] == '"') in_quotes = !in_quotes;
                if (trimmed[end] == ',' && !in_quotes) break;
                end += 1;
            }
            const part = trimOws(trimmed[start..end]);
            if (part.len > 0) {
                const et = ETag.parse(allocator, part) orelse {
                    list.deinit();
                    return null;
                };
                list.push(et) catch {
                    let tmp = et;
                    tmp.deinit();
                    list.deinit();
                    return null;
                };
            }
            if (end >= trimmed.len) break;
            start = end + 1;
        }
        if (list.tags.items.len == 0) {
            list.deinit();
            return null;
        }
        return list;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.is_any) return unsafe { allocator.dupe(u8, "*") };
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.tags.items.len) {
            if (i > 0) try out.appendSlice(", ");
            const s = try _.tags.items[i].toHeaderValue(allocator);
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(s);
            i += 1;
        }
        return out.toOwnedSlice();
    }
}

/// The `If-Match` conditional request header (RFC 7232 Section 3.1).
pub struct IfMatch {
    pub list: ETagList,

    pub static fn any(allocator: std.mem.Allocator): IfMatch {
        return IfMatch { list: ETagList.any(allocator) };
    }

    pub static fn init(allocator: std.mem.Allocator): IfMatch {
        return IfMatch { list: ETagList.init(allocator) };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): IfMatch? {
        const l = ETagList.parse(allocator, raw) orelse return null;
        return IfMatch { list: l };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): IfMatch? {
        const val = headers.getStr(IF_MATCH) orelse return null;
        return IfMatch.parse(allocator, val);
    }

    pub fn deinit(*_) {
        _.list.deinit();
    }

    /// Evaluate `If-Match` against a representation `ETag` using strong comparison (RFC 7232).
    pub fn matches(etag: ETag): bool {
        if (_.list.is_any) return true;
        let i: usize = 0;
        while (i < _.list.tags.items.len) {
            if (_.list.tags.items[i].strongEq(etag)) return true;
            i += 1;
        }
        return false;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        return _.list.toHeaderValue(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(IF_MATCH, val);
    }
}

/// The `If-None-Match` conditional request header (RFC 7232 Section 3.2).
pub struct IfNoneMatch {
    pub list: ETagList,

    pub static fn any(allocator: std.mem.Allocator): IfNoneMatch {
        return IfNoneMatch { list: ETagList.any(allocator) };
    }

    pub static fn init(allocator: std.mem.Allocator): IfNoneMatch {
        return IfNoneMatch { list: ETagList.init(allocator) };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): IfNoneMatch? {
        const l = ETagList.parse(allocator, raw) orelse return null;
        return IfNoneMatch { list: l };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): IfNoneMatch? {
        const val = headers.getStr(IF_NONE_MATCH) orelse return null;
        return IfNoneMatch.parse(allocator, val);
    }

    pub fn deinit(*_) {
        _.list.deinit();
    }

    /// Evaluate `If-None-Match` against a representation `ETag` using weak comparison (RFC 7232).
    /// Returns `true` if the `ETag` matches (meaning the resource has NOT changed -> 304/412).
    pub fn matches(etag: ETag): bool {
        if (_.list.is_any) return true;
        let i: usize = 0;
        while (i < _.list.tags.items.len) {
            if (_.list.tags.items[i].weakEq(etag)) return true;
            i += 1;
        }
        return false;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        return _.list.toHeaderValue(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(IF_NONE_MATCH, val);
    }
}

// ============================================================================
// IfModifiedSince, IfUnmodifiedSince, LastModified
// ============================================================================

/// The `If-Modified-Since` conditional request header.
pub struct IfModifiedSince {
    pub date: HttpDateTime,

    pub static fn init(date: HttpDateTime): IfModifiedSince {
        return IfModifiedSince { date: date };
    }

    pub static fn parse(raw: []const u8): IfModifiedSince? {
        const dt = HttpDateTime.parse(raw) orelse return null;
        return IfModifiedSince { date: dt };
    }

    pub static fn fromHeaders(headers: *const Headers): IfModifiedSince? {
        const val = headers.getStr(IF_MODIFIED_SINCE) orelse return null;
        return IfModifiedSince.parse(val);
    }

    /// Returns `true` if `last_modified` is strictly newer than this header's timestamp.
    pub fn isModified(last_modified: HttpDateTime): bool {
        return last_modified.cmp(_.date) > 0;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let buf: [32]u8 = undefined;
        return unsafe { allocator.dupe(u8, _.date.formatImf(&buf)) };
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(IF_MODIFIED_SINCE, val);
    }
}

/// The `If-Unmodified-Since` conditional request header.
pub struct IfUnmodifiedSince {
    pub date: HttpDateTime,

    pub static fn init(date: HttpDateTime): IfUnmodifiedSince {
        return IfUnmodifiedSince { date: date };
    }

    pub static fn parse(raw: []const u8): IfUnmodifiedSince? {
        const dt = HttpDateTime.parse(raw) orelse return null;
        return IfUnmodifiedSince { date: dt };
    }

    pub static fn fromHeaders(headers: *const Headers): IfUnmodifiedSince? {
        const val = headers.getStr(IF_UNMODIFIED_SINCE) orelse return null;
        return IfUnmodifiedSince.parse(val);
    }

    /// Returns `true` if `last_modified` is less than or equal to this header's timestamp.
    pub fn isUnmodified(last_modified: HttpDateTime): bool {
        return last_modified.cmp(_.date) <= 0;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let buf: [32]u8 = undefined;
        return unsafe { allocator.dupe(u8, _.date.formatImf(&buf)) };
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(IF_UNMODIFIED_SINCE, val);
    }
}

/// The `Last-Modified` HTTP response header.
pub struct LastModified {
    pub date: HttpDateTime,

    pub static fn init(date: HttpDateTime): LastModified {
        return LastModified { date: date };
    }

    pub static fn parse(raw: []const u8): LastModified? {
        const dt = HttpDateTime.parse(raw) orelse return null;
        return LastModified { date: dt };
    }

    pub static fn fromHeaders(headers: *const Headers): LastModified? {
        const val = headers.getStr(LAST_MODIFIED) orelse return null;
        return LastModified.parse(val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let buf: [32]u8 = undefined;
        return unsafe { allocator.dupe(u8, _.date.formatImf(&buf)) };
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(LAST_MODIFIED, val);
    }
}

// ============================================================================
// Vary (from src/conditional/vary.rs)
// ============================================================================

/// The `Vary` HTTP response header (RFC 7231 Section 7.1.4).
pub struct Vary {
    pub is_any: bool,
    pub names: std.ArrayList(HeaderName),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Vary {
        return Vary {
            is_any: false,
            names: std.ArrayList(HeaderName).empty,
            allocator: allocator,
        };
    }

    pub static fn any(allocator: std.mem.Allocator): Vary {
        return Vary {
            is_any: true,
            names: std.ArrayList(HeaderName).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.names.items.len) {
            _.names.items[i].deinit();
            i += 1;
        }
        _.names.deinit(_.allocator);
    }

    pub fn push(*_, name: []const u8): !bool {
        if (std.mem.eql(u8, trimOws(name), "*")) {
            _.is_any = true;
            return true;
        }
        if (_.contains(name)) return true;
        const hn = HeaderName.fromStr(_.allocator, name) orelse return false;
        try _.names.append(_.allocator, hn);
        return true;
    }

    pub fn contains(name: []const u8): bool {
        if (_.is_any) return true;
        let i: usize = 0;
        while (i < _.names.items.len) {
            if (eqIgnoreCase(_.names.items[i].asStr(), name)) return true;
            i += 1;
        }
        return false;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Vary? {
        const trimmed = trimOws(raw);
        if (std.mem.eql(u8, trimmed, "*")) return Vary.any(allocator);
        let v = Vary.init(allocator);
        let start: usize = 0;
        while (start <= trimmed.len) {
            let end = start;
            while (end < trimmed.len && trimmed[end] != ',') end += 1;
            const part = trimOws(trimmed[start..end]);
            if (part.len > 0) {
                const ok = v.push(part) catch {
                    v.deinit();
                    return null;
                };
                if (!ok) {
                    v.deinit();
                    return null;
                }
            }
            if (end >= trimmed.len) break;
            start = end + 1;
        }
        return v;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Vary? {
        const val = headers.getStr(VARY) orelse return null;
        return Vary.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.is_any) return unsafe { allocator.dupe(u8, "*") };
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.names.items.len) {
            if (i > 0) try out.appendSlice(", ");
            try out.appendSlice(_.names.items[i].asStr());
            i += 1;
        }
        return out.toOwnedSlice();
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(VARY, val);
    }
}
