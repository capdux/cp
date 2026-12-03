// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB Key representation, canonical order-preserving encoding (number < date < string < binary),
// decoding, comparator, and lightweight JSON keyPath extractor.

import std from "std";
import { IDBError } from "./types.cp";

pub const KEY_TAG_NUMBER: u8 = 0x10;
pub const KEY_TAG_DATE: u8 = 0x20;
pub const KEY_TAG_STRING: u8 = 0x30;
pub const KEY_TAG_BINARY: u8 = 0x40;

pub enum IDBKeyKind: u8 {
    Number = 1,
    Date = 2,
    String = 3,
    Binary = 4,
}

pub struct IDBKey {
    pub kind: IDBKeyKind = IDBKeyKind.Number,
    pub num: f64 = 0.0,
    pub bytes: []const u8 = "",
    pub owned_buf: ([]u8)? = null,

    pub static fn number(v: f64): IDBKey! {
        if (std.math.isNan(v)) {
            return IDBError.InvalidKey;
        }
        const norm: f64 = if (v == 0.0) 0.0 else v;
        return IDBKey {
            kind: IDBKeyKind.Number,
            num: norm,
            bytes: "",
            owned_buf: null,
        };
    }

    pub static fn date(ms: f64): IDBKey! {
        if (std.math.isNan(ms)) {
            return IDBError.InvalidKey;
        }
        const norm: f64 = if (ms == 0.0) 0.0 else ms;
        return IDBKey {
            kind: IDBKeyKind.Date,
            num: norm,
            bytes: "",
            owned_buf: null,
        };
    }

    pub static fn stringRef(s: []const u8): IDBKey {
        return IDBKey {
            kind: IDBKeyKind.String,
            num: 0.0,
            bytes: s,
            owned_buf: null,
        };
    }

    pub static fn fromString(alloc: std.mem.Allocator, s: []const u8): IDBKey! {
        const dup = alloc.dupe(u8, s) catch return IDBError.OutOfMemory;
        return IDBKey {
            kind: IDBKeyKind.String,
            num: 0.0,
            bytes: dup,
            owned_buf: dup,
        };
    }

    pub static fn binaryRef(b: []const u8): IDBKey {
        return IDBKey {
            kind: IDBKeyKind.Binary,
            num: 0.0,
            bytes: b,
            owned_buf: null,
        };
    }

    pub static fn fromBinary(alloc: std.mem.Allocator, b: []const u8): IDBKey! {
        const dup = alloc.dupe(u8, b) catch return IDBError.OutOfMemory;
        return IDBKey {
            kind: IDBKeyKind.Binary,
            num: 0.0,
            bytes: dup,
            owned_buf: dup,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): IDBKey! {
        if (_.kind == IDBKeyKind.Number) {
            return IDBKey.number(_.num);
        }
        if (_.kind == IDBKeyKind.Date) {
            return IDBKey.date(_.num);
        }
        if (_.kind == IDBKeyKind.String) {
            return IDBKey.fromString(alloc, _.bytes);
        }
        return IDBKey.fromBinary(alloc, _.bytes);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_buf) {
            alloc.free(buf);
            _.owned_buf = null;
            _.bytes = "";
        }
    }

    pub fn validate(): void! {
        if (_.kind == IDBKeyKind.Number || _.kind == IDBKeyKind.Date) {
            if (std.math.isNan(_.num)) {
                return IDBError.InvalidKey;
            }
        }
    }

