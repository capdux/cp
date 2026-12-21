// Source: RFC 9110 §14 / RFC 9111 §4.3 Range request parsing & 206 Partial Content synthesis
// packages/http-cache/src/range.cp — Byte-range parser, satisfiability check, 206/416 synthesis, and partial-range merging.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    CacheError,
    HeaderPair,
    eqIgnoreAsciiCase,
    startsWith,
    trimAscii,
    parseU64Strict,
    dupeStr,
} from "./types.cp";

/// A single parsed byte-range specifier from a `Range: bytes=...` header.
/// Supports:
///   - `start-end` (inclusive both ends): `has_start=true, has_end=true`
///   - `start-` (to EOF): `has_start=true, has_end=false`
///   - `-suffix` (last N bytes): `has_start=false, has_end=true` (`end` holds suffix length)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteRangeSpec {
    pub has_start: bool,
    pub start: u64,
    pub has_end: bool,
    pub end: u64,
}

/// Resolved concrete inclusive byte range `[first, last]` within a body of `total_len` bytes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResolvedByteRange {
    pub first: u64,
    pub last: u64,
    pub total_len: u64,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RangeSynthesisStatus {
    Partial206,
    NotSatisfiable416,
    Full200,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RangeResponse {
    pub status: u16,
    pub kind: RangeSynthesisStatus,
    pub content_range: string?,
    pub headers: []const HeaderPair,
    pub body: []const u8,
}

/// Parses an RFC 9110 §14.1.2 `Range` header value (`bytes=0-499, 500-999`, `bytes=100-`, `bytes=-500`).
/// Returns `null` if the unit is not `bytes` or syntax is malformed.
pub fn parseByteRangeHeader(
    alloc: std.mem.Allocator,
    raw_header: string,
): ([]ByteRangeSpec)? ! CacheError {
    const s = trimAscii(raw_header);
    if (s.len < 7) return null;
    if (!eqIgnoreAsciiCase(s[0..6], "bytes=")) return null;

    const rest = trimAscii(s[6..s.len]);
    if (rest.len == 0) return null;

    let specs = ManagedVec<ByteRangeSpec>.init(alloc);

    let start: usize = 0;
    let pos: usize = 0;
    while (pos <= rest.len) {
        if (pos == rest.len || rest[pos] == ',') {
            const item = trimAscii(rest[start..pos]);
            if (item.len == 0) {
                return null;
            }
            let dash_idx: usize? = null;
            let k: usize = 0;
            while (k < item.len) {
                if (item[k] == '-') {
                    dash_idx = k;
                    break;
                }
                k += 1;
            }
            if (dash_idx == null) {
                return null;
            }
            const lhs = trimAscii(item[0..dash_idx.?]);
            const rhs = trimAscii(item[dash_idx.? + 1 .. item.len]);
            if (lhs.len == 0 && rhs.len == 0) {
                return null;
            }

            if (lhs.len == 0) {
                // Suffix range: -N
                const suffix_opt = parseU64Strict(rhs);
                if (suffix_opt == null) {
                    return null;
                }
                specs.push(ByteRangeSpec{
                    has_start: false,
                    start: 0,
                    has_end: true,
                    end: suffix_opt.?,
                }) catch return CacheError.OutOfMemory;
            } else if (rhs.len == 0) {
                // Open-ended range: start-
                const first_opt = parseU64Strict(lhs);
                if (first_opt == null) {
                    return null;
                }
                specs.push(ByteRangeSpec{
                    has_start: true,
                    start: first_opt.?,
                    has_end: false,
                    end: 0,
                }) catch return CacheError.OutOfMemory;
            } else {
                // Bounded range: start-end
                const first_opt = parseU64Strict(lhs);
                const last_opt = parseU64Strict(rhs);
                if (first_opt == null || last_opt == null) {
                    return null;
                }
                const first = first_opt.?;
                const last = last_opt.?;
                if (first > last) {
                    return null;
                }
                specs.push(ByteRangeSpec{
                    has_start: true,
                    start: first,
                    has_end: true,
                    end: last,
                }) catch return CacheError.OutOfMemory;
            }

            start = pos + 1;
        }
        pos += 1;
    }

    if (specs.items.len == 0) {
        return null;
    }
    const owned = unsafe { alloc.dupe(ByteRangeSpec, specs.asSlice()) } catch return CacheError.OutOfMemory;
    return owned;
}

/// Resolves a `ByteRangeSpec` against a complete representation of `total_len` bytes.
/// Returns `null` if the range is unsatisfiable (e.g., `start >= total_len` or `total_len == 0`).
pub fn resolveByteRange(spec: ByteRangeSpec, total_len: u64): ResolvedByteRange? {
    if (total_len == 0) return null;
    if (!spec.has_start && spec.has_end) {
        // Suffix range: last `spec.end` bytes
        if (spec.end == 0) return null;
        const first: u64 = if (spec.end >= total_len) 0 else (total_len - spec.end);
        return ResolvedByteRange{
            first: first,
            last: total_len - 1,
            total_len: total_len,
        };
    }
    if (spec.start >= total_len) return null;
    let last: u64 = if (spec.has_end) spec.end else (total_len - 1);
    if (last >= total_len) last = total_len - 1;
    if (spec.start > last) return null;
    return ResolvedByteRange{
        first: spec.start,
        last: last,
        total_len: total_len,
    };
}

/// Formats `Content-Range: bytes <first>-<last>/<total>` or `bytes */<total>`.
pub fn formatContentRange(
    alloc: std.mem.Allocator,
    resolved: ResolvedByteRange?,
    total_len: u64,
): ([]u8) ! CacheError {
    if (resolved == null) {
        return std.fmt.allocPrint(alloc, "bytes */{d}", .{total_len}) catch return CacheError.OutOfMemory;
    }
    const r = resolved.?;
    return std.fmt.allocPrint(alloc, "bytes {d}-{d}/{d}", .{ r.first, r.last, r.total_len }) catch return CacheError.OutOfMemory;
}

/// Parses a `Content-Range: bytes <first>-<last>/<total>` header from a 206 Partial Content response.
pub fn parseContentRange(raw: string): ResolvedByteRange? {
    const s = trimAscii(raw);
    if (s.len < 8 || !eqIgnoreAsciiCase(s[0..6], "bytes ")) return null;
    const rest = trimAscii(s[6..s.len]);
    let slash_idx: usize? = null;
    let dash_idx: usize? = null;
    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '-' && dash_idx == null) dash_idx = i;
        if (rest[i] == '/' && slash_idx == null) slash_idx = i;
        i += 1;
    }
    if (dash_idx == null || slash_idx == null || dash_idx.? >= slash_idx.?) return null;
    const first = parseU64Strict(rest[0..dash_idx.?]) ?? return null;
    const last = parseU64Strict(rest[dash_idx.? + 1 .. slash_idx.?]) ?? return null;
    const total = parseU64Strict(rest[slash_idx.? + 1 .. rest.len]) ?? return null;
    if (first > last || last >= total) return null;
    return ResolvedByteRange{
        first: first,
        last: last,
        total_len: total,
    };
}

