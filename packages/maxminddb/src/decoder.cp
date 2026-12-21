// Binary data-section decoder and verifier for MaxMind DB v2 format,
// ported from maxminddb-rust (src/decoder.rs & src/decoder/verification.rs).

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { DataType, MapEntry, PathSegment, Value } from "./value.cp";

/// Maximum nested container or pointer indirection depth allowed during decoding.
pub const MAX_DECODE_DEPTH: usize = 512;

/// Maximum consecutive pointer hops before rejecting a pointer cycle.
pub const MAX_POINTER_DEPTH: usize = 32;

/// Tracks visited offsets and bounded work budget during database verification.
pub struct VerificationState {
    alloc: std.mem.Allocator,
    validated: std.AutoHashMapUnmanaged(usize, void),
    active: std.AutoHashMapUnmanaged(usize, void),
    pub work_remaining: usize,

    pub static fn init(alloc: std.mem.Allocator, section_size: usize): VerificationState {
        const budget = std.math.mul(usize, section_size, 8) catch std.math.maxInt(usize);
        return VerificationState {
            alloc: alloc,
            validated: .empty,
            active: .empty,
            work_remaining: @max(budget, 1024),
        };
    }

    pub fn deinit(*_) {
        _.validated.deinit(_.alloc);
        _.active.deinit(_.alloc);
    }

    pub fn charge(*_, amount: usize): MaxMindDbError!void {
        if (amount > _.work_remaining) {
            return MaxMindDbError.ResourceLimitExceeded;
        }
        _.work_remaining -= amount;
    }

    pub fn isValidated(offset: usize): bool {
        return _.validated.contains(offset);
    }

    pub fn enter(*_, offset: usize): MaxMindDbError!void {
        if (_.active.contains(offset)) {
            return MaxMindDbError.InvalidDatabase;
        }
        try _.active.put(_.alloc, offset, {});
    }

    pub fn leave(*_, offset: usize): MaxMindDbError!void {
        * = _.active.remove(offset);
        try _.validated.put(_.alloc, offset, {});
    }
}

/// Decoded control header (type tag + decoded size + payload start offset).
pub struct FieldHeader {
    pub data_type: DataType,
    pub size: usize,
    pub next_offset: usize,
}

/// Result of decoding a value alongside the offset immediately following it.
pub struct DecodedValue {
    pub value: Value,
    pub next_offset: usize,
}

/// Low-level MaxMind DB binary data-section decoder operating on a byte slice
/// starting at the beginning of the data section (or metadata section).
pub struct Decoder {
    buf: []const u8,
    pub pointer_base: usize,

    pub static fn init(buf: []const u8, pointer_base: usize): Decoder {
        return Decoder {
            buf: buf,
            pointer_base: pointer_base,
        };
    }

    pub fn sliceLen(): usize {
        return _.buf.len;
    }

    fn readByte(offset: usize): MaxMindDbError!u8 {
        if (offset >= _.buf.len) {
            return MaxMindDbError.InvalidDatabase;
        }
        return _.buf[offset];
    }

    fn readSlice(offset: usize, len: usize): MaxMindDbError![]const u8 {
        const end = std.math.add(usize, offset, len) catch return MaxMindDbError.InvalidDatabase;
        if (end > _.buf.len) {
            return MaxMindDbError.InvalidDatabase;
        }
        return _.buf[offset..end];
    }

