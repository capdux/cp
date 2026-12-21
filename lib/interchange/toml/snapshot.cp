// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Compact binary snapshot codec for `TomlTable` / `TomlValue` (`CPTM` wire format with magic header, version, and FNV-1a checksum).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Datetime, Date, Time, Offset, OffsetKind } from "./datetime.cp";
import { TomlValue, TomlValueKind, TomlTable } from "./map.cp";

/// Compile-time feature gate for compact binary TOML snapshot caching.
const FEATURE_TOML_SNAPSHOT: bool = true;

/// 4-byte magic header identifying a CP TOML binary snapshot (`"CPTM"`).
pub const SNAPSHOT_MAGIC: [4]u8 = ['C', 'P', 'T', 'M'];

/// Current binary snapshot format version.
pub const SNAPSHOT_VERSION: u8 = 1;

/// Wire tag bytes for each `TomlValueKind`.
pub const WIRE_TAG_STRING: u8 = 1;
pub const WIRE_TAG_INT: u8 = 2;
pub const WIRE_TAG_FLOAT: u8 = 3;
pub const WIRE_TAG_BOOL: u8 = 4;
pub const WIRE_TAG_DATETIME: u8 = 5;
pub const WIRE_TAG_ARRAY: u8 = 6;
pub const WIRE_TAG_TABLE: u8 = 7;

/// Error kind returned by `decodeTomlSnapshot`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SnapshotErrorKind: u8 {
    /// Input buffer is shorter than header or truncated mid-payload.
    Truncated = 0,
    /// Magic bytes do not match `"CPTM"`.
    InvalidMagic = 1,
    /// Unsupported format version byte.
    UnsupportedVersion = 2,
    /// Trailing 64-bit FNV-1a checksum mismatch.
    ChecksumMismatch = 3,
    /// Unknown wire value tag encountered.
    InvalidTag = 4,
    /// Nesting depth exceeded safety limit.
    MaxDepthExceeded = 5,
}

/// Result wrapper for `decodeTomlSnapshot`.
pub struct SnapshotDecodeResult {
    pub is_ok: bool = false,
    pub table: TomlTable = TomlTable{},
    pub err_kind: SnapshotErrorKind = .Truncated,

    pub static fn ok(tbl: TomlTable): SnapshotDecodeResult {
        return SnapshotDecodeResult{ is_ok: true, table: tbl };
    }

    pub static fn err(k: SnapshotErrorKind): SnapshotDecodeResult {
        return SnapshotDecodeResult{ is_ok: false, err_kind: k };
    }
}

/// Encodes a `TomlTable` into a compact binary snapshot buffer with header and FNV-1a checksum.
@cfg(FEATURE_TOML_SNAPSHOT)
pub fn encodeTomlSnapshot(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let buf = OwnedBytes.init(allocator);
    errdefer buf.deinit();

    buf.appendSlice(SNAPSHOT_MAGIC[0..4]) catch return error.OutOfMemory;
    buf.appendByte(SNAPSHOT_VERSION) catch return error.OutOfMemory;
    try writeTableBin(allocator, table, &buf);

    let checksum = computeFnv1a64(buf.items);
    try writeU64Le(checksum, &buf);
    return buf.toOwnedSlice() catch return error.OutOfMemory;
}

/// Decodes and verifies a binary snapshot buffer produced by `encodeTomlSnapshot`.
@cfg(FEATURE_TOML_SNAPSHOT)
pub fn decodeTomlSnapshot(allocator: std.mem.Allocator, bytes: []const u8): !SnapshotDecodeResult {
    // Minimum size: 4 (magic) + 1 (version) + 4 (entry count) + 8 (checksum) = 17 bytes
    if (bytes.len < 17) {
        return SnapshotDecodeResult.err(.Truncated);
    }
    if (bytes[0] != 'C' or bytes[1] != 'P' or bytes[2] != 'T' or bytes[3] != 'M') {
        return SnapshotDecodeResult.err(.InvalidMagic);
    }
    if (bytes[4] != SNAPSHOT_VERSION) {
        return SnapshotDecodeResult.err(.UnsupportedVersion);
    }
    let payload_end = bytes.len - 8;
    let expected_sum = readU64Le(bytes, payload_end);
    let actual_sum = computeFnv1a64(bytes[0..payload_end]);
    if (expected_sum != actual_sum) {
        return SnapshotDecodeResult.err(.ChecksumMismatch);
    }

    let reader = SnapshotReader{
        allocator: allocator,
        data: bytes[0..payload_end],
        pos: 5,
        err_kind: null,
    };
    let tbl_opt = try reader.readTable(0);
    if (ek := reader.err_kind) {
        return SnapshotDecodeResult.err(ek);
    }
    if (tbl := tbl_opt) {
        return SnapshotDecodeResult.ok(tbl);
    }
    return SnapshotDecodeResult.err(.Truncated);
}

