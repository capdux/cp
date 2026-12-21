// Minimal in-memory SFNT / OpenType binary font builder (`SfntBuilder`) for
// assembling valid TrueType/OpenType containers with sorted table directories,
// 4-byte alignment, and OpenType table checksums.

const std = @import("std");
import { Tag, TT_SFNT_VERSION, CFF_SFNT_VERSION } from "../../font-types/src/index.cp";

// ============================================================================
// SfntTableEntry & SfntBuilder
// ============================================================================

/// A single raw table payload registered in `SfntBuilder`.
pub struct SfntTableEntry {
    tag: Tag,
    data: []const u8,
}

/// Computes the standard OpenType 32-bit big-endian table checksum.
pub fn computeTableChecksum(bytes: []const u8): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i + 4 <= bytes.len) : (i += 4) {
        sum +%= std.mem.readInt(u32, bytes[i .. i + 4][0..4], .big);
    }
    if (i < bytes.len) {
        let tail: [4]u8 = std.mem.zeroes([4]u8);
        let k: usize = 0;
        while (i + k < bytes.len) : (k += 1) {
            tail[k] = bytes[i + k];
        }
        sum +%= std.mem.readInt(u32, &tail, .big);
    }
    return sum;
}

/// Helper for assembling valid SFNT binary font buffers from raw table slices.
pub struct SfntBuilder {
    allocator: std.mem.Allocator,
    sfntVersion: u32,
    tables: std.ArrayListUnmanaged(SfntTableEntry),

    pub static fn initTrueType(allocator: std.mem.Allocator): SfntBuilder {
        return SfntBuilder {
            .allocator = allocator,
            .sfntVersion = TT_SFNT_VERSION,
            .tables = std.ArrayListUnmanaged(SfntTableEntry).empty,
        };
    }

    pub static fn initOpenTypeCff(allocator: std.mem.Allocator): SfntBuilder {
        return SfntBuilder {
            .allocator = allocator,
            .sfntVersion = CFF_SFNT_VERSION,
            .tables = std.ArrayListUnmanaged(SfntTableEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.tables.deinit(_.allocator);
    }

    /// Adds or replaces a table with 4-byte `tag` and `data` bytes.
    pub fn addTable(*_, tag: Tag, data: []const u8): void! {
        let i: usize = 0;
        while (i < _.tables.items.len) : (i += 1) {
            if (_.tables.items[i].tag.eql(tag)) {
                _.tables.items[i].data = data;
                return;
            }
        }
        try _.tables.append(_.allocator, SfntTableEntry { .tag = tag, .data = data });
    }

    /// Serializes the SFNT offset table, sorted table directory, and 4-byte
    /// padded table payloads into a newly allocated byte slice.
    pub fn build(*_): ([]u8)! {
        const n = _.tables.items.len;
        // Sort tables ascending by Tag raw u32 value (required by OpenType spec)
        let a: usize = 1;
        while (a < n) : (a += 1) {
            const key = _.tables.items[a];
            let b = a;
            while (b > 0 and _.tables.items[b - 1].tag.toU32() > key.tag.toU32()) {
                _.tables.items[b] = _.tables.items[b - 1];
                b -= 1;
            }
            _.tables.items[b] = key;
        }

        const headerLen: usize = @as(usize, 12) + n * @as(usize, 16);
        let totalLen = headerLen;
        for (t of _.tables.items) {
            totalLen += (t.data.len + 3) & ~@as(usize, 3);
        }

        let out = try unsafe { _.allocator.alloc(u8, totalLen) };
        @memset(out, 0);

        // Compute searchRange, entrySelector, rangeShift
        let maxPow2: u16 = 1;
        let selector: u16 = 0;
        while (@as(usize, maxPow2) * 2 <= n) {
            maxPow2 *= 2;
            selector += 1;
        }
        const searchRange: u16 = if (n == 0) 0 else maxPow2 * 16;
        const rangeShift: u16 = if (n == 0) 0 else @as(u16, @intCast(n)) * 16 - searchRange;

        std.mem.writeInt(u32, out[0..4], _.sfntVersion, .big);
        std.mem.writeInt(u16, out[4..6], @intCast(n), .big);
        std.mem.writeInt(u16, out[6..8], searchRange, .big);
        std.mem.writeInt(u16, out[8..10], selector, .big);
        std.mem.writeInt(u16, out[10..12], rangeShift, .big);

        let curOffset = headerLen;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const t = _.tables.items[i];
            const recOff = 12 + i * 16;
            const csum = computeTableChecksum(t.data);
            std.mem.writeInt(u32, out[recOff .. recOff + 4][0..4], t.tag.toU32(), .big);
            std.mem.writeInt(u32, out[recOff + 4 .. recOff + 8][0..4], csum, .big);
            std.mem.writeInt(u32, out[recOff + 8 .. recOff + 12][0..4], @intCast(curOffset), .big);
            std.mem.writeInt(u32, out[recOff + 12 .. recOff + 16][0..4], @intCast(t.data.len), .big);
            @memcpy(out[curOffset .. curOffset + t.data.len], t.data);
            curOffset += (t.data.len + 3) & ~@as(usize, 3);
        }

        return out;
    }
}