/// Synthesizes a 206 Partial Content (or 416 Range Not Satisfiable, or 200 Full if Range is invalid)
/// response directly from a cached full representation.
/// Supports single-range and multi-range (`multipart/byteranges`) synthesis.
pub fn synthesizeRangeResponse(
    alloc: std.mem.Allocator,
    cached_headers: []const HeaderPair,
    cached_body: []const u8,
    range_header: string,
): RangeResponse ! CacheError {
    const specs_opt = parseByteRangeHeader(alloc, range_header) catch |e| return e;
    if (specs_opt == null) {
        // Malformed Range header: per RFC 9110 §14.2, ignore Range and return full 200.
        let hdrs = try cloneHeadersReplacing(alloc, cached_headers, null, cached_body.len, null);
        const body_copy = unsafe { alloc.dupe(u8, cached_body) } catch {
            freeRangeHeaders(alloc, hdrs);
            unsafe { alloc.free(hdrs); }
            return CacheError.OutOfMemory;
        };
        return RangeResponse{
            status: 200,
            kind: RangeSynthesisStatus.Full200,
            content_range: null,
            headers: hdrs,
            body: body_copy,
        };
    }
    const specs = specs_opt.?;
    defer unsafe { alloc.free(specs); }

    const total_len: u64 = @intCast(cached_body.len);

    // Resolve all satisfiable ranges
    let resolved = ManagedVec<ResolvedByteRange>.init(alloc);

    let i: usize = 0;
    while (i < specs.len) {
        const r_opt = resolveByteRange(specs[i], total_len);
        if (r_opt != null) {
            resolved.push(r_opt.?) catch return CacheError.OutOfMemory;
        }
        i += 1;
    }

    if (resolved.items.len == 0) {
        // 416 Range Not Satisfiable
        const cr = try formatContentRange(alloc, null, total_len);
        errdefer unsafe { alloc.free(cr); }
        const hdrs = try cloneHeadersReplacing(alloc, cached_headers, cr, 0, null);
        const empty_body = unsafe { alloc.alloc(u8, 0) } catch {
            freeRangeHeaders(alloc, hdrs);
            unsafe { alloc.free(hdrs); }
            return CacheError.OutOfMemory;
        };
        return RangeResponse{
            status: 416,
            kind: RangeSynthesisStatus.NotSatisfiable416,
            content_range: cr,
            headers: hdrs,
            body: empty_body,
        };
    }

    if (resolved.items.len == 1) {
        // Single-range 206 Partial Content
        const r = resolved.items[0];
        const first_usize: usize = @intCast(r.first);
        const last_usize: usize = @intCast(r.last);
        const slice = cached_body[first_usize .. last_usize + 1];
        const cr = try formatContentRange(alloc, r, total_len);
        errdefer unsafe { alloc.free(cr); }
        const hdrs = try cloneHeadersReplacing(alloc, cached_headers, cr, slice.len, null);
        const body_copy = unsafe { alloc.dupe(u8, slice) } catch {
            freeRangeHeaders(alloc, hdrs);
            unsafe { alloc.free(hdrs); }
            return CacheError.OutOfMemory;
        };
        return RangeResponse{
            status: 206,
            kind: RangeSynthesisStatus.Partial206,
            content_range: cr,
            headers: hdrs,
            body: body_copy,
        };
    }

    // Multi-range 206 Partial Content with multipart/byteranges
    const boundary = "CP_HTTP_CACHE_BOUNDARY";
    let orig_ct: string = "application/octet-stream";
    let h_idx: usize = 0;
    while (h_idx < cached_headers.len) {
        if (eqIgnoreAsciiCase(cached_headers[h_idx].name, "content-type")) {
            orig_ct = cached_headers[h_idx].value;
            break;
        }
        h_idx += 1;
    }

    let body_buf = OwnedBytes.init(alloc);

    let r_idx: usize = 0;
    while (r_idx < resolved.items.len) {
        const r = resolved.items[r_idx];
        const cr_line = try formatContentRange(alloc, r, total_len);
        defer unsafe { alloc.free(cr_line); }
        const part_hdr = std.fmt.allocPrint(
            alloc,
            "--{s}\r\nContent-Type: {s}\r\nContent-Range: {s}\r\n\r\n",
            .{ boundary, orig_ct, cr_line },
        ) catch return CacheError.OutOfMemory;
        defer unsafe { alloc.free(part_hdr); }
        body_buf.appendSlice(part_hdr) catch return CacheError.OutOfMemory;
        const first_usize: usize = @intCast(r.first);
        const last_usize: usize = @intCast(r.last);
        body_buf.appendSlice(cached_body[first_usize .. last_usize + 1]) catch return CacheError.OutOfMemory;
        body_buf.appendSlice("\r\n") catch return CacheError.OutOfMemory;
        r_idx += 1;
    }
    const closing = std.fmt.allocPrint(alloc, "--{s}--\r\n", .{boundary}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(closing); }
    body_buf.appendSlice(closing) catch return CacheError.OutOfMemory;

    const multipart_ct = std.fmt.allocPrint(alloc, "multipart/byteranges; boundary={s}", .{boundary}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(multipart_ct); }

    const body_owned = body_buf.toOwnedSlice() catch return CacheError.OutOfMemory;
    errdefer unsafe { alloc.free(body_owned); }

    const hdrs = try cloneHeadersReplacing(alloc, cached_headers, null, body_owned.len, multipart_ct);
    return RangeResponse{
        status: 206,
        kind: RangeSynthesisStatus.Partial206,
        content_range: null,
        headers: hdrs,
        body: body_owned,
    };
}