fn writeU32Le(v: u32, out: *OwnedBytes): !void {
    let b: [4]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
    out.appendSlice(b[0..4]) catch return error.OutOfMemory;
}

fn writeU64Le(v: u64, out: *OwnedBytes): !void {
    let b: [8]u8 = [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
        ((v >> 32) & 0xFF) as u8,
        ((v >> 40) & 0xFF) as u8,
        ((v >> 48) & 0xFF) as u8,
        ((v >> 56) & 0xFF) as u8,
    ];
    out.appendSlice(b[0..8]) catch return error.OutOfMemory;
}

fn readU32Le(data: []const u8, pos: usize): u32 {
    return (data[pos] as u32)
        | ((data[pos + 1] as u32) << 8)
        | ((data[pos + 2] as u32) << 16)
        | ((data[pos + 3] as u32) << 24);
}

fn readU64Le(data: []const u8, pos: usize): u64 {
    return (data[pos] as u64)
        | ((data[pos + 1] as u64) << 8)
        | ((data[pos + 2] as u64) << 16)
        | ((data[pos + 3] as u64) << 24)
        | ((data[pos + 4] as u64) << 32)
        | ((data[pos + 5] as u64) << 40)
        | ((data[pos + 6] as u64) << 48)
        | ((data[pos + 7] as u64) << 56);
}

fn writeBytesLp(s: []const u8, out: *OwnedBytes): !void {
    try writeU32Le(s.len as u32, out);
    out.appendSlice(s) catch return error.OutOfMemory;
}

fn writeTableBin(allocator: std.mem.Allocator, table: *const TomlTable, out: *OwnedBytes): !void {
    try writeU32Le(table.slots.items.len as u32, out);
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        try writeBytesLp(slot.key, out);
        try writeValueBin(allocator, &slot.value, out);
        i += 1;
    }
}

fn writeValueBin(allocator: std.mem.Allocator, val: *const TomlValue, out: *OwnedBytes): !void {
    switch (val.kind) {
        .String => {
            out.appendByte(WIRE_TAG_STRING) catch return error.OutOfMemory;
            try writeBytesLp(val.str_val, out);
        },
        .Integer => {
            out.appendByte(WIRE_TAG_INT) catch return error.OutOfMemory;
            let bits: u64 = @bitCast(val.int_val);
            try writeU64Le(bits, out);
        },
        .Float => {
            out.appendByte(WIRE_TAG_FLOAT) catch return error.OutOfMemory;
            let bits: u64 = @bitCast(val.float_val);
            try writeU64Le(bits, out);
        },
        .Boolean => {
            out.appendByte(WIRE_TAG_BOOL) catch return error.OutOfMemory;
            out.appendByte(if (val.bool_val) { 1 as u8 } else { 0 as u8 }) catch return error.OutOfMemory;
        },
        .Datetime => {
            out.appendByte(WIRE_TAG_DATETIME) catch return error.OutOfMemory;
            let dt_str = try val.datetime_val.toTomlString(allocator);
            defer {
                unsafe {
                    allocator.free(dt_str);
                }
            }
            try writeBytesLp(dt_str, out);
        },
        .Array => {
            out.appendByte(WIRE_TAG_ARRAY) catch return error.OutOfMemory;
            try writeU32Le(val.array_val.items.len as u32, out);
            let i: usize = 0;
            while (i < val.array_val.items.len) {
                try writeValueBin(allocator, &val.array_val.items[i], out);
                i += 1;
            }
        },
        .Table => {
            out.appendByte(WIRE_TAG_TABLE) catch return error.OutOfMemory;
            try writeTableBin(allocator, &val.table_val, out);
        },
    }
}

/// Internal binary reader state for `decodeTomlSnapshot`.
struct SnapshotReader {
    allocator: std.mem.Allocator,
    data: []const u8,
    pos: usize = 0,
    err_kind: SnapshotErrorKind? = null,