    /// Canonical order-preserving encoding:
    ///   Number (0x10) < Date (0x20) < String (0x30) < Binary (0x40)
    /// IEEE-754 f64 is mapped to big-endian sortable u64 bits so SQLite BLOB memcmp
    /// matches IndexedDB key ordering exactly.
    pub fn encodeOrdered(alloc: std.mem.Allocator): ([]u8)! {
        _.validate()?;
        if (_.kind == IDBKeyKind.Number || _.kind == IDBKeyKind.Date) {
            let out = alloc.alloc(u8, 9) catch return IDBError.OutOfMemory;
            out[0] = if (_.kind == IDBKeyKind.Number) KEY_TAG_NUMBER else KEY_TAG_DATE;
            const norm: f64 = if (_.num == 0.0) 0.0 else _.num;
            const raw_bits: u64 = @bitCast(norm);
            const sortable: u64 = if ((raw_bits & 0x8000_0000_0000_0000) != 0)
                ~raw_bits
            else
                (raw_bits ^ 0x8000_0000_0000_0000);
            out[1] = @intCast((sortable >> 56) & 0xFF);
            out[2] = @intCast((sortable >> 48) & 0xFF);
            out[3] = @intCast((sortable >> 40) & 0xFF);
            out[4] = @intCast((sortable >> 32) & 0xFF);
            out[5] = @intCast((sortable >> 24) & 0xFF);
            out[6] = @intCast((sortable >> 16) & 0xFF);
            out[7] = @intCast((sortable >> 8) & 0xFF);
            out[8] = @intCast(sortable & 0xFF);
            return out;
        }
        const tag: u8 = if (_.kind == IDBKeyKind.String) KEY_TAG_STRING else KEY_TAG_BINARY;
        let out = alloc.alloc(u8, 1 + _.bytes.len) catch return IDBError.OutOfMemory;
        out[0] = tag;
        if (_.bytes.len > 0) {
            @memcpy(out[1..1 + _.bytes.len], _.bytes);
        }
        return out;
    }

    pub static fn decodeOrdered(alloc: std.mem.Allocator, encoded: []const u8): IDBKey! {
        if (encoded.len == 0) {
            return IDBError.InvalidKey;
        }
        const tag = encoded[0];
        if (tag == KEY_TAG_NUMBER || tag == KEY_TAG_DATE) {
            if (encoded.len != 9) {
                return IDBError.InvalidKey;
            }
            const sortable: u64 = (@as(u64, encoded[1]) << 56) |
                (@as(u64, encoded[2]) << 48) |
                (@as(u64, encoded[3]) << 40) |
                (@as(u64, encoded[4]) << 32) |
                (@as(u64, encoded[5]) << 24) |
                (@as(u64, encoded[6]) << 16) |
                (@as(u64, encoded[7]) << 8) |
                @as(u64, encoded[8]);
            const raw_bits: u64 = if ((sortable & 0x8000_0000_0000_0000) != 0)
                (sortable ^ 0x8000_0000_0000_0000)
            else
                ~sortable;
            const val: f64 = @bitCast(raw_bits);
            if (tag == KEY_TAG_NUMBER) {
                return IDBKey.number(val);
            }
            return IDBKey.date(val);
        }
        if (tag == KEY_TAG_STRING) {
            return IDBKey.fromString(alloc, encoded[1..]);
        }
        if (tag == KEY_TAG_BINARY) {
            return IDBKey.fromBinary(alloc, encoded[1..]);
        }
        return IDBError.InvalidKey;
    }

    /// Compare two keys according to IndexedDB spec:
    /// Number < Date < String < Binary. Returns -1, 0, or 1.
    pub static fn compare(a: IDBKey, b: IDBKey): i32 {
        const ka: u8 = a.kind as u8;
        const kb: u8 = b.kind as u8;
        if (ka < kb) return -1;
        if (ka > kb) return 1;
        if (a.kind == IDBKeyKind.Number || a.kind == IDBKeyKind.Date) {
            const na: f64 = if (a.num == 0.0) 0.0 else a.num;
            const nb: f64 = if (b.num == 0.0) 0.0 else b.num;
            if (na < nb) return -1;
            if (na > nb) return 1;
            return 0;
        }
        return compareBytes(a.bytes, b.bytes);
    }

    pub fn equals(other: IDBKey): bool {
        return IDBKey.compare(_, other) == 0;
    }
}

pub fn compareBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

pub struct IDBRecord {
    pub key: IDBKey,
    pub primary_key: IDBKey,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        _.primary_key.deinit(alloc);
        if (_.value.len > 0) {
            alloc.free(_.value);
            _.value = "";
        }
    }
}

pub fn freeRecords(alloc: std.mem.Allocator, records: []IDBRecord) {
    let i: usize = 0;
    while (i < records.len) : (i += 1) {
        records[i].deinit(alloc);
    }
    if (records.len > 0) {
        alloc.free(records);
    }
}

