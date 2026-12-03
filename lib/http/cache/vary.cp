// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/vary.rs | Synced: 2026-12-03
// packages/http-cache/src/vary.cp — RFC 9111 §4.1 Vary header parsing, normalization, and variant matching.

const std = @import("std");
import {
    CacheError,
    HeaderPair,
    HttpCacheVaryHeader,
    eqIgnoreAsciiCase,
    strEq,
    trimAscii,
    isHttpWhitespace,
    allocLowerAscii,
    dupeStr,
} from "./types.cp";

/// Parses all `Vary` response header fields into deduplicated lowercase header names.
/// Returns `null` if any `Vary` header contains `*` (which RFC 9111 §4.1 says never matches).
pub fn responseVaryHeaderNames(
    alloc: std.mem.Allocator,
    headers: []const HeaderPair,
): ([]string)? ! CacheError {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            alloc.free(out.items[k]);
            k += 1;
        }
        out.deinit(alloc);
    }

    let i: usize = 0;
    while (i < headers.len) {
        if (eqIgnoreAsciiCase(headers[i].name, "vary")) {
            const val = headers[i].value;
            let start: usize = 0;
            let pos: usize = 0;
            while (pos <= val.len) {
                if (pos == val.len || val[pos] == ',') {
                    const raw_name = trimAscii(val[start..pos]);
                    if (raw_name.len > 0) {
                        if (strEq(raw_name, "*")) {
                            let k: usize = 0;
                            while (k < out.items.len) {
                                alloc.free(out.items[k]);
                                k += 1;
                            }
                            out.deinit(alloc);
                            return null;
                        }
                        const lower = try allocLowerAscii(alloc, raw_name);
                        let dup = false;
                        let j: usize = 0;
                        while (j < out.items.len) {
                            if (strEq(out.items[j], lower)) {
                                dup = true;
                                break;
                            }
                            j += 1;
                        }
                        if (dup) {
                            alloc.free(lower);
                        } else {
                            out.append(alloc, lower) catch {
                                alloc.free(lower);
                                return CacheError.OutOfMemory;
                            };
                        }
                    }
                    start = pos + 1;
                }
                pos += 1;
            }
        }
        i += 1;
    }

    const slice = out.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
    return slice;
}

/// Normalizes a header field value per RFC 9111 §4.1:
/// trims leading/trailing OWS and collapses internal runs of OWS (`' '` / `'\t'`) into a single space.
pub fn normalizeVaryFieldValue(alloc: std.mem.Allocator, raw: string): ([]u8) ! CacheError {
    const trimmed = trimAscii(raw);
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let in_ws = false;
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (isHttpWhitespace(c)) {
            if (!in_ws) {
                buf.append(alloc, ' ') catch return CacheError.OutOfMemory;
                in_ws = true;
            }
        } else {
            buf.append(alloc, c) catch return CacheError.OutOfMemory;
            in_ws = false;
        }
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// Collects and normalizes all values for a single header name across `request_headers`
/// by joining multiple occurrences with `", "` (RFC 9110 §5.3).
/// Returns `null` if the header is absent in `request_headers`.
pub fn collectNormalizedRequestHeader(
    alloc: std.mem.Allocator,
    request_headers: []const HeaderPair,
    header_name: string,
): ([]u8)? ! CacheError {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let found = false;
    let i: usize = 0;
    while (i < request_headers.len) {
        if (eqIgnoreAsciiCase(request_headers[i].name, header_name)) {
            const norm = try normalizeVaryFieldValue(alloc, request_headers[i].value);
            defer alloc.free(norm);
            if (found) {
                buf.appendSlice(alloc, ", ") catch return CacheError.OutOfMemory;
            }
            buf.appendSlice(alloc, norm) catch return CacheError.OutOfMemory;
            found = true;
        }
        i += 1;
    }
    if (!found) {
        buf.deinit(alloc);
        return null;
    }
    const owned = buf.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
    return owned;
}

/// Captures the normalized request header values corresponding to a response's `Vary` header names.
/// Returns `null` if the response contains `Vary: *`.
pub fn captureVaryHeaders(
    alloc: std.mem.Allocator,
    request_headers: []const HeaderPair,
    response_headers: []const HeaderPair,
): ([]HttpCacheVaryHeader)? ! CacheError {
    const names_opt = responseVaryHeaderNames(alloc, response_headers) catch |e| return e;
    if (names_opt == null) return null;
    const names = names_opt.?;
    defer {
        let k: usize = 0;
        while (k < names.len) {
            alloc.free(names[k]);
            k += 1;
        }
        alloc.free(names);
    }

    let out: std.ArrayListUnmanaged(HttpCacheVaryHeader) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            alloc.free(out.items[k].name);
            if (out.items[k].value != null) alloc.free(out.items[k].value.?);
            k += 1;
        }
        out.deinit(alloc);
    }

    let i: usize = 0;
    while (i < names.len) {
        const name_copy = try dupeStr(alloc, names[i]);
        const val_opt = collectNormalizedRequestHeader(alloc, request_headers, names[i]) catch |e| {
            alloc.free(name_copy);
            return e;
        };
        out.append(alloc, HttpCacheVaryHeader{
            name: name_copy,
            value: val_opt,
        }) catch {
            alloc.free(name_copy);
            if (val_opt != null) alloc.free(val_opt.?);
            return CacheError.OutOfMemory;
        };
        i += 1;
    }

    const owned = out.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
    return owned;
}

