// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/revalidation.rs | Synced: 2026-12-03
// packages/http-cache/src/revalidation.cp — RFC 9111 §4.3 conditional request generation & 304 header merge.

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    CacheError,
    HeaderPair,
    eqIgnoreAsciiCase,
    strEq,
    trimAscii,
    allocLowerAscii,
    dupeStr,
} from "./types.cp";

/// Builds conditional request headers (`If-None-Match`, `If-Modified-Since`)
/// from cached response validators (`ETag`, `Last-Modified`).
pub fn validationHeadersFromHeaders(
    alloc: std.mem.Allocator,
    record_headers: []const HeaderPair,
): ([]HeaderPair) ! CacheError {
    let out = ManagedVec<HeaderPair>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            unsafe {
                alloc.free(out.items[k].name);
                alloc.free(out.items[k].value);
            }
            k += 1;
        }
    }

    let found_etag = false;
    let found_lm = false;
    let i: usize = 0;
    while (i < record_headers.len) {
        if (!found_etag && eqIgnoreAsciiCase(record_headers[i].name, "etag")) {
            const n = try dupeStr(alloc, "If-None-Match");
            const v = dupeStr(alloc, record_headers[i].value) catch |e| {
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
            found_etag = true;
        } else if (!found_lm && eqIgnoreAsciiCase(record_headers[i].name, "last-modified")) {
            const n = try dupeStr(alloc, "If-Modified-Since");
            const v = dupeStr(alloc, record_headers[i].value) catch |e| {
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
            found_lm = true;
        }
        i += 1;
    }

    return unsafe { alloc.dupe(HeaderPair, out.asSlice()) } catch return CacheError.OutOfMemory;
}

fn isStandardHopByHopOrSkipped(lower_name: string): bool {
    return strEq(lower_name, "content-length") ||
        strEq(lower_name, "connection") ||
        strEq(lower_name, "keep-alive") ||
        strEq(lower_name, "proxy-authenticate") ||
        strEq(lower_name, "proxy-authorization") ||
        strEq(lower_name, "te") ||
        strEq(lower_name, "trailer") ||
        strEq(lower_name, "transfer-encoding") ||
        strEq(lower_name, "upgrade");
}

fn collectConnectionNominatedHeaders(
    alloc: std.mem.Allocator,
    headers: []const HeaderPair,
): ([]string) ! CacheError {
    let out = ManagedVec<string>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            unsafe { alloc.free(out.items[k]); }
            k += 1;
        }
    }

    let i: usize = 0;
    while (i < headers.len) {
        if (eqIgnoreAsciiCase(headers[i].name, "connection")) {
            const val = headers[i].value;
            let start: usize = 0;
            let pos: usize = 0;
            while (pos <= val.len) {
                if (pos == val.len || val[pos] == ',') {
                    const tok = trimAscii(val[start..pos]);
                    if (tok.len > 0) {
                        const lower = try allocLowerAscii(alloc, tok);
                        out.push(lower) catch {
                            unsafe { alloc.free(lower); }
                            return CacheError.OutOfMemory;
                        };
                    }
                    start = pos + 1;
                }
                pos += 1;
            }
        }
        i += 1;
    }

    return unsafe { alloc.dupe(string, out.asSlice()) } catch return CacheError.OutOfMemory;
}

fn shouldSkipNotModifiedHeader(
    alloc: std.mem.Allocator,
    name: string,
    nominated: []const string,
): bool ! CacheError {
    const lower = try allocLowerAscii(alloc, name);
    defer unsafe { alloc.free(lower); }

    if (isStandardHopByHopOrSkipped(lower)) return true;
    let i: usize = 0;
    while (i < nominated.len) {
        if (strEq(nominated[i], lower)) return true;
        i += 1;
    }
    return false;
}

/// Merges 304 Not Modified response headers into cached headers while preserving the
/// cached representation body and stripping hop-by-hop / Connection-nominated fields (RFC 9111 §3.2).
pub fn mergeNotModifiedHeaders(
    alloc: std.mem.Allocator,
    cached_headers: []const HeaderPair,
    not_modified_headers: []const HeaderPair,
): ([]HeaderPair) ! CacheError {
    let out = ManagedVec<HeaderPair>.init(alloc);
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            unsafe {
                alloc.free(out.items[k].name);
                alloc.free(out.items[k].value);
            }
            k += 1;
        }
    }

    // Clone cached headers
    let i: usize = 0;
    while (i < cached_headers.len) {
        const n = try dupeStr(alloc, cached_headers[i].name);
        const v = dupeStr(alloc, cached_headers[i].value) catch |e| {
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

    const nominated = try collectConnectionNominatedHeaders(alloc, not_modified_headers);
    defer {
        let k: usize = 0;
        while (k < nominated.len) {
            unsafe { alloc.free(nominated[k]); }
            k += 1;
        }
        unsafe { alloc.free(nominated); }
    }

    let j: usize = 0;
    while (j < not_modified_headers.len) {
        const nm_name = not_modified_headers[j].name;
        const nm_val = not_modified_headers[j].value;
        if (try shouldSkipNotModifiedHeader(alloc, nm_name, nominated)) {
            j += 1;
            continue;
        }
        let replaced = false;
        let idx: usize = 0;
        while (idx < out.items.len) {
            if (eqIgnoreAsciiCase(out.items[idx].name, nm_name)) {
                const new_val = try dupeStr(alloc, nm_val);
                unsafe { alloc.free(out.items[idx].value); }
                out.items[idx].value = new_val;
                replaced = true;
                break;
            }
            idx += 1;
        }
        if (!replaced) {
            const n = try dupeStr(alloc, nm_name);
            const v = dupeStr(alloc, nm_val) catch |e| {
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
        j += 1;
    }

    return unsafe { alloc.dupe(HeaderPair, out.asSlice()) } catch return CacheError.OutOfMemory;
}

pub fn freeHeaderPairs(alloc: std.mem.Allocator, headers: []const HeaderPair) {
    unsafe {
        let i: usize = 0;
        while (i < headers.len) {
            alloc.free(headers[i].name);
            alloc.free(headers[i].value);
            i += 1;
        }
        alloc.free(headers);
    }
}