// ============================================================================
// Lightweight JSON keyPath Extractor (supports dotted paths e.g. "id", "user.email")
// ============================================================================

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn skipWs(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len && isWs(src[i])) : (i += 1) {}
    return i;
}

fn skipJsonString(src: []const u8, start: usize): usize? {
    if (start >= src.len || src[start] != '"') return null;
    let i = start + 1;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\') {
            i += 1;
            if (i >= src.len) return null;
        } else if (src[i] == '"') {
            return i + 1;
        }
    }
    return null;
}

fn skipJsonValue(src: []const u8, start: usize): usize? {
    let i = skipWs(src, start);
    if (i >= src.len) return null;
    const ch = src[i];
    if (ch == '"') {
        return skipJsonString(src, i);
    }
    if (ch == '{' || ch == '[') {
        let depth: usize = 0;
        while (i < src.len) : (i += 1) {
            if (src[i] == '"') {
                if (next_i := skipJsonString(src, i)) {
                    i = next_i - 1;
                } else {
                    return null;
                }
            } else if (src[i] == '{' || src[i] == '[') {
                depth += 1;
            } else if (src[i] == '}' || src[i] == ']') {
                depth -= 1;
                if (depth == 0) return i + 1;
            }
        }
        return null;
    }
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (c == ',' || c == '}' || c == ']' || isWs(c)) {
            return i;
        }
    }
    return i;
}

fn findObjectFieldSlice(obj_src: []const u8, field_name: []const u8): ([]const u8)? {
    let i = skipWs(obj_src, 0);
    if (i >= obj_src.len || obj_src[i] != '{') return null;
    i += 1;
    while (i < obj_src.len) {
        i = skipWs(obj_src, i);
        if (i >= obj_src.len || obj_src[i] == '}') return null;
        if (obj_src[i] != '"') return null;
        const key_start = i + 1;
        const key_end_opt = skipJsonString(obj_src, i);
        if (key_end := key_end_opt) {
            const raw_key = obj_src[key_start..key_end - 1];
            i = skipWs(obj_src, key_end);
            if (i >= obj_src.len || obj_src[i] != ':') return null;
            i = skipWs(obj_src, i + 1);
            const val_start = i;
            const val_end_opt = skipJsonValue(obj_src, val_start);
            if (val_end := val_end_opt) {
                if (compareBytes(raw_key, field_name) == 0) {
                    return obj_src[val_start..val_end];
                }
                i = skipWs(obj_src, val_end);
                if (i < obj_src.len && obj_src[i] == ',') {
                    i += 1;
                    continue;
                }
                if (i < obj_src.len && obj_src[i] == '}') {
                    return null;
                }
                return null;
            }
            return null;
        }
        return null;
    }
    return null;
}

/// Extract an IDBKey (string or number) from a JSON byte payload along `key_path` (e.g. "id" or "user.email").
pub fn extractKeyFromJson(alloc: std.mem.Allocator, json_bytes: []const u8, key_path: []const u8): (IDBKey?)! {
    if (key_path.len == 0 || json_bytes.len == 0) return null;
    let cur = json_bytes;
    let seg_start: usize = 0;
    let p: usize = 0;
    while (p <= key_path.len) : (p += 1) {
        if (p == key_path.len || key_path[p] == '.') {
            const seg = key_path[seg_start..p];
            if (seg.len == 0) return null;
            if (next_slice := findObjectFieldSlice(cur, seg)) {
                cur = next_slice;
            } else {
                return null;
            }
            seg_start = p + 1;
        }
    }

    const start = skipWs(cur, 0);
    if (start >= cur.len) return null;
    const ch = cur[start];
    if (ch == '"') {
        if (end_pos := skipJsonString(cur, start)) {
            const str_val = cur[start + 1..end_pos - 1];
            return IDBKey.fromString(alloc, str_val)?;
        }
        return null;
    }
    if (ch == '-' || (ch >= '0' && ch <= '9')) {
        let end_num = start;
        while (end_num < cur.len && !isWs(cur[end_num]) && cur[end_num] != ',' && cur[end_num] != '}' && cur[end_num] != ']') : (end_num += 1) {}
        const num_str = cur[start..end_num];
        const parsed = std.fmt.parseFloat(f64, num_str) catch return null;
        return IDBKey.number(parsed)?;
    }
    return null;
}