/// Checks whether a new request's headers match all captured `Vary` headers of a cached entry.
pub fn varyHeadersMatch(
    alloc: std.mem.Allocator,
    captured_vary: []const HttpCacheVaryHeader,
    request_headers: []const HeaderPair,
): bool ! CacheError {
    let i: usize = 0;
    while (i < captured_vary.len) {
        const expected = captured_vary[i];
        const actual_opt = collectNormalizedRequestHeader(alloc, request_headers, expected.name) catch |e| return e;
        defer {
            if (actual_opt != null) alloc.free(actual_opt.?);
        }
        if (expected.value == null && actual_opt == null) {
            i += 1;
            continue;
        }
        if (expected.value == null || actual_opt == null) {
            return false;
        }
        const norm_expected = try normalizeVaryFieldValue(alloc, expected.value.?);
        defer alloc.free(norm_expected);
        if (!strEq(norm_expected, actual_opt.?)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Computes a deterministic variant signature string for a list of captured Vary headers.
/// Used to distinguish multiple Vary variants stored under the same URL key.
pub fn buildVarySignature(
    alloc: std.mem.Allocator,
    vary_headers: []const HttpCacheVaryHeader,
): ([]u8) ! CacheError {
    if (vary_headers.len == 0) {
        return dupeStr(alloc, "default");
    }
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let i: usize = 0;
    while (i < vary_headers.len) {
        if (i > 0) buf.append(alloc, '\n') catch return CacheError.OutOfMemory;
        buf.appendSlice(alloc, vary_headers[i].name) catch return CacheError.OutOfMemory;
        buf.append(alloc, ':') catch return CacheError.OutOfMemory;
        if (vary_headers[i].value != null) {
            buf.append(alloc, '1') catch return CacheError.OutOfMemory;
            buf.append(alloc, '=') catch return CacheError.OutOfMemory;
            const norm = try normalizeVaryFieldValue(alloc, vary_headers[i].value.?);
            defer alloc.free(norm);
            buf.appendSlice(alloc, norm) catch return CacheError.OutOfMemory;
        } else {
            buf.append(alloc, '0') catch return CacheError.OutOfMemory;
        }
        i += 1;
    }
    return buf.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

pub fn freeVaryHeaders(alloc: std.mem.Allocator, headers: []const HttpCacheVaryHeader) {
    let i: usize = 0;
    while (i < headers.len) {
        alloc.free(headers[i].name);
        if (headers[i].value != null) alloc.free(headers[i].value.?);
        i += 1;
    }
    alloc.free(headers);
}
