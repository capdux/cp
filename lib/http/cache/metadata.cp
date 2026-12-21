// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/metadata.rs | Synced: 2026-12-03
// packages/http-cache/src/metadata.cp — Deterministic metadata serialization, atomic disk persistence, and touch helpers.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { readFileSync, writeFileSync, exists, rename, remove } from "cap:fs";
import {
    HTTP_CACHE_FORMAT_VERSION,
    META_FILE_NAME,
    CacheError,
    HeaderPair,
    HttpCacheVaryHeader,
    HttpCacheEntryMetadata,
    parseU64Strict,
    dupeStr,
    strEq,
} from "./types.cp";
import { safeBodyFileName } from "./path_safety.cp";
import { uniqueSuffixAlloc } from "./time.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ReadMetadataStatus {
    Ok,
    Missing,
    Invalid,
    Io,
}

/// Escapes arbitrary byte string into hex for lossless, injection-proof line serialization.
fn appendHexEncoded(
    buf: *OwnedBytes,
    data: string,
): void ! CacheError {
    const hex_chars = "0123456789abcdef";
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        buf.appendByte(hex_chars[@as(usize, b >> 4)]) catch return CacheError.OutOfMemory;
        buf.appendByte(hex_chars[@as(usize, b & 0x0F)]) catch return CacheError.OutOfMemory;
        i += 1;
    }
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn decodeHexAlloc(alloc: std.mem.Allocator, hex: string): ([]u8)? ! CacheError {
    if (hex.len % 2 != 0) return null;
    const out_len = hex.len / 2;
    let out = unsafe { alloc.alloc(u8, out_len) } catch return CacheError.OutOfMemory;
    let i: usize = 0;
    while (i < out_len) {
        const hi = hexNibble(hex[i * 2]);
        const lo = hexNibble(hex[i * 2 + 1]);
        if (hi == null || lo == null) {
            unsafe { alloc.free(out); }
            return null;
        }
        out[i] = (hi.? << 4) | lo.?;
        i += 1;
    }
    return out;
}

fn appendLine(
    buf: *OwnedBytes,
    prefix: string,
    val: string,
): void ! CacheError {
    buf.appendSlice(prefix) catch return CacheError.OutOfMemory;
    buf.appendSlice(val) catch return CacheError.OutOfMemory;
    buf.appendByte('\n') catch return CacheError.OutOfMemory;
}

fn appendHexLine(
    buf: *OwnedBytes,
    prefix: string,
    val: string,
): void ! CacheError {
    buf.appendSlice(prefix) catch return CacheError.OutOfMemory;
    try appendHexEncoded(buf, val);
    buf.appendByte('\n') catch return CacheError.OutOfMemory;
}

