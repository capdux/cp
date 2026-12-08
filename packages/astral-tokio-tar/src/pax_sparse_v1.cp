// PAX 1.0 GNU sparse format (`GNU.sparse.major=1, minor=0`) encoder/decoder and zero-hole detector.
const std = @import("std");
import { paddingForSize } from "./header_codec.cp";
import { SparseExtent, SparseMap } from "./sparse.cp";

/// Minimum contiguous zero-byte run length treated as a sparse hole when scanning raw data.
pub const DEFAULT_SPARSE_HOLE_MIN: usize = 512;

/// Scans `data` for contiguous runs of zero bytes of length >= `min_hole_size` and constructs
/// a `SparseMap` describing only the non-hole extents.
pub fn detectSparseExtents(
    allocator: std.mem.Allocator,
    data: []const u8,
    min_hole_size: usize,
): !SparseMap {
    const hole_min = @max(@as(usize, 1), min_hole_size);
    let map = SparseMap.init(allocator, @intCast(data.len));
    errdefer map.deinit();

    let pos: usize = 0;
    let ext_start: usize? = null;

    while (pos < data.len) {
        if (data[pos] == 0) {
            let z_end = pos + 1;
            while (z_end < data.len and data[z_end] == 0) {
                z_end += 1;
            }
            const zero_len = z_end - pos;
            if (zero_len >= hole_min) {
                if (start := ext_start) {
                    map.addExtent(@intCast(start), @intCast(pos - start))?;
                    ext_start = null;
                }
            } else {
                if (ext_start == null) {
                    ext_start = pos;
                }
            }
            pos = z_end;
        } else {
            if (ext_start == null) {
                ext_start = pos;
            }
            pos += 1;
        }
    }

    if (start := ext_start) {
        map.addExtent(@intCast(start), @intCast(data.len - start))?;
    }

    return map;
}

/// Packs `raw_data` into contiguous non-hole bytes according to `map`.
pub fn packSparseData(
    allocator: std.mem.Allocator,
    raw_data: []const u8,
    map: *const SparseMap,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    for (ext in map.extents.items) {
        const off: usize = @intCast(ext.offset);
        const len: usize = @intCast(ext.numbytes);
        if (off + len > raw_data.len) return error.SparseMapMalformed;
        out.appendSlice(allocator, raw_data[off .. off + len])?;
    }
    return out.toOwnedSlice(allocator);
}

/// Encodes a PAX 1.0 sparse map header block (`<count>\n<off0>\n<len0>\n...` zero-padded to 512 bytes)
/// followed immediately by the packed non-hole data bytes.
pub fn encodePaxSparseV1(
    allocator: std.mem.Allocator,
    map: *const SparseMap,
    packed_data: []const u8,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let num_buf: [32]u8 = undefined;
    const count_str = std.fmt.bufPrint(&num_buf, "{d}\n", .{map.extents.items.len})?;
    out.appendSlice(allocator, count_str)?;

    for (ext in map.extents.items) {
        const off_str = std.fmt.bufPrint(&num_buf, "{d}\n", .{ext.offset})?;
        out.appendSlice(allocator, off_str)?;
        const len_str = std.fmt.bufPrint(&num_buf, "{d}\n", .{ext.numbytes})?;
        out.appendSlice(allocator, len_str)?;
    }

    const pad = paddingForSize(@intCast(out.items.len));
    let p: usize = 0;
    while (p < pad) {
        out.append(allocator, 0)?;
        p += 1;
    }

    out.appendSlice(allocator, packed_data)?;
    return out.toOwnedSlice(allocator);
}

/// Result of decoding a PAX 1.0 sparse payload.
pub const DecodedPaxSparseV1 = struct {
    map: SparseMap,
    data_offset: usize,
};

/// Decodes a PAX 1.0 sparse payload header, returning the parsed `SparseMap` and the
/// 512-byte-aligned offset where packed data begins.
pub fn decodePaxSparseV1(
    allocator: std.mem.Allocator,
    payload: []const u8,
    real_size: u64,
): !DecodedPaxSparseV1 {
    let map = SparseMap.init(allocator, real_size);
    errdefer map.deinit();

    let cursor: usize = 0;
    const count_nl = std.mem.indexOfScalarPos(u8, payload, cursor, '\n') orelse return error.SparseMapMalformed;
    const count = std.fmt.parseInt(usize, payload[cursor..count_nl], 10) catch return error.SparseMapMalformed;
    cursor = count_nl + 1;

    let i: usize = 0;
    while (i < count) {
        const off_nl = std.mem.indexOfScalarPos(u8, payload, cursor, '\n') orelse return error.SparseMapMalformed;
        const off = std.fmt.parseInt(u64, payload[cursor..off_nl], 10) catch return error.SparseMapMalformed;
        cursor = off_nl + 1;

        const len_nl = std.mem.indexOfScalarPos(u8, payload, cursor, '\n') orelse return error.SparseMapMalformed;
        const num = std.fmt.parseInt(u64, payload[cursor..len_nl], 10) catch return error.SparseMapMalformed;
        cursor = len_nl + 1;

        map.addExtent(off, num)?;
        i += 1;
    }

    const data_offset = cursor + paddingForSize(@intCast(cursor));
    if (data_offset > payload.len) return error.SparseMapMalformed;

    return DecodedPaxSparseV1 {
        map: map,
        data_offset: data_offset,
    };
}

/// Computes the compression ratio of a sparse representation (`packed / real_size`).
pub fn sparseStorageRatio(map: *const SparseMap): f64 {
    if (map.real_size == 0) return 1.0;
    return @as(f64, @floatFromInt(map.totalPackedBytes())) / @as(f64, @floatFromInt(map.real_size));
}