    /// Decode a pointer value starting at `ctrl_offset` given its control byte.
    /// Returns the target offset within `_.buf` AND the offset after the pointer bytes.
    pub fn decodePointer(ctrl_byte: u8, after_ctrl: usize): MaxMindDbError!struct { target: usize, next_offset: usize } {
        const ptr_size: u8 = (ctrl_byte >> 3) & 0x03;
        const low3: usize = @as(usize, ctrl_byte & 0x07);

        if (ptr_size == 0) {
            const b1 = try _.readByte(after_ctrl);
            const raw = (low3 << 8) | @as(usize, b1);
            return .{ .target = _.pointer_base + raw, .next_offset = after_ctrl + 1 };
        } else if (ptr_size == 1) {
            const bytes = try _.readSlice(after_ctrl, 2);
            const raw = (low3 << 16) | (@as(usize, bytes[0]) << 8) | @as(usize, bytes[1]);
            return .{ .target = _.pointer_base + raw + 2048, .next_offset = after_ctrl + 2 };
        } else if (ptr_size == 2) {
            const bytes = try _.readSlice(after_ctrl, 3);
            const raw = (low3 << 24) |
                (@as(usize, bytes[0]) << 16) |
                (@as(usize, bytes[1]) << 8) |
                @as(usize, bytes[2]);
            return .{ .target = _.pointer_base + raw + 526336, .next_offset = after_ctrl + 3 };
        } else {
            const bytes = try _.readSlice(after_ctrl, 4);
            const raw: u32 = (@as(u32, bytes[0]) << 24) |
                (@as(u32, bytes[1]) << 16) |
                (@as(u32, bytes[2]) << 8) |
                @as(u32, bytes[3]);
            return .{ .target = _.pointer_base + @as(usize, raw), .next_offset = after_ctrl + 4 };
        }
    }

    /// Parse the control byte, optional extended type byte, and variable-length
    /// size field at `offset`. Does NOT dereference pointers.
    pub fn readHeader(offset: usize): MaxMindDbError!FieldHeader {
        const ctrl = try _.readByte(offset);
        let pos = offset + 1;
        let type_num: u8 = ctrl >> 5;

        if (type_num == 1) {
            // Pointer: size bits encode pointer size mode, handled by decodePointer
            return FieldHeader {
                data_type: .pointer,
                size: @as(usize, ctrl),
                next_offset: pos,
            };
        }

        if (type_num == 0) {
            const ext = try _.readByte(pos);
            pos += 1;
            const resolved: u16 = @as(u16, ext) + 7;
            if (resolved > 15) {
                return MaxMindDbError.InvalidDatabase;
            }
            type_num = @intCast(resolved);
        }

        const dtype = try DataType.fromByte(type_num);
        const raw_size: u8 = ctrl & 0x1f;
        let size: usize = 0;

        if (raw_size < 29) {
            size = @as(usize, raw_size);
        } else if (raw_size == 29) {
            const b = try _.readByte(pos);
            pos += 1;
            size = 29 + @as(usize, b);
        } else if (raw_size == 30) {
            const bytes = try _.readSlice(pos, 2);
            pos += 2;
            size = 285 + ((@as(usize, bytes[0]) << 8) | @as(usize, bytes[1]));
        } else {
            const bytes = try _.readSlice(pos, 3);
            pos += 3;
            size = 65821 +
                ((@as(usize, bytes[0]) << 16) |
                (@as(usize, bytes[1]) << 8) |
                @as(usize, bytes[2]));
        }

        return FieldHeader {
            data_type: dtype,
            size: size,
            next_offset: pos,
        };
    }

    /// Decode any MaxMind DB value at `offset`, automatically resolving pointers.
    pub fn decodeValue(alloc: std.mem.Allocator, offset: usize): MaxMindDbError!DecodedValue {
        return try _.decodeValueDepth(alloc, offset, 0, 0);
    }