/// Serializes `HttpCacheEntryMetadata` into a deterministic, lossless on-disk format (v4).
pub fn serializeMetadata(
    alloc: std.mem.Allocator,
    meta: HttpCacheEntryMetadata,
): ([]u8) ! CacheError {
    let buf = OwnedBytes.init(alloc);

    const ver_str = std.fmt.allocPrint(alloc, "{d}", .{meta.version}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(ver_str); }
    try appendLine(&buf, "V:", ver_str);

    try appendHexLine(&buf, "REQ:", meta.request_url);
    try appendHexLine(&buf, "FIN:", meta.final_url);

    const status_str = std.fmt.allocPrint(alloc, "{d}", .{meta.status}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(status_str); }
    try appendLine(&buf, "ST:", status_str);

    if (meta.status_text != null) {
        try appendHexLine(&buf, "STT:", meta.status_text.?);
    } else {
        try appendLine(&buf, "STT:", "-");
    }

    const stored_str = std.fmt.allocPrint(alloc, "{d}", .{meta.stored_at_unix_ms}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(stored_str); }
    try appendLine(&buf, "SAT:", stored_str);

    const used_str = std.fmt.allocPrint(alloc, "{d}", .{meta.last_used_at_unix_ms}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(used_str); }
    try appendLine(&buf, "LUT:", used_str);

    if (meta.expires_at_unix_ms != null) {
        const exp_str = std.fmt.allocPrint(alloc, "{d}", .{meta.expires_at_unix_ms.?}) catch return CacheError.OutOfMemory;
        defer unsafe { alloc.free(exp_str); }
        try appendLine(&buf, "EXP:", exp_str);
    } else {
        try appendLine(&buf, "EXP:", "-");
    }

    try appendHexLine(&buf, "BODY:", meta.body_file);

    const hdr_count = std.fmt.allocPrint(alloc, "{d}", .{meta.headers.len}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(hdr_count); }
    try appendLine(&buf, "HC:", hdr_count);

    let i: usize = 0;
    while (i < meta.headers.len) {
        buf.appendSlice("H:") catch return CacheError.OutOfMemory;
        try appendHexEncoded(&buf, meta.headers[i].name);
        buf.appendByte(':') catch return CacheError.OutOfMemory;
        try appendHexEncoded(&buf, meta.headers[i].value);
        buf.appendByte('\n') catch return CacheError.OutOfMemory;
        i += 1;
    }

    const vary_count = std.fmt.allocPrint(alloc, "{d}", .{meta.vary_headers.len}) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(vary_count); }
    try appendLine(&buf, "VC:", vary_count);

    let j: usize = 0;
    while (j < meta.vary_headers.len) {
        buf.appendSlice("Y:") catch return CacheError.OutOfMemory;
        try appendHexEncoded(&buf, meta.vary_headers[j].name);
        buf.appendByte(':') catch return CacheError.OutOfMemory;
        if (meta.vary_headers[j].value != null) {
            buf.appendByte('1') catch return CacheError.OutOfMemory;
            buf.appendByte(':') catch return CacheError.OutOfMemory;
            try appendHexEncoded(&buf, meta.vary_headers[j].value.?);
        } else {
            buf.appendByte('0') catch return CacheError.OutOfMemory;
        }
        buf.appendByte('\n') catch return CacheError.OutOfMemory;
        j += 1;
    }

    return buf.toOwnedSlice() catch return CacheError.OutOfMemory;
}

