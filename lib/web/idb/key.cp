// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// IndexedDB 3.0 Key representation, canonical order-preserving binary encoding
// (number < date < string < binary < array, arbitrary nesting depth),
// decoding, comparator, nested/compound JSON keyPath extractor, and multiEntry extractor.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { IDBError } from "./types.cp";

pub const KEY_TAG_ARRAY_END: u8 = 0x00;
pub const KEY_TAG_NUMBER: u8 = 0x10;
pub const KEY_TAG_DATE: u8 = 0x20;
pub const KEY_TAG_STRING: u8 = 0x30;
pub const KEY_TAG_BINARY: u8 = 0x40;
pub const KEY_TAG_ARRAY: u8 = 0x50;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IDBKeyKind: u8 {
    Number = 1,
    Date = 2,
    String = 3,
    Binary = 4,
    Array = 5,
}

const EMPTY_KEYS: [0]IDBKey = [];

pub struct IDBKey {
    pub kind: IDBKeyKind = IDBKeyKind.Number,
    pub num: f64 = 0.0,
    pub bytes: []const u8 = "",
    pub owned_buf: ([]u8)? = null,
    pub items: []const IDBKey = EMPTY_KEYS[0..],
    pub owned_items: ([]IDBKey)? = null,

    pub static fn number(v: f64): IDBKey! {
        if (std.math.isNan(v)) {
            return IDBError.DataError;
        }
        const norm: f64 = if (v == 0.0) 0.0 else v;
        return IDBKey {
            kind: IDBKeyKind.Number,
            num: norm,
            bytes: "",
            owned_buf: null,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }

    pub static fn date(ms: f64): IDBKey! {
        if (std.math.isNan(ms)) {
            return IDBError.DataError;
        }
        const norm: f64 = if (ms == 0.0) 0.0 else ms;
        return IDBKey {
            kind: IDBKeyKind.Date,
            num: norm,
            bytes: "",
            owned_buf: null,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }

    pub static fn stringRef(s: []const u8): IDBKey {
        return IDBKey {
            kind: IDBKeyKind.String,
            num: 0.0,
            bytes: s,
            owned_buf: null,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }

    pub static fn fromString(alloc: std.mem.Allocator, s: []const u8): IDBKey! {
        const dup = unsafe { alloc.dupe(u8, s) } catch return IDBError.OutOfMemory;
        return IDBKey {
            kind: IDBKeyKind.String,
            num: 0.0,
            bytes: dup,
            owned_buf: dup,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }

    pub static fn binaryRef(b: []const u8): IDBKey {
        return IDBKey {
            kind: IDBKeyKind.Binary,
            num: 0.0,
            bytes: b,
            owned_buf: null,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }

    pub static fn fromBinary(alloc: std.mem.Allocator, b: []const u8): IDBKey! {
        const dup = unsafe { alloc.dupe(u8, b) } catch return IDBError.OutOfMemory;
        return IDBKey {
            kind: IDBKeyKind.Binary,
            num: 0.0,
            bytes: dup,
            owned_buf: dup,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }

    pub static fn arrayRef(elems: []const IDBKey): IDBKey! {
        let i: usize = 0;
        while (i < elems.len) : (i += 1) {
            elems[i].validate()?;
        }
        return IDBKey {
            kind: IDBKeyKind.Array,
            num: 0.0,
            bytes: "",
            owned_buf: null,
            items: elems,
            owned_items: null,
        };
    }

    pub static fn fromArray(alloc: std.mem.Allocator, elems: []const IDBKey): IDBKey! {
        if (elems.len == 0) {
            return IDBKey {
                kind: IDBKeyKind.Array,
                num: 0.0,
                bytes: "",
                owned_buf: null,
                items: EMPTY_KEYS[0..],
                owned_items: null,
            };
        }
        let cloned = unsafe { alloc.alloc(IDBKey, elems.len) } catch return IDBError.OutOfMemory;
        let initialized: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < initialized) : (j += 1) {
                cloned[j].deinit(alloc);
            }
            unsafe {
                alloc.free(cloned);
            }
        }
        let i: usize = 0;
        while (i < elems.len) : (i += 1) {
            cloned[i] = elems[i].clone(alloc)?;
            initialized += 1;
        }
        return IDBKey {
            kind: IDBKeyKind.Array,
            num: 0.0,
            bytes: "",
            owned_buf: null,
            items: cloned,
            owned_items: cloned,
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
        if (_.kind == IDBKeyKind.Binary) {
            return IDBKey.fromBinary(alloc, _.bytes);
        }
        return IDBKey.fromArray(alloc, _.items);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_buf) {
            unsafe {
                alloc.free(buf);
            }
            _.owned_buf = null;
            _.bytes = "";
        }
        if (arr := _.owned_items) {
            let i: usize = 0;
            while (i < arr.len) : (i += 1) {
                arr[i].deinit(alloc);
            }
            unsafe {
                alloc.free(arr);
            }
            _.owned_items = null;
            _.items = EMPTY_KEYS[0..];
        }
    }

    pub fn validate(): void! {
        if (_.kind == IDBKeyKind.Number || _.kind == IDBKeyKind.Date) {
            if (std.math.isNan(_.num)) {
                return IDBError.DataError;
            }
        } else if (_.kind == IDBKeyKind.Array) {
            let i: usize = 0;
            while (i < _.items.len) : (i += 1) {
                _.items[i].validate()?;
            }
        }
    }

    /// Canonical order-preserving binary encoding:
    ///   Number (0x10) < Date (0x20) < String (0x30) < Binary (0x40) < Array (0x50)
    /// - IEEE-754 f64 -> big-endian sortable u64 bits (8 bytes).
    /// - String & Binary -> 0x00 escaped as (0x00, 0x01), terminated by (0x00, 0x00).
    /// - Array -> 0x50, encoded elements..., 0x00 (KEY_TAG_ARRAY_END < all type tags).
    /// Matches W3C IndexedDB 3.0 total key order under SQLite BLOB memcmp for arbitrary nesting.
    pub fn encodeOrdered(alloc: std.mem.Allocator): ([]u8)! {
        _.validate()?;
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        encodeKeyInto(&buf, _.*)?;
        return buf.toOwnedSlice() catch return IDBError.OutOfMemory;
    }

    pub static fn decodeOrdered(alloc: std.mem.Allocator, encoded: []const u8): IDBKey! {
        if (encoded.len == 0) {
            return IDBError.DataError;
        }
        let pos: usize = 0;
        let key = decodeKeyAt(alloc, encoded, &pos)?;
        errdefer key.deinit(alloc);
        if (pos != encoded.len) {
            return IDBError.DataError;
        }
        return key;
    }

    /// Compare two keys according to W3C IndexedDB 3.0 spec:
    /// Number < Date < String < Binary < Array. Returns -1, 0, or 1.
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
        if (a.kind == IDBKeyKind.Array) {
            const min_len = if (a.items.len < b.items.len) a.items.len else b.items.len;
            let i: usize = 0;
            while (i < min_len) : (i += 1) {
                const c = IDBKey.compare(a.items[i], b.items[i]);
                if (c != 0) return c;
            }
            if (a.items.len < b.items.len) return -1;
            if (a.items.len > b.items.len) return 1;
            return 0;
        }
        return compareBytes(a.bytes, b.bytes);
    }

    pub fn equals(other: IDBKey): bool {
        return IDBKey.compare(_, other) == 0;
    }
}

fn encodeEscapedBytes(buf: *OwnedBytes, data: []const u8): void! {
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        if (data[i] == 0x00) {
            buf.appendByte(0x00) catch return IDBError.OutOfMemory;
            buf.appendByte(0x01) catch return IDBError.OutOfMemory;
        } else {
            buf.appendByte(data[i]) catch return IDBError.OutOfMemory;
        }
    }
    buf.appendByte(0x00) catch return IDBError.OutOfMemory;
    buf.appendByte(0x00) catch return IDBError.OutOfMemory;
}

fn decodeEscapedBytes(alloc: std.mem.Allocator, encoded: []const u8, pos: *usize): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    while (pos.* < encoded.len) {
        const b = encoded[pos.*];
        pos.* += 1;
        if (b == 0x00) {
            if (pos.* >= encoded.len) {
                return IDBError.DataError;
            }
            const next_b = encoded[pos.*];
            pos.* += 1;
            if (next_b == 0x00) {
                return out.toOwnedSlice() catch return IDBError.OutOfMemory;
            } else if (next_b == 0x01) {
                out.appendByte(0x00) catch return IDBError.OutOfMemory;
            } else {
                return IDBError.DataError;
            }
        } else {
            out.appendByte(b) catch return IDBError.OutOfMemory;
        }
    }
    return IDBError.DataError;
}

fn encodeKeyInto(buf: *OwnedBytes, key: IDBKey): void! {
    if (key.kind == IDBKeyKind.Number || key.kind == IDBKeyKind.Date) {
        const tag: u8 = if (key.kind == IDBKeyKind.Number) KEY_TAG_NUMBER else KEY_TAG_DATE;
        buf.appendByte(tag) catch return IDBError.OutOfMemory;
        const norm: f64 = if (key.num == 0.0) 0.0 else key.num;
        const raw_bits: u64 = @bitCast(norm);
        const sortable: u64 = if ((raw_bits & 0x8000_0000_0000_0000) != 0)
            ~raw_bits
        else
            (raw_bits ^ 0x8000_0000_0000_0000);
        let bytes8: [8]u8 = [
            @intCast((sortable >> 56) & 0xFF),
            @intCast((sortable >> 48) & 0xFF),
            @intCast((sortable >> 40) & 0xFF),
            @intCast((sortable >> 32) & 0xFF),
            @intCast((sortable >> 24) & 0xFF),
            @intCast((sortable >> 16) & 0xFF),
            @intCast((sortable >> 8) & 0xFF),
            @intCast(sortable & 0xFF),
        ];
        buf.appendSlice(bytes8[0..]) catch return IDBError.OutOfMemory;
        return;
    }
    if (key.kind == IDBKeyKind.String) {
        buf.appendByte(KEY_TAG_STRING) catch return IDBError.OutOfMemory;
        encodeEscapedBytes(buf, key.bytes)?;
        return;
    }
    if (key.kind == IDBKeyKind.Binary) {
        buf.appendByte(KEY_TAG_BINARY) catch return IDBError.OutOfMemory;
        encodeEscapedBytes(buf, key.bytes)?;
        return;
    }
    // Array
    buf.appendByte(KEY_TAG_ARRAY) catch return IDBError.OutOfMemory;
    let i: usize = 0;
    while (i < key.items.len) : (i += 1) {
        encodeKeyInto(buf, key.items[i])?;
    }
    buf.appendByte(KEY_TAG_ARRAY_END) catch return IDBError.OutOfMemory;
}

fn decodeKeyAt(alloc: std.mem.Allocator, encoded: []const u8, pos: *usize): IDBKey! {
    if (pos.* >= encoded.len) {
        return IDBError.DataError;
    }
    const tag = encoded[pos.*];
    pos.* += 1;
    if (tag == KEY_TAG_NUMBER || tag == KEY_TAG_DATE) {
        if (pos.* + 8 > encoded.len) {
            return IDBError.DataError;
        }
        const p = pos.*;
        const sortable: u64 = (@as(u64, encoded[p]) << 56) |
            (@as(u64, encoded[p + 1]) << 48) |
            (@as(u64, encoded[p + 2]) << 40) |
            (@as(u64, encoded[p + 3]) << 32) |
            (@as(u64, encoded[p + 4]) << 24) |
            (@as(u64, encoded[p + 5]) << 16) |
            (@as(u64, encoded[p + 6]) << 8) |
            @as(u64, encoded[p + 7]);
        pos.* += 8;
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
        const raw = decodeEscapedBytes(alloc, encoded, pos)?;
        return IDBKey {
            kind: IDBKeyKind.String,
            num: 0.0,
            bytes: raw,
            owned_buf: raw,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }
    if (tag == KEY_TAG_BINARY) {
        const raw = decodeEscapedBytes(alloc, encoded, pos)?;
        return IDBKey {
            kind: IDBKeyKind.Binary,
            num: 0.0,
            bytes: raw,
            owned_buf: raw,
            items: EMPTY_KEYS[0..],
            owned_items: null,
        };
    }
    if (tag == KEY_TAG_ARRAY) {
        let list = ManagedVec<IDBKey>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                list.items[i].deinit(alloc);
            }
            list.deinit();
        }
        while (pos.* < encoded.len) {
            if (encoded[pos.*] == KEY_TAG_ARRAY_END) {
                pos.* += 1;
                if (list.items.len == 0) {
                    list.deinit();
                    return IDBKey {
                        kind: IDBKeyKind.Array,
                        num: 0.0,
                        bytes: "",
                        owned_buf: null,
                        items: EMPTY_KEYS[0..],
                        owned_items: null,
                    };
                }
                const owned = unsafe { alloc.dupe(IDBKey, list.asSlice()) } catch return IDBError.OutOfMemory;
                list.deinit();
                return IDBKey {
                    kind: IDBKeyKind.Array,
                    num: 0.0,
                    bytes: "",
                    owned_buf: null,
                    items: owned,
                    owned_items: owned,
                };
            }
            let elem = decodeKeyAt(alloc, encoded, pos)?;
            errdefer elem.deinit(alloc);
            list.push(elem) catch return IDBError.OutOfMemory;
        }
        return IDBError.DataError;
    }
    return IDBError.DataError;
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

pub fn isUncloneablePayload(value: []const u8): bool {
    const sentinel = "__idb_uncloneable__";
    if (value.len >= sentinel.len && compareBytes(value[0..sentinel.len], sentinel) == 0) {
        return true;
    }
    const fn_sentinel = "[object Function]";
    if (value.len == fn_sentinel.len && compareBytes(value, fn_sentinel) == 0) {
        return true;
    }
    return false;
}

pub struct IDBRecord {
    pub key: IDBKey,
    pub primary_key: IDBKey,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        _.primary_key.deinit(alloc);
        if (_.value.len > 0) {
            unsafe {
                alloc.free(_.value);
            }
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
        unsafe {
            alloc.free(records);
        }
    }
}

pub fn freeKeys(alloc: std.mem.Allocator, keys: []IDBKey) {
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        keys[i].deinit(alloc);
    }
    if (keys.len > 0) {
        unsafe {
            alloc.free(keys);
        }
    }
}