fn cloneHeadersReplacing(
    alloc: std.mem.Allocator,
    src: []const HeaderPair,
    content_range: string?,
    content_length: usize,
    override_content_type: string?,
): ([]HeaderPair) ! CacheError {
    let out = ManagedVec<HeaderPair>.init(alloc);
    errdefer freeRangeHeaders(alloc, out.items);

    let i: usize = 0;
    while (i < src.len) {
        if (eqIgnoreAsciiCase(src[i].name, "content-length") ||
            eqIgnoreAsciiCase(src[i].name, "content-range"))
        {
            i += 1;
            continue;
        }
        if (override_content_type != null && eqIgnoreAsciiCase(src[i].name, "content-type")) {
            i += 1;
            continue;
        }
        const n = try dupeStr(alloc, src[i].name);
        const v = dupeStr(alloc, src[i].value) catch |e| {
            unsafe { alloc.free(n); }
            return e;
        };
        out.push(HeaderPair{ name: n, value: v }) catch {
            unsafe {
                alloc.free(n);
                alloc.free(v);
            }
            return CacheError.OutOfMemory;
        };
        i += 1;
    }

    if (override_content_type != null) {
        const n = try dupeStr(alloc, "Content-Type");
        const v = dupeStr(alloc, override_content_type.?) catch |e| {
            unsafe { alloc.free(n); }
            return e;
        };
        out.push(HeaderPair{ name: n, value: v }) catch {
            unsafe {
                alloc.free(n);
                alloc.free(v);
            }
            return CacheError.OutOfMemory;
        };
    }

    if (content_range != null) {
        const n = try dupeStr(alloc, "Content-Range");
        const v = dupeStr(alloc, content_range.?) catch |e| {
            unsafe { alloc.free(n); }
            return e;
        };
        out.push(HeaderPair{ name: n, value: v }) catch {
            unsafe {
                alloc.free(n);
                alloc.free(v);
            }
            return CacheError.OutOfMemory;
        };
    }

    const cl_name = try dupeStr(alloc, "Content-Length");
    const cl_val = std.fmt.allocPrint(alloc, "{d}", .{content_length}) catch {
        unsafe { alloc.free(cl_name); }
        return CacheError.OutOfMemory;
    };
    out.push(HeaderPair{ name: cl_name, value: cl_val }) catch {
        unsafe {
            alloc.free(cl_name);
            alloc.free(cl_val);
        }
        return CacheError.OutOfMemory;
    };

    return unsafe { alloc.dupe(HeaderPair, out.asSlice()) } catch return CacheError.OutOfMemory;
}

fn freeRangeHeaders(alloc: std.mem.Allocator, hdrs: []const HeaderPair) {
    unsafe {
        let i: usize = 0;
        while (i < hdrs.len) {
            alloc.free(hdrs[i].name);
            alloc.free(hdrs[i].value);
            i += 1;
        }
    }
}

pub fn freeRangeResponse(alloc: std.mem.Allocator, resp: RangeResponse) {
    unsafe {
        if (resp.content_range != null) alloc.free(resp.content_range.?);
        freeRangeHeaders(alloc, resp.headers);
        alloc.free(resp.headers);
        alloc.free(resp.body);
    }
}