    fn readByte(*_): u8? {
        if (_.pos >= _.data.len) {
            _.err_kind = .Truncated;
            return null;
        }
        let b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    fn readU32(*_): u32? {
        if (_.pos + 4 > _.data.len) {
            _.err_kind = .Truncated;
            return null;
        }
        let v = readU32Le(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64? {
        if (_.pos + 8 > _.data.len) {
            _.err_kind = .Truncated;
            return null;
        }
        let v = readU64Le(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readStr(*_): !([]u8)? {
        if (len32 := _.readU32()) {
            let n = len32 as usize;
            if (_.pos + n > _.data.len) {
                _.err_kind = .Truncated;
                return null;
            }
            let dup = try unsafe { _.allocator.dupe(u8, _.data[_.pos.._.pos + n]) };
            _.pos += n;
            return dup;
        }
        return null;
    }

    fn readTable(*_, depth: usize): !TomlTable? {
        if (depth > 64) {
            _.err_kind = .MaxDepthExceeded;
            return null;
        }
        let count_opt = _.readU32();
        if (count32 := count_opt) {
            let count = count32 as usize;
            let tbl = try TomlTable.withCapacity(_.allocator, count);
            errdefer tbl.deinit(_.allocator);
            let i: usize = 0;
            while (i < count) {
                let k_opt = try _.readStr();
                if (k := k_opt) {
                    let v_opt = try _.readValue(depth + 1);
                    if (v := v_opt) {
                        * = try tbl.insert(_.allocator, k, v);
                    } else {
                        unsafe {
                            _.allocator.free(k);
                        }
                        tbl.deinit(_.allocator);
                        return null;
                    }
                } else {
                    tbl.deinit(_.allocator);
                    return null;
                }
                i += 1;
            }
            return tbl;
        }
        return null;
    }

    fn readValue(*_, depth: usize): !TomlValue? {
        if (depth > 64) {
            _.err_kind = .MaxDepthExceeded;
            return null;
        }
        let tag_opt = _.readByte();
        if (tag := tag_opt) {
            if (tag == WIRE_TAG_STRING) {
                if (s := try _.readStr()) {
                    return TomlValue.fromString(s);
                }
                return null;
            }
            if (tag == WIRE_TAG_INT) {
                if (bits := _.readU64()) {
                    let iv: i64 = @bitCast(bits);
                    return TomlValue.fromInt(iv);
                }
                return null;
            }
            if (tag == WIRE_TAG_FLOAT) {
                if (bits := _.readU64()) {
                    let fv: f64 = @bitCast(bits);
                    return TomlValue.fromFloat(fv);
                }
                return null;
            }
            if (tag == WIRE_TAG_BOOL) {
                if (b := _.readByte()) {
                    return TomlValue.fromBool(b != 0);
                }
                return null;
            }
            if (tag == WIRE_TAG_DATETIME) {
                if (s := try _.readStr()) {
                    defer {
                        unsafe {
                            _.allocator.free(s);
                        }
                    }
                    let res = Datetime.fromStr(s);
                    if (!res.is_ok) {
                        _.err_kind = .InvalidTag;
                        return null;
                    }
                    return TomlValue.fromDatetime(res.value);
                }
                return null;
            }
            if (tag == WIRE_TAG_ARRAY) {
                if (len32 := _.readU32()) {
                    let n = len32 as usize;
                    let arr = ManagedVec<TomlValue>.init(_.allocator);
                    errdefer arr.deinit();
                    let i: usize = 0;
                    while (i < n) {
                        if (el := try _.readValue(depth + 1)) {
                            arr.push(el) catch return error.OutOfMemory;
                        } else {
                            let j: usize = 0;
                            while (j < arr.items.len) {
                                arr.items[j].deinit(_.allocator);
                                j += 1;
                            }
                            arr.deinit();
                            return null;
                        }
                        i += 1;
                    }
                    return TomlValue.fromArray(arr);
                }
                return null;
            }
            if (tag == WIRE_TAG_TABLE) {
                if (sub := try _.readTable(depth + 1)) {
                    return TomlValue.fromTable(sub);
                }
                return null;
            }
            _.err_kind = .InvalidTag;
            return null;
        }
        return null;
    }
}

fn computeFnv1a64(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < bytes.len) {
        h = (h ^ (bytes[i] as u64)) *% 1099511628211;
        i += 1;
    }
    return h;
}