pub fn isCompoundKeyPath(key_path: []const u8): bool {
    const s = skipWs(key_path, 0);
    return s < key_path.len && key_path[s] == '[';
}

/// Serialize a slice of sub-keyPaths (e.g. ["dept", "rank"]) into canonical JSON array string.
pub fn serializeKeyPaths(alloc: std.mem.Allocator, key_paths: []const []const u8): ([]u8)! {
    if (key_paths.len == 0) {
        return IDBError.DataError;
    }
    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();
    buf.appendByte('[') catch return IDBError.OutOfMemory;
    let i: usize = 0;
    while (i < key_paths.len) : (i += 1) {
        if (key_paths[i].len == 0) {
            return IDBError.DataError;
        }
        if (i > 0) {
            buf.appendByte(',') catch return IDBError.OutOfMemory;
        }
        buf.appendByte('"') catch return IDBError.OutOfMemory;
        buf.appendSlice(key_paths[i]) catch return IDBError.OutOfMemory;
        buf.appendByte('"') catch return IDBError.OutOfMemory;
    }
    buf.appendByte(']') catch return IDBError.OutOfMemory;
    return buf.toOwnedSlice() catch return IDBError.OutOfMemory;
}

// ============================================================================
// JSON keyPath Extractor (dotted paths, compound array keyPaths, multiEntry)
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

