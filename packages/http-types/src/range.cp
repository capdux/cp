// RFC 7233 HTTP Range Requests: Accept-Ranges, Range, ByteRangeSpec, Content-Range, If-Range.
// Provides full parsing, resolution against total entity length, and header serialization.

import { eqIgnoreCase } from "cap:ascii";
import { Headers, ACCEPT_RANGES, RANGE, CONTENT_RANGE, IF_RANGE } from "./headers.cp";
import { ETag } from "./conditional.cp";
import { HttpDateTime, trimOws, parseU64, appendU64 } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Accept-Ranges (RFC 7233 Section 2.3)
// ============================================================================

/// The `Accept-Ranges` HTTP response header (`bytes` or `none`).
pub enum AcceptRanges {
    Bytes,
    None,

    pub fn asStr(): []const u8 {
        switch (_) {
            AcceptRanges.Bytes => return "bytes",
            AcceptRanges.None => return "none",
        }
    }

    pub static fn parse(raw: []const u8): AcceptRanges? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "bytes")) return AcceptRanges.Bytes;
        if (eqIgnoreCase(s, "none")) return AcceptRanges.None;
        return null;
    }

    pub static fn fromHeaders(headers: *const Headers): AcceptRanges? {
        const val = headers.getStr(ACCEPT_RANGES) orelse return null;
        return AcceptRanges.parse(val);
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(ACCEPT_RANGES, _.asStr());
    }
}

// ============================================================================
// ByteRangeSpec & ResolvedByteRange (RFC 7233 Section 2.1)
// ============================================================================

/// Kind of byte range specifier in a `Range: bytes=...` header.
pub enum ByteRangeKind {
    /// Inclusive start and inclusive end: `start-end`
    FromTo,
    /// Inclusive start through end of entity: `start-`
    From,
    /// Last `suffix` bytes of the entity: `-suffix`
    Suffix,
}

/// A resolved inclusive `[start, end]` byte range valid for a known entity size.
pub struct ResolvedByteRange {
    pub start: u64,
    pub end: u64,

    /// Number of bytes in this inclusive range (`end - start + 1`).
    pub fn length(): u64 {
        return _.end - _.start + 1;
    }
}

/// A single RFC 7233 byte-range specifier (`0-499`, `500-`, or `-500`).
pub struct ByteRangeSpec {
    pub kind: ByteRangeKind,
    pub start: u64,
    pub end: u64,

    pub static fn fromTo(start: u64, end: u64): ByteRangeSpec? {
        if (start > end) return null;
        return ByteRangeSpec { kind: ByteRangeKind.FromTo, start: start, end: end };
    }

    pub static fn fromOffset(start: u64): ByteRangeSpec {
        return ByteRangeSpec { kind: ByteRangeKind.From, start: start, end: 0 };
    }

    pub static fn suffix(count: u64): ByteRangeSpec {
        return ByteRangeSpec { kind: ByteRangeKind.Suffix, start: 0, end: count };
    }