/// Deserializes an `HttpCacheEntryMetadata` from raw bytes.
/// Returns `CacheError.InvalidMetadata` if format version != 4 or any required field is malformed.
pub fn deserializeMetadata(
    alloc: std.mem.Allocator,
    raw: string,
): HttpCacheEntryMetadata ! CacheError {
    let version: u32 = 0;
    let has_version = false;
    let request_url: ([]u8)? = null;
    let final_url: ([]u8)? = null;
    let status: u16 = 0;
    let has_status = false;
    let status_text: ([]u8)? = null;
    let stored_at: u64 = 0;
    let last_used: u64 = 0;
    let expires_at: u64? = null;
    let body_file: ([]u8)? = null;
    let headers = ManagedVec<HeaderPair>.init(alloc);
    let vary_headers = ManagedVec<HttpCacheVaryHeader>.init(alloc);

    errdefer {
        unsafe {
            if (request_url != null) alloc.free(request_url.?);
            if (final_url != null) alloc.free(final_url.?);
            if (status_text != null) alloc.free(status_text.?);
            if (body_file != null) alloc.free(body_file.?);
            let hi: usize = 0;
            while (hi < headers.items.len) {
                alloc.free(headers.items[hi].name);
                alloc.free(headers.items[hi].value);
                hi += 1;
            }
            let vi: usize = 0;
            while (vi < vary_headers.items.len) {
                alloc.free(vary_headers.items[vi].name);
                if (vary_headers.items[vi].value != null) alloc.free(vary_headers.items[vi].value.?);
                vi += 1;
            }
        }
    }

    let line_start: usize = 0;
    let pos: usize = 0;
    while (pos <= raw.len) {
        if (pos == raw.len || raw[pos] == '\n') {
            let line = raw[line_start..pos];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            if (line.len > 0) {
                if (line.len >= 2 && line[0] == 'V' && line[1] == ':') {
                    const v_opt = parseU64Strict(line[2..line.len]);
                    if (v_opt == null || v_opt.? > 4294967295) return CacheError.InvalidMetadata;
                    version = @intCast(v_opt.?);
                    has_version = true;
                } else if (line.len >= 4 && strEq(line[0..4], "REQ:")) {
                    const dec_buf = decodeHexAlloc(alloc, line[4..line.len]) catch |e| return e;
                    if (dec_buf == null) return CacheError.InvalidMetadata;
                    if (request_url != null) unsafe { alloc.free(request_url.?); }
                    request_url = dec_buf.?;
                } else if (line.len >= 4 && strEq(line[0..4], "FIN:")) {
                    const dec_buf = decodeHexAlloc(alloc, line[4..line.len]) catch |e| return e;
                    if (dec_buf == null) return CacheError.InvalidMetadata;
                    if (final_url != null) unsafe { alloc.free(final_url.?); }
                    final_url = dec_buf.?;
                } else if (line.len >= 3 && strEq(line[0..3], "ST:")) {
                    const st_opt = parseU64Strict(line[3..line.len]);
                    if (st_opt == null || st_opt.? > 65535) return CacheError.InvalidMetadata;
                    status = @intCast(st_opt.?);
                    has_status = true;
                } else if (line.len >= 4 && strEq(line[0..4], "STT:")) {
                    const rest = line[4..line.len];
                    if (!strEq(rest, "-")) {
                        const dec_buf = decodeHexAlloc(alloc, rest) catch |e| return e;
                        if (dec_buf == null) return CacheError.InvalidMetadata;
                        if (status_text != null) unsafe { alloc.free(status_text.?); }
                        status_text = dec_buf.?;
                    }
                } else if (line.len >= 4 && strEq(line[0..4], "SAT:")) {
                    const v_opt = parseU64Strict(line[4..line.len]);
                    if (v_opt == null) return CacheError.InvalidMetadata;
                    stored_at = v_opt.?;
                } else if (line.len >= 4 && strEq(line[0..4], "LUT:")) {
                    const v_opt = parseU64Strict(line[4..line.len]);
                    if (v_opt == null) return CacheError.InvalidMetadata;
                    last_used = v_opt.?;
                } else if (line.len >= 4 && strEq(line[0..4], "EXP:")) {
                    const rest = line[4..line.len];
                    if (strEq(rest, "-")) {
                        expires_at = null;
                    } else {
                        const v_opt = parseU64Strict(rest);
                        if (v_opt == null) return CacheError.InvalidMetadata;
                        expires_at = v_opt.?;
                    }
                } else if (line.len >= 5 && strEq(line[0..5], "BODY:")) {
                    const dec_buf = decodeHexAlloc(alloc, line[5..line.len]) catch |e| return e;
                    if (dec_buf == null) return CacheError.InvalidMetadata;
                    if (body_file != null) unsafe { alloc.free(body_file.?); }
                    body_file = dec_buf.?;
                } else if (line.len >= 2 && line[0] == 'H' && line[1] == ':') {
                    const rest = line[2..line.len];
                    let sep: usize? = null;
                    let k: usize = 0;
                    while (k < rest.len) {
                        if (rest[k] == ':') {
                            sep = k;
                            break;
                        }
                        k += 1;
                    }
                    if (sep == null) return CacheError.InvalidMetadata;
                    const name_dec = decodeHexAlloc(alloc, rest[0..sep.?]) catch |e| return e;
                    if (name_dec == null) return CacheError.InvalidMetadata;
                    const val_dec = decodeHexAlloc(alloc, rest[sep.? + 1 .. rest.len]) catch |e| {
                        unsafe { alloc.free(name_dec.?); }
                        return e;
                    };
                    if (val_dec == null) {
                        unsafe { alloc.free(name_dec.?); }
                        return CacheError.InvalidMetadata;
                    }
                    headers.push(HeaderPair{
                        name: name_dec.?,
                        value: val_dec.?,
                    }) catch {
                        unsafe {
                            alloc.free(name_dec.?);
                            alloc.free(val_dec.?);
                        }
                        return CacheError.OutOfMemory;
                    };
                } else if (line.len >= 2 && line[0] == 'Y' && line[1] == ':') {
                    const rest = line[2..line.len];
                    let sep1: usize? = null;
                    let k: usize = 0;
                    while (k < rest.len) {
                        if (rest[k] == ':') {
                            sep1 = k;
                            break;
                        }
                        k += 1;
                    }
                    if (sep1 == null || sep1.? + 1 >= rest.len) return CacheError.InvalidMetadata;
                    const name_dec = decodeHexAlloc(alloc, rest[0..sep1.?]) catch |e| return e;
                    if (name_dec == null) return CacheError.InvalidMetadata;
                    const flag = rest[sep1.? + 1];
                    let val_opt: string? = null;
                    if (flag == '1') {
                        if (sep1.? + 2 >= rest.len || rest[sep1.? + 2] != ':') {
                            unsafe { alloc.free(name_dec.?); }
                            return CacheError.InvalidMetadata;
                        }
                        const val_dec = decodeHexAlloc(alloc, rest[sep1.? + 3 .. rest.len]) catch |e| {
                            unsafe { alloc.free(name_dec.?); }
                            return e;
                        };
                        if (val_dec == null) {
                            unsafe { alloc.free(name_dec.?); }
                            return CacheError.InvalidMetadata;
                        }
                        val_opt = val_dec.?;
                    } else if (flag != '0') {
                        unsafe { alloc.free(name_dec.?); }
                        return CacheError.InvalidMetadata;
                    }
                    vary_headers.push(HttpCacheVaryHeader{
                        name: name_dec.?,
                        value: val_opt,
                    }) catch {
                        unsafe {
                            alloc.free(name_dec.?);
                            if (val_opt != null) alloc.free(val_opt.?);
                        }
                        return CacheError.OutOfMemory;
                    };
                }
            }
            line_start = pos + 1;
        }
        pos += 1;
    }

    if (!has_version || version != HTTP_CACHE_FORMAT_VERSION || !has_status ||
        request_url == null || final_url == null || body_file == null)
    {
        return CacheError.InvalidMetadata;
    }

    const owned_hdrs = unsafe { alloc.dupe(HeaderPair, headers.asSlice()) } catch return CacheError.OutOfMemory;
    const owned_vary = unsafe { alloc.dupe(HttpCacheVaryHeader, vary_headers.asSlice()) } catch {
        unsafe { alloc.free(owned_hdrs); }
        return CacheError.OutOfMemory;
    };

    return HttpCacheEntryMetadata{
        version: version,
        request_url: request_url.?,
        final_url: final_url.?,
        status: status,
        status_text: status_text,
        headers: owned_hdrs,
        stored_at_unix_ms: stored_at,
        last_used_at_unix_ms: last_used,
        expires_at_unix_ms: expires_at,
        vary_headers: owned_vary,
        body_file: body_file.?,
    };
}