    fn decodeValueDepth(
        alloc: std.mem.Allocator,
        offset: usize,
        depth: usize,
        ptr_depth: usize,
    ): MaxMindDbError!DecodedValue {
        if (depth > MAX_DECODE_DEPTH or ptr_depth > MAX_POINTER_DEPTH) {
            return MaxMindDbError.ResourceLimitExceeded;
        }
        const hdr = try _.readHeader(offset);
        if (hdr.data_type == .pointer) {
            const ctrl_byte: u8 = @intCast(hdr.size);
            const ptr = try _.decodePointer(ctrl_byte, hdr.next_offset);
            const resolved = try _.decodeValueDepth(alloc, ptr.target, depth, ptr_depth + 1);
            return DecodedValue {
                value: resolved.value,
                next_offset: ptr.next_offset,
            };
        }

        const pos = hdr.next_offset;
        const size = hdr.size;

        return switch (hdr.data_type) {
            .utf8_string => {
                const bytes = try _.readSlice(pos, size);
                if (!std.unicode.utf8ValidateSlice(bytes)) {
                    return MaxMindDbError.DecodingError;
                }
                return DecodedValue {
                    value: Value { .utf8_string = bytes },
                    next_offset: pos + size,
                };
            },
            .bytes => {
                const bytes = try _.readSlice(pos, size);
                return DecodedValue {
                    value: Value { .bytes = bytes },
                    next_offset: pos + size,
                };
            },
            .double => {
                if (size != 8) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, 8);
                const bits = readBeU64(bytes);
                return DecodedValue {
                    value: Value { .double = @bitCast(bits) },
                    next_offset: pos + 8,
                };
            },
            .float => {
                if (size != 4) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, 4);
                const bits = readBeU32(bytes);
                return DecodedValue {
                    value: Value { .float = @bitCast(bits) },
                    next_offset: pos + 4,
                };
            },
            .uint16 => {
                if (size > 2) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, size);
                return DecodedValue {
                    value: Value { .uint16 = @intCast(readBeU64Var(bytes)) },
                    next_offset: pos + size,
                };
            },
            .uint32 => {
                if (size > 4) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, size);
                return DecodedValue {
                    value: Value { .uint32 = @intCast(readBeU64Var(bytes)) },
                    next_offset: pos + size,
                };
            },
            .int32 => {
                if (size > 4) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, size);
                const raw: u32 = @intCast(readBeU64Var(bytes));
                return DecodedValue {
                    value: Value { .int32 = @bitCast(raw) },
                    next_offset: pos + size,
                };
            },
            .uint64 => {
                if (size > 8) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, size);
                return DecodedValue {
                    value: Value { .uint64 = readBeU64Var(bytes) },
                    next_offset: pos + size,
                };
            },
            .uint128 => {
                if (size > 16) return MaxMindDbError.InvalidDatabase;
                const bytes = try _.readSlice(pos, size);
                return DecodedValue {
                    value: Value { .uint128 = readBeU128Var(bytes) },
                    next_offset: pos + size,
                };
            },
            .boolean => {
                if (size > 1) return MaxMindDbError.InvalidDatabase;
                return DecodedValue {
                    value: Value { .boolean = size != 0 },
                    next_offset: pos,
                };
            },
            .array => {
                let items = try unsafe { alloc.alloc(Value, size) };
                let decoded_count: usize = 0;
                errdefer {
                    for (k of 0..decoded_count) {
                        items[k].deinit(alloc);
                    }
                    unsafe { alloc.free(items); }
                }
                let cur = pos;
                for (i of 0..size) {
                    const elem = try _.decodeValueDepth(alloc, cur, depth + 1, 0);
                    items[i] = elem.value;
                    decoded_count += 1;
                    cur = elem.next_offset;
                }
                return DecodedValue {
                    value: Value { .array = items },
                    next_offset: cur,
                };
            },
            .map => {
                let entries = try unsafe { alloc.alloc(MapEntry, size) };
                let decoded_count: usize = 0;
                errdefer {
                    for (k of 0..decoded_count) {
                        entries[k].value.deinit(alloc);
                    }
                    unsafe { alloc.free(entries); }
                }
                let cur = pos;
                for (i of 0..size) {
                    const key_dec = try _.decodeStringKey(cur, 0);
                    const val_dec = try _.decodeValueDepth(alloc, key_dec.next_offset, depth + 1, 0);
                    entries[i] = MapEntry {
                        key: key_dec.key,
                        value: val_dec.value,
                    };
                    decoded_count += 1;
                    cur = val_dec.next_offset;
                }
                return DecodedValue {
                    value: Value { .map = entries },
                    next_offset: cur,
                };
            },
            .extended, .pointer, .data_cache_container, .end_marker => MaxMindDbError.InvalidDatabase,
        };
    }

    /// Decode a UTF-8 map key (resolving pointers if the key is pointer-compressed).
    fn decodeStringKey(offset: usize, ptr_depth: usize): MaxMindDbError!struct { key: []const u8, next_offset: usize } {
        if (ptr_depth > MAX_POINTER_DEPTH) {
            return MaxMindDbError.ResourceLimitExceeded;
        }
        const hdr = try _.readHeader(offset);
        if (hdr.data_type == .pointer) {
            const ptr = try _.decodePointer(@intCast(hdr.size), hdr.next_offset);
            const target = try _.decodeStringKey(ptr.target, ptr_depth + 1);
            return .{ .key = target.key, .next_offset = ptr.next_offset };
        }
        if (hdr.data_type != .utf8_string) {
            return MaxMindDbError.DecodingError;
        }
        const bytes = try _.readSlice(hdr.next_offset, hdr.size);
        if (!std.unicode.utf8ValidateSlice(bytes)) {
            return MaxMindDbError.DecodingError;
        }
        return .{ .key = bytes, .next_offset = hdr.next_offset + hdr.size };
    }

    /// Skip over one encoded value at `offset` without allocating, returning the
    /// offset immediately after it.
    pub fn skipValue(offset: usize, depth: usize): MaxMindDbError!usize {
        if (depth > MAX_DECODE_DEPTH) {
            return MaxMindDbError.ResourceLimitExceeded;
        }
        const hdr = try _.readHeader(offset);
        if (hdr.data_type == .pointer) {
            const ptr = try _.decodePointer(@intCast(hdr.size), hdr.next_offset);
            return ptr.next_offset;
        }
        const pos = hdr.next_offset;
        const size = hdr.size;
        return switch (hdr.data_type) {
            .utf8_string, .bytes, .uint16, .uint32, .int32, .uint64, .uint128 => {
                * = try _.readSlice(pos, size);
                return pos + size;
            },
            .double => {
                if (size != 8) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, 8);
                return pos + 8;
            },
            .float => {
                if (size != 4) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, 4);
                return pos + 4;
            },
            .boolean => {
                if (size > 1) return MaxMindDbError.InvalidDatabase;
                return pos;
            },
            .array => {
                let cur = pos;
                for (i of 0..size) {
                    * = i;
                    cur = try _.skipValue(cur, depth + 1);
                }
                return cur;
            },
            .map => {
                let cur = pos;
                for (i of 0..size) {
                    * = i;
                    cur = try _.skipValue(cur, depth + 1);
                    cur = try _.skipValue(cur, depth + 1);
                }
                return cur;
            },
            .extended, .pointer, .data_cache_container, .end_marker => MaxMindDbError.InvalidDatabase,
        };
    }

    /// Decode only the value at `path` inside the nested map/array at `offset`,
    /// skipping sibling fields without allocating them.
    pub fn decodePath(alloc: std.mem.Allocator, offset: usize, path: []const PathSegment): MaxMindDbError!(Value?) {
        let cur_offset = offset;
        for (seg_idx of 0..path.len) {
            // Follow pointers to reach the actual container
            let hops: usize = 0;
            while (true) {
                if (hops > MAX_POINTER_DEPTH) return MaxMindDbError.ResourceLimitExceeded;
                const hdr = try _.readHeader(cur_offset);
                if (hdr.data_type == .pointer) {
                    const ptr = try _.decodePointer(@intCast(hdr.size), hdr.next_offset);
                    cur_offset = ptr.target;
                    hops += 1;
                    continue;
                }
                switch (path[seg_idx]) {
                    .key => |want_key| {
                        if (hdr.data_type != .map) return null;
                        let pos = hdr.next_offset;
                        let found = false;
                        for (i of 0..hdr.size) {
                            * = i;
                            const k = try _.decodeStringKey(pos, 0);
                            if (std.mem.eql(u8, k.key, want_key)) {
                                cur_offset = k.next_offset;
                                found = true;
                                break;
                            }
                            pos = try _.skipValue(k.next_offset, 0);
                        }
                        if (!found) return null;
                    },
                    .index => |want_idx| {
                        if (hdr.data_type != .array) return null;
                        if (want_idx >= hdr.size) return null;
                        let pos = hdr.next_offset;
                        for (i of 0..want_idx) {
                            * = i;
                            pos = try _.skipValue(pos, 0);
                        }
                        cur_offset = pos;
                    },
                }
                break;
            }
        }
        const decoded = try _.decodeValue(alloc, cur_offset);
        return decoded.value;
    }

    /// Verify a value at `offset` (including pointer targets and nested containers)
    /// using bounded work accounting and cycle detection.
    pub fn verifyValue(offset: usize, state: *VerificationState): MaxMindDbError!usize {
        return try _.verifyValueDepth(offset, state, 0, 0);
    }

    fn verifyValueDepth(
        offset: usize,
        state: *VerificationState,
        depth: usize,
        ptr_depth: usize,
    ): MaxMindDbError!usize {
        if (depth > MAX_DECODE_DEPTH or ptr_depth > MAX_POINTER_DEPTH) {
            return MaxMindDbError.ResourceLimitExceeded;
        }
        try state.charge(1);
        const hdr = try _.readHeader(offset);
        if (hdr.data_type == .pointer) {
            const ptr = try _.decodePointer(@intCast(hdr.size), hdr.next_offset);
            if (!state.isValidated(ptr.target)) {
                try state.enter(ptr.target);
                * = try _.verifyValueDepth(ptr.target, state, depth, ptr_depth + 1);
                try state.leave(ptr.target);
            }
            return ptr.next_offset;
        }

        const pos = hdr.next_offset;
        const size = hdr.size;
        return switch (hdr.data_type) {
            .utf8_string => {
                const bytes = try _.readSlice(pos, size);
                try state.charge(size);
                if (!std.unicode.utf8ValidateSlice(bytes)) {
                    return MaxMindDbError.DecodingError;
                }
                return pos + size;
            },
            .bytes => {
                * = try _.readSlice(pos, size);
                try state.charge(size);
                return pos + size;
            },
            .double => {
                if (size != 8) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, 8);
                return pos + 8;
            },
            .float => {
                if (size != 4) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, 4);
                return pos + 4;
            },
            .uint16 => {
                if (size > 2) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, size);
                return pos + size;
            },
            .uint32, .int32 => {
                if (size > 4) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, size);
                return pos + size;
            },
            .uint64 => {
                if (size > 8) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, size);
                return pos + size;
            },
            .uint128 => {
                if (size > 16) return MaxMindDbError.InvalidDatabase;
                * = try _.readSlice(pos, size);
                return pos + size;
            },
            .boolean => {
                if (size > 1) return MaxMindDbError.InvalidDatabase;
                return pos;
            },
            .array => {
                let cur = pos;
                for (i of 0..size) {
                    * = i;
                    cur = try _.verifyValueDepth(cur, state, depth + 1, 0);
                }
                return cur;
            },
            .map => {
                let cur = pos;
                for (i of 0..size) {
                    * = i;
                    const key_dec = try _.decodeStringKey(cur, 0);
                    try state.charge(key_dec.key.len + 1);
                    cur = try _.verifyValueDepth(key_dec.next_offset, state, depth + 1, 0);
                }
                return cur;
            },
            .extended, .pointer, .data_cache_container, .end_marker => MaxMindDbError.InvalidDatabase,
        };
    }
}

fn readBeU32(bytes: []const u8): u32 {
    return (@as(u32, bytes[0]) << 24) |
        (@as(u32, bytes[1]) << 16) |
        (@as(u32, bytes[2]) << 8) |
        @as(u32, bytes[3]);
}

fn readBeU64(bytes: []const u8): u64 {
    let acc: u64 = 0;
    for (i of 0..8) {
        acc = (acc << 8) | @as(u64, bytes[i]);
    }
    return acc;
}

fn readBeU64Var(bytes: []const u8): u64 {
    let acc: u64 = 0;
    for (i of 0..bytes.len) {
        acc = (acc << 8) | @as(u64, bytes[i]);
    }
    return acc;
}

fn readBeU128Var(bytes: []const u8): u128 {
    let acc: u128 = 0;
    for (i of 0..bytes.len) {
        acc = (acc << 8) | @as(u128, bytes[i]);
    }
    return acc;
}
