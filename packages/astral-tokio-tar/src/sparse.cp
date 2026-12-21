// GNU oldgnu & PAX sparse file extent maps and expansion/compaction utilities.
const std = @import("std");
import { Header, GnuExtSparseHeader } from "./header.cp";

/// A single non-zero data extent in a sparse TAR file.
pub const SparseExtent = struct {
    /// Logical byte offset in the expanded file.
    offset: u64,
    /// Number of data bytes stored in the archive for this extent.
    numbytes: u64,

    pub fn endOffset(): u64 {
        return _.offset + _.numbytes;
    }
};

/// Collection of sparse extents plus logical `real_size`.
pub const SparseMap = struct {
    allocator: std.mem.Allocator,
    extents: std.ArrayListUnmanaged(SparseExtent),
    real_size: u64,

    pub static fn init(allocator: std.mem.Allocator, real_size: u64): SparseMap {
        return SparseMap {
            allocator: allocator,
            extents: std.ArrayListUnmanaged(SparseExtent).empty,
            real_size: real_size,
        };
    }

    pub fn deinit(*_) {
        _.extents.deinit(_.allocator);
    }

    pub fn addExtent(*_, offset: u64, numbytes: u64): !void {
        if (numbytes == 0) return;
        _.extents.append(_.allocator, SparseExtent {
            offset: offset,
            numbytes: numbytes,
        })?;
    }

    /// Returns total packed payload bytes stored in the TAR stream across all extents.
    pub fn totalPackedBytes(): u64 {
        let sum: u64 = 0;
        for (e in _.extents.items) {
            sum += e.numbytes;
        }
        return sum;
    }

    /// Expands `packed_data` into a full zero-filled buffer of `real_size` bytes.
    pub fn expand(allocator: std.mem.Allocator, packed_data: []const u8): ![]u8 {
        const real_usize: usize = @intCast(_.real_size);
        let out = unsafe { allocator.alloc(u8, real_usize) }?;
        errdefer { unsafe { allocator.free(out); } }
        @memset(out, 0);

        let src_pos: usize = 0;
        for (ext in _.extents.items) {
            const dst_off: usize = @intCast(ext.offset);
            const len: usize = @intCast(ext.numbytes);
            if (src_pos + len > packed_data.len) return error.SparseMapMalformed;
            if (dst_off + len > out.len) return error.SparseMapMalformed;
            @memcpy(out[dst_off .. dst_off + len], packed_data[src_pos .. src_pos + len]);
            src_pos += len;
        }
        return out;
    }
};

/// Parses a PAX `GNU.sparse.map` comma-separated string (`"off0,len0,off1,len1,..."`).
pub fn parsePaxSparseMap(
    allocator: std.mem.Allocator,
    map_str: []const u8,
    real_size: u64,
): !SparseMap {
    let map = SparseMap.init(allocator, real_size);
    errdefer map.deinit();

    if (map_str.len == 0) return map;
    let it = std.mem.splitScalar(u8, map_str, ',');
    while (off_tok := it.next()) {
        const len_tok = it.next() orelse return error.SparseMapMalformed;
        const off = std.fmt.parseInt(u64, off_tok, 10) catch return error.SparseMapMalformed;
        const num = std.fmt.parseInt(u64, len_tok, 10) catch return error.SparseMapMalformed;
        map.addExtent(off, num)?;
    }
    return map;
}

/// Parses inline GNU sparse headers from a `GNUSparse` `Header` plus any trailing
/// `GnuExtSparseHeader` blocks from `archive_data[pos..]`, returning the map and bytes consumed.
pub const ParsedGnuSparse = struct {
    map: SparseMap,
    ext_bytes_consumed: usize,
};

pub fn parseGnuSparseFromArchive(
    allocator: std.mem.Allocator,
    header: *const Header,
    archive_data: []const u8,
    pos: usize,
): !ParsedGnuSparse {
    const real_size = (header.gnuRealSize()?) orelse (header.size()?);
    let map = SparseMap.init(allocator, real_size);
    errdefer map.deinit();

    let i: usize = 0;
    while (i < 4) {
        if (sp := header.gnuSparseEntry(i)) {
            if (!sp.isEmpty()) {
                const off = sp.entryOffset()?;
                const num = sp.entryNumBytes()?;
                map.addExtent(off, num)?;
            }
        }
        i += 1;
    }

    let consumed: usize = 0;
    let is_ext = header.gnuSparseIsExtended();
    while (is_ext) {
        if (pos + consumed + 512 > archive_data.len) return error.UnexpectedEof;
        const ext_hdr = GnuExtSparseHeader.fromBytes(archive_data[pos + consumed .. pos + consumed + 512][0..512].*);
        consumed += 512;
        let j: usize = 0;
        while (j < 21) {
            if (sp := ext_hdr.sparseEntry(j)) {
                if (!sp.isEmpty()) {
                    const off = sp.entryOffset()?;
                    const num = sp.entryNumBytes()?;
                    map.addExtent(off, num)?;
                }
            }
            j += 1;
        }
        is_ext = ext_hdr.isExtended();
    }

    return ParsedGnuSparse {
        map: map,
        ext_bytes_consumed: consumed,
    };
}