    /// Parse a single range specifier (`"0-499"`, `"500-"`, `"-200"`).
    pub static fn parse(raw: []const u8): ByteRangeSpec? {
        const s = trimOws(raw);
        let dash: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '-') {
                dash = i;
                break;
            }
            i += 1;
        }
        if (dash == null) return null;
        const left = trimOws(s[0..dash.?]);
        const right = trimOws(s[dash.? + 1 .. s.len]);
        if (left.len == 0 && right.len == 0) return null;
        if (left.len == 0) {
            const count = parseU64(right) orelse return null;
            return ByteRangeSpec.suffix(count);
        }
        const st = parseU64(left) orelse return null;
        if (right.len == 0) {
            return ByteRangeSpec.fromOffset(st);
        }
        const en = parseU64(right) orelse return null;
        return ByteRangeSpec.fromTo(st, en);
    }

    /// Resolve this range specifier against a concrete `total_len` entity size.
    /// Returns `null` if the range is unsatisfiable (416 Range Not Satisfiable).
    pub fn resolve(total_len: u64): ResolvedByteRange? {
        if (total_len == 0) return null;
        switch (_.kind) {
            ByteRangeKind.FromTo => {
                if (_.start >= total_len) return null;
                const clamped_end = if (_.end >= total_len) total_len - 1 else _.end;
                if (_.start > clamped_end) return null;
                return ResolvedByteRange { start: _.start, end: clamped_end };
            },
            ByteRangeKind.From => {
                if (_.start >= total_len) return null;
                return ResolvedByteRange { start: _.start, end: total_len - 1 };
            },
            ByteRangeKind.Suffix => {
                if (_.end == 0) return null;
                const actual_start = if (_.end >= total_len) 0 else total_len - _.end;
                return ResolvedByteRange { start: actual_start, end: total_len - 1 };
            },
        }
    }

    /// Append this range specifier to `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            ByteRangeKind.FromTo => {
                try appendU64(allocator, out, _.start);
                try out.append(allocator, '-');
                try appendU64(allocator, out, _.end);
            },
            ByteRangeKind.From => {
                try appendU64(allocator, out, _.start);
                try out.append(allocator, '-');
            },
            ByteRangeKind.Suffix => {
                try out.append(allocator, '-');
                try appendU64(allocator, out, _.end);
            },
        }
    }
}

// ============================================================================
// Range Request Header (RFC 7233 Section 3.1)
// ============================================================================

/// The `Range` HTTP request header (e.g. `Range: bytes=0-499, 1000-1499`).
pub struct RangeHeader {
    pub specs: std.ArrayList(ByteRangeSpec),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): RangeHeader {
        return RangeHeader {
            specs: std.ArrayList(ByteRangeSpec).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.specs.deinit(_.allocator);
    }

    pub fn push(*_, spec: ByteRangeSpec): !void {
        try _.specs.append(_.allocator, spec);
    }

    pub fn len(): usize {
        return _.specs.items.len;
    }

    pub fn isEmpty(): bool {
        return _.specs.items.len == 0;
    }

    /// Parse a `Range: bytes=...` header value.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): RangeHeader? {
        const s = trimOws(raw);
        if (s.len < 7) return null;
        if (!eqIgnoreCase(s[0..6], "bytes=")) return null;
        const body = s[6..s.len];
        let rh = RangeHeader.init(allocator);
        let start: usize = 0;
        while (start <= body.len) {
            let end = start;
            while (end < body.len && body[end] != ',') end += 1;
            const part = trimOws(body[start..end]);
            if (part.len > 0) {
                const spec = ByteRangeSpec.parse(part) orelse {
                    rh.deinit();
                    return null;
                };
                rh.push(spec) catch {
                    rh.deinit();
                    return null;
                };
            }
            if (end >= body.len) break;
            start = end + 1;
        }
        if (rh.specs.items.len == 0) {
            rh.deinit();
            return null;
        }
        return rh;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): RangeHeader? {
        const val = headers.getStr(RANGE) orelse return null;
        return RangeHeader.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "bytes=");
        let i: usize = 0;
        while (i < _.specs.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.specs.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(RANGE, val);
    }
}

// ============================================================================
// Content-Range Response Header (RFC 7233 Section 4.2)
// ============================================================================

/// The `Content-Range` HTTP response header:
/// - `bytes 0-499/1234` (partial content with known complete length)
/// - `bytes 0-499/*` (partial content with unknown complete length)
/// - `bytes */1234` (416 Range Not Satisfiable with complete length)
pub struct ContentRange {
    pub range: ResolvedByteRange?,
    pub complete_length: u64?,

    /// Construct a `bytes <start>-<end>/<total>` or `bytes <start>-<end>/*` header.
    pub static fn bytes(start: u64, end: u64, complete_len: u64?): ContentRange? {
        if (start > end) return null;
        if (complete_len != null && end >= complete_len.?) return null;
        return ContentRange {
            range: ResolvedByteRange { start: start, end: end },
            complete_length: complete_len,
        };
    }