/// Deep-clones an `HttpCacheEntryMetadata` using `alloc`.
pub fn cloneMetadata(
    alloc: std.mem.Allocator,
    meta: HttpCacheEntryMetadata,
): HttpCacheEntryMetadata ! CacheError {
    const req_url = try dupeStr(alloc, meta.request_url);
    errdefer unsafe { alloc.free(req_url); }
    const fin_url = try dupeStr(alloc, meta.final_url);
    errdefer unsafe { alloc.free(fin_url); }
    let st_text: string? = null;
    if (meta.status_text != null) {
        st_text = try dupeStr(alloc, meta.status_text.?);
    }
    errdefer {
        if (st_text != null) unsafe { alloc.free(st_text.?); }
    }
    const body_f = try dupeStr(alloc, meta.body_file);
    errdefer unsafe { alloc.free(body_f); }

    let hdrs = ManagedVec<HeaderPair>.init(alloc);
    errdefer {
        unsafe {
            let i: usize = 0;
            while (i < hdrs.items.len) {
                alloc.free(hdrs.items[i].name);
                alloc.free(hdrs.items[i].value);
                i += 1;
            }
        }
    }
    let i: usize = 0;
    while (i < meta.headers.len) {
        const n = try dupeStr(alloc, meta.headers[i].name);
        const v = dupeStr(alloc, meta.headers[i].value) catch |e| {
            unsafe { alloc.free(n); }
            return e;
        };
        hdrs.push(HeaderPair{ name: n, value: v }) catch {
            unsafe {
                alloc.free(n);
                alloc.free(v);
            }
            return CacheError.OutOfMemory;
        };
        i += 1;
    }

    let vary = ManagedVec<HttpCacheVaryHeader>.init(alloc);
    errdefer {
        unsafe {
            let k: usize = 0;
            while (k < vary.items.len) {
                alloc.free(vary.items[k].name);
                if (vary.items[k].value != null) alloc.free(vary.items[k].value.?);
                k += 1;
            }
        }
    }
    let j: usize = 0;
    while (j < meta.vary_headers.len) {
        const n = try dupeStr(alloc, meta.vary_headers[j].name);
        let v_opt: string? = null;
        if (meta.vary_headers[j].value != null) {
            v_opt = dupeStr(alloc, meta.vary_headers[j].value.?) catch |e| {
                unsafe { alloc.free(n); }
                return e;
            };
        }
        vary.push(HttpCacheVaryHeader{ name: n, value: v_opt }) catch {
            unsafe {
                alloc.free(n);
                if (v_opt != null) alloc.free(v_opt.?);
            }
            return CacheError.OutOfMemory;
        };
        j += 1;
    }

    const owned_hdrs = unsafe { alloc.dupe(HeaderPair, hdrs.asSlice()) } catch return CacheError.OutOfMemory;
    const owned_vary = unsafe { alloc.dupe(HttpCacheVaryHeader, vary.asSlice()) } catch {
        unsafe { alloc.free(owned_hdrs); }
        return CacheError.OutOfMemory;
    };

    return HttpCacheEntryMetadata{
        version: meta.version,
        request_url: req_url,
        final_url: fin_url,
        status: meta.status,
        status_text: st_text,
        headers: owned_hdrs,
        stored_at_unix_ms: meta.stored_at_unix_ms,
        last_used_at_unix_ms: meta.last_used_at_unix_ms,
        expires_at_unix_ms: meta.expires_at_unix_ms,
        vary_headers: owned_vary,
        body_file: body_f,
    };
}