fn traverseDottedPath(json_bytes: []const u8, dotted_path: []const u8): ([]const u8)? {
    if (dotted_path.len == 0 || json_bytes.len == 0) return null;
    let cur = json_bytes;
    let seg_start: usize = 0;
    let p: usize = 0;
    while (p <= dotted_path.len) : (p += 1) {
        if (p == dotted_path.len || dotted_path[p] == '.') {
            const seg = dotted_path[seg_start..p];
            if (seg.len == 0) return null;
            if (next_slice := findObjectFieldSlice(cur, seg)) {
                cur = next_slice;
            } else {
                return null;
            }
            seg_start = p + 1;
        }
    }
    return cur;
}

fn parseJsonSliceAsKey(alloc: std.mem.Allocator, cur: []const u8): (IDBKey?)! {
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
        if (std.math.isNan(parsed)) return null;
        return IDBKey.number(parsed)?;
    }
    if (ch == '[') {
        let list = ManagedVec<IDBKey>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                list.items[i].deinit(alloc);
            }
            list.deinit();
        }
        let i = skipWs(cur, start + 1);
        if (i < cur.len && cur[i] == ']') {
            list.deinit();
            return IDBKey {
                kind: IDBKeyKind.Array,
                num: 0.0,
                bytes: "",
                owned_buf: null,
                items: EMPTY_KEYS[0..],
                owned_items: null,
            };
        }
        while (i < cur.len) {
            i = skipWs(cur, i);
            const val_end_opt = skipJsonValue(cur, i);
            if (val_end := val_end_opt) {
                const elem_slice = cur[i..val_end];
                const elem_key_opt = parseJsonSliceAsKey(alloc, elem_slice)?;
                if (ek := elem_key_opt) {
                    let elem_k = ek;
                    errdefer elem_k.deinit(alloc);
                    list.push(elem_k) catch return IDBError.OutOfMemory;
                } else {
                    // Per W3C spec: an array containing an invalid key is not a valid IDBKey.
                    let j: usize = 0;
                    while (j < list.items.len) : (j += 1) {
                        list.items[j].deinit(alloc);
                    }
                    list.deinit();
                    return null;
                }
                i = skipWs(cur, val_end);
                if (i < cur.len && cur[i] == ',') {
                    i += 1;
                    continue;
                }
                if (i < cur.len && cur[i] == ']') {
                    const owned = unsafe { alloc.dupe(IDBKey, list.asSlice()) } catch return IDBError.OutOfMemory;
                    list.deinit();
                    return IDBKey {
                        kind: IDBKeyKind.Array,
                        num: 0.0,
                        bytes: "",
                        owned_buf: null,
                        items: owned,
                        owned_items: owned,
                    };
                }
                break;
            }
            break;
        }
        let j: usize = 0;
        while (j < list.items.len) : (j += 1) {
            list.items[j].deinit(alloc);
        }
        list.deinit();
        return null;
    }
    return null;
}