    /// Construct an unsatisfiable `bytes */<total>` header (for HTTP 416).
    pub static fn unsatisfied(complete_len: u64): ContentRange {
        return ContentRange {
            range: null,
            complete_length: complete_len,
        };
    }

    /// Parse a `Content-Range` header value.
    pub static fn parse(raw: []const u8): ContentRange? {
        const s = trimOws(raw);
        if (s.len < 7 || !eqIgnoreCase(s[0..6], "bytes ")) return null;
        const rest = trimOws(s[6..s.len]);
        let slash: usize? = null;
        let i: usize = 0;
        while (i < rest.len) {
            if (rest[i] == '/') {
                slash = i;
                break;
            }
            i += 1;
        }
        if (slash == null) return null;
        const range_part = trimOws(rest[0..slash.?]);
        const len_part = trimOws(rest[slash.? + 1 .. rest.len]);

        let total: u64? = null;
        if (!std.mem.eql(u8, len_part, "*")) {
            total = parseU64(len_part) orelse return null;
        }

        if (std.mem.eql(u8, range_part, "*")) {
            if (total == null) return null;
            return ContentRange.unsatisfied(total.?);
        }

        let dash: usize? = null;
        let j: usize = 0;
        while (j < range_part.len) {
            if (range_part[j] == '-') {
                dash = j;
                break;
            }
            j += 1;
        }
        if (dash == null) return null;
        const st = parseU64(range_part[0..dash.?]) orelse return null;
        const en = parseU64(range_part[dash.? + 1 .. range_part.len]) orelse return null;
        return ContentRange.bytes(st, en, total);
    }

    pub static fn fromHeaders(headers: *const Headers): ContentRange? {
        const val = headers.getStr(CONTENT_RANGE) orelse return null;
        return ContentRange.parse(val);
    }

    pub fn isUnsatisfied(): bool {
        return _.range == null;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "bytes ");
        if (_.range != null) {
            try appendU64(allocator, &out, _.range.?.start);
            try out.append(allocator, '-');
            try appendU64(allocator, &out, _.range.?.end);
        } else {
            try out.append(allocator, '*');
        }
        try out.append(allocator, '/');
        if (_.complete_length != null) {
            try appendU64(allocator, &out, _.complete_length.?);
        } else {
            try out.append(allocator, '*');
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(CONTENT_RANGE, val);
    }
}

// ============================================================================
// If-Range Request Header (RFC 7233 Section 3.2)
// ============================================================================

/// The `If-Range` conditional range header (either an `ETag` or an `HttpDateTime`).
pub struct IfRange {
    pub etag_val: ETag?,
    pub date_val: HttpDateTime?,

    pub static fn fromETag(et: ETag): IfRange {
        return IfRange { etag_val: et, date_val: null };
    }

    pub static fn fromDate(dt: HttpDateTime): IfRange {
        return IfRange { etag_val: null, date_val: dt };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): IfRange? {
        const s = trimOws(raw);
        if (s.len == 0) return null;
        if (s[0] == '"' || (s.len >= 2 && s[0] == 'W' && s[1] == '/')) {
            const et = ETag.parse(allocator, s) orelse return null;
            return IfRange.fromETag(et);
        }
        const dt = HttpDateTime.parse(s) orelse return null;
        return IfRange.fromDate(dt);
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): IfRange? {
        const val = headers.getStr(IF_RANGE) orelse return null;
        return IfRange.parse(allocator, val);
    }

    pub fn deinit(*_) {
        if (_.etag_val != null) {
            _.etag_val.?.deinit();
            _.etag_val = null;
        }
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.etag_val != null) {
            return _.etag_val.?.toHeaderValue(allocator);
        }
        let buf: [32]u8 = undefined;
        return unsafe { allocator.dupe(u8, _.date_val.?.formatImf(&buf)) };
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(IF_RANGE, val);
    }
}