/// Frees all heap-owned fields inside an `HttpCacheEntryMetadata`.
pub fn freeMetadata(alloc: std.mem.Allocator, meta: HttpCacheEntryMetadata) {
    unsafe {
        alloc.free(meta.request_url);
        alloc.free(meta.final_url);
        if (meta.status_text != null) alloc.free(meta.status_text.?);
        alloc.free(meta.body_file);
        let i: usize = 0;
        while (i < meta.headers.len) {
            alloc.free(meta.headers[i].name);
            alloc.free(meta.headers[i].value);
            i += 1;
        }
        alloc.free(meta.headers);
        let j: usize = 0;
        while (j < meta.vary_headers.len) {
            alloc.free(meta.vary_headers[j].name);
            if (meta.vary_headers[j].value != null) alloc.free(meta.vary_headers[j].value.?);
            j += 1;
        }
        alloc.free(meta.vary_headers);
    }
}

/// Atomically writes metadata to `<entry_dir>/meta.json` via temp file + rename.
pub fn writeMetadataFile(
    alloc: std.mem.Allocator,
    entry_dir: string,
    meta: HttpCacheEntryMetadata,
): u64 ! CacheError {
    const serialized = try serializeMetadata(alloc, meta);
    defer unsafe { alloc.free(serialized); }

    const suffix = try uniqueSuffixAlloc(alloc);
    defer unsafe { alloc.free(suffix); }

    const tmp_path = std.fmt.allocPrint(alloc, "{s}/meta.{s}.tmp", .{ entry_dir, suffix }) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(tmp_path); }

    const meta_path = std.fmt.allocPrint(alloc, "{s}/{s}", .{ entry_dir, META_FILE_NAME }) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(meta_path); }

    writeFileSync(tmp_path, serialized);
    rename(tmp_path, meta_path);
    return @intCast(serialized.len);
}

/// Reads and deserializes metadata from `<entry_dir>/meta.json`.
pub fn readMetadataFile(
    alloc: std.mem.Allocator,
    entry_dir: string,
): HttpCacheEntryMetadata? ! CacheError {
    const meta_path = std.fmt.allocPrint(alloc, "{s}/{s}", .{ entry_dir, META_FILE_NAME }) catch return CacheError.OutOfMemory;
    defer unsafe { alloc.free(meta_path); }

    if (!exists(meta_path)) return null;
    const raw = readFileSync(meta_path);
    if (raw.len == 0) return null;
    const parsed = deserializeMetadata(alloc, raw) catch {
        // Corrupt metadata file: remove it so future lookups don't stall
        remove(meta_path);
        return null;
    };
    return parsed;
}

/// Reads the currently published safe body filename from `<entry_dir>/meta.json`, if any.
pub fn readPublishedBodyFile(alloc: std.mem.Allocator, entry_dir: string): ([]u8)? ! CacheError {
    const meta_opt = readMetadataFile(alloc, entry_dir) catch |e| return e;
    if (meta_opt == null) return null;
    const meta = meta_opt.?;
    defer freeMetadata(alloc, meta);
    if (!safeBodyFileName(meta.body_file)) return null;
    const copy = try dupeStr(alloc, meta.body_file);
    return copy;
}