/// Extract an IDBKey from a JSON byte payload along `key_path`.
/// Supports:
/// - Single dotted path: "id", "user.profile.id"
/// - Compound JSON array path: "[\"dept\",\"rank\"]" or "[\"user.dept\",\"meta.rank\"]"
pub fn extractKeyFromJson(alloc: std.mem.Allocator, json_bytes: []const u8, key_path: []const u8): (IDBKey?)! {
    if (key_path.len == 0 || json_bytes.len == 0) return null;
    if (isCompoundKeyPath(key_path)) {
        let i = skipWs(key_path, 0);
        if (i >= key_path.len || key_path[i] != '[') return null;
        i = skipWs(key_path, i + 1);

        let parts = ManagedVec<IDBKey>.init(alloc);
        errdefer {
            let j: usize = 0;
            while (j < parts.items.len) : (j += 1) {
                parts.items[j].deinit(alloc);
            }
            parts.deinit();
        }

        while (i < key_path.len) {
            i = skipWs(key_path, i);
            if (i >= key_path.len) break;
            if (key_path[i] == ']') {
                if (parts.items.len == 0) {
                    parts.deinit();
                    return null;
                }
                const owned = unsafe { alloc.dupe(IDBKey, parts.asSlice()) } catch return IDBError.OutOfMemory;
                parts.deinit();
                return IDBKey {
                    kind: IDBKeyKind.Array,
                    num: 0.0,
                    bytes: "",
                    owned_buf: null,
                    items: owned,
                    owned_items: owned,
                };
            }
            if (key_path[i] != '"') break;
            const end_str_opt = skipJsonString(key_path, i);
            if (end_str := end_str_opt) {
                const sub_path = key_path[i + 1..end_str - 1];
                const sub_slice_opt = traverseDottedPath(json_bytes, sub_path);
                if (sub_slice := sub_slice_opt) {
                    const sub_key_opt = parseJsonSliceAsKey(alloc, sub_slice)?;
                    if (sk := sub_key_opt) {
                        let sub_k = sk;
                        errdefer sub_k.deinit(alloc);
                        parts.push(sub_k) catch return IDBError.OutOfMemory;
                    } else {
                        let j: usize = 0;
                        while (j < parts.items.len) : (j += 1) {
                            parts.items[j].deinit(alloc);
                        }
                        parts.deinit();
                        return null;
                    }
                } else {
                    let j: usize = 0;
                    while (j < parts.items.len) : (j += 1) {
                        parts.items[j].deinit(alloc);
                    }
                    parts.deinit();
                    return null;
                }
                i = skipWs(key_path, end_str);
                if (i < key_path.len && key_path[i] == ',') {
                    i += 1;
                    continue;
                }
                if (i < key_path.len && key_path[i] == ']') {
                    const owned = unsafe { alloc.dupe(IDBKey, parts.asSlice()) } catch return IDBError.OutOfMemory;
                    parts.deinit();
                    return IDBKey {
                        kind: IDBKeyKind.Array,
                        num: 0.0,
                        bytes: "",
                        owned_buf: null,
                        items: owned,
                        owned_items: owned,
                    };
                }
                break;
            }
            break;
        }
        let j: usize = 0;
        while (j < parts.items.len) : (j += 1) {
            parts.items[j].deinit(alloc);
        }
        parts.deinit();
        return null;
    }

    const slice_opt = traverseDottedPath(json_bytes, key_path);
    if (slice := slice_opt) {
        return parseJsonSliceAsKey(alloc, slice);
    }
    return null;
}

/// Extract deduplicated IDBKeys for a `multiEntry: true` index.
/// If the value at `key_path` is a JSON array, each valid element becomes a separate key
/// (invalid elements skipped, duplicates within the same record deduplicated per W3C spec).
/// If the value is a scalar key, returns a 1-element slice.
pub fn extractMultiEntryKeysFromJson(alloc: std.mem.Allocator, json_bytes: []const u8, key_path: []const u8): ([]IDBKey)! {
    const empty_out = unsafe { alloc.alloc(IDBKey, 0) } catch return IDBError.OutOfMemory;
    if (key_path.len == 0 || json_bytes.len == 0 || isCompoundKeyPath(key_path)) {
        return empty_out;
    }
    const slice_opt = traverseDottedPath(json_bytes, key_path);
    if (slice := slice_opt) {
        const start = skipWs(slice, 0);
        if (start >= slice.len) return empty_out;
        if (slice[start] != '[') {
            const single_opt = parseJsonSliceAsKey(alloc, slice)?;
            if (sk := single_opt) {
                let single_k = sk;
                errdefer single_k.deinit(alloc);
                let out = unsafe { alloc.alloc(IDBKey, 1) } catch return IDBError.OutOfMemory;
                out[0] = single_k;
                return out;
            }
            return empty_out;
        }

        // JSON array: extract each valid element and deduplicate
        let list = ManagedVec<IDBKey>.init(alloc);
        errdefer {
            let j: usize = 0;
            while (j < list.items.len) : (j += 1) {
                list.items[j].deinit(alloc);
            }
            list.deinit();
        }
        let i = skipWs(slice, start + 1);
        if (i < slice.len && slice[i] == ']') {
            list.deinit();
            return empty_out;
        }
        while (i < slice.len) {
            i = skipWs(slice, i);
            const val_end_opt = skipJsonValue(slice, i);
            if (val_end := val_end_opt) {
                const elem_slice = slice[i..val_end];
                const elem_key_opt = parseJsonSliceAsKey(alloc, elem_slice)?;
                if (ek := elem_key_opt) {
                    let elem_k = ek;
                    // Check duplicate against already-collected keys
                    let is_dup = false;
                    let d: usize = 0;
                    while (d < list.items.len) : (d += 1) {
                        if (IDBKey.compare(list.items[d], elem_k) == 0) {
                            is_dup = true;
                            break;
                        }
                    }
                    if (is_dup) {
                        elem_k.deinit(alloc);
                    } else {
                        errdefer elem_k.deinit(alloc);
                        list.push(elem_k) catch return IDBError.OutOfMemory;
                    }
                }
                i = skipWs(slice, val_end);
                if (i < slice.len && slice[i] == ',') {
                    i += 1;
                    continue;
                }
                break;
            }
            break;
        }
        const owned = unsafe { alloc.dupe(IDBKey, list.asSlice()) } catch return IDBError.OutOfMemory;
        list.deinit();
        return owned;
    }
    return empty_out;
}
