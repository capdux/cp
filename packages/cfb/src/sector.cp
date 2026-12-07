// CFB Sector I/O backing buffer, FAT/DIFAT Allocator, and regular Sector Chain.

const std = @import("std");
import { writeU32LE } from "cap:bin";
import {
    HEADER_LEN,
    DIR_ENTRY_LEN,
    NUM_DIFAT_ENTRIES_IN_HEADER,
    MAX_REGULAR_SECTOR,
    INVALID_SECTOR,
    DIFAT_SECTOR,
    FAT_SECTOR,
    END_OF_CHAIN,
    FREE_SECTOR,
    CfbError,
    SeekFrom,
    Version,
    Validation,
} from "./consts.cp";
import { DirEntry } from "./direntry.cp";

// ========================================================================= //
// SectorInit
// ========================================================================= //

/// Specifies how a newly allocated or reset regular sector is initialized.
pub enum SectorInit {
    /// Fill the entire sector with zero bytes (used for regular stream data & mini-stream).
    Zero,
    /// Fill the entire sector with `FREE_SECTOR` u32 entries (used for FAT & MiniFAT).
    Fat,
    /// Fill all slots with `FREE_SECTOR` except the final u32, which is `END_OF_CHAIN`.
    Difat,
    /// Fill the sector with unallocated 128-byte `DirEntry` records.
    Dir,
}

// ========================================================================= //
// Sectors (In-Memory Resizable Backing Buffer with Sector-Addressed I/O)
// ========================================================================= //

/// A wrapper around the underlying byte buffer of a `CompoundFile`, providing
/// bounds-checked read/write access to the header and individual sectors.
pub struct Sectors {
    data: std.ArrayList(u8),
    file_version: Version,
    sector_count: u32,

    /// Creates a `Sectors` buffer by copying `initial_data`.
    pub static fn initFromBytes(
        alloc: std.mem.Allocator,
        ver: Version,
        initial_data: []const u8,
    ): !Sectors {
        const slen = ver.sectorLen() as u64;
        if ((initial_data.len as u64) < slen) {
            return CfbError.FileTooSmall;
        }
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try buf.appendSlice(alloc, initial_data);
        const total_sectors = divCeilU64(initial_data.len as u64, slen);
        const num_sec: u32 = (total_sectors - 1) as u32;
        return Sectors{
            data: buf,
            file_version: ver,
            sector_count: num_sec,
        };
    }

    /// Creates a `Sectors` wrapper taking ownership of an existing `std.ArrayList(u8)`.
    pub static fn initOwned(ver: Version, owned_data: std.ArrayList(u8)): !Sectors {
        const slen = ver.sectorLen() as u64;
        if ((owned_data.items.len as u64) < slen) {
            return CfbError.FileTooSmall;
        }
        const total_sectors = divCeilU64(owned_data.items.len as u64, slen);
        const num_sec: u32 = (total_sectors - 1) as u32;
        return Sectors{
            data: owned_data,
            file_version: ver,
            sector_count: num_sec,
        };
    }

    /// Frees the underlying byte buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        _.sector_count = 0;
    }

    /// Returns the CFB format version.
    pub fn version(): Version {
        return _.file_version;
    }

    /// Returns the byte length of one regular sector (512 for V3, 4096 for V4).
    pub fn sectorLen(): usize {
        return _.file_version.sectorLen();
    }

    /// Returns the number of regular sectors (excluding the header sector).
    pub fn numSectors(): u32 {
        return _.sector_count;
    }

    /// Returns the total byte length of the backing buffer.
    pub fn byteLen(): usize {
        return _.data.items.len;
    }

    /// Returns a read-only view of the raw CFB file bytes.
    pub fn asBytes(): []const u8 {
        return _.data.items;
    }

    /// Clones the raw CFB file bytes into a newly allocated slice.
    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        return alloc.dupe(u8, _.data.items);
    }

    /// Transfers ownership of the backing byte buffer out as a `[]u8` slice.
    pub fn intoBytes(*_, alloc: std.mem.Allocator): ![]u8 {
        _.sector_count = 0;
        return _.data.toOwnedSlice(alloc);
    }

    /// Ensures the backing buffer has at least `required_len` bytes, zero-padding if needed.
    fn ensureLen(*_, alloc: std.mem.Allocator, required_len: usize): !void {
        if (_.data.items.len < required_len) {
            const old_len = _.data.items.len;
            try _.data.resize(alloc, required_len);
            let i: usize = old_len;
            while (i < required_len) : (i += 1) {
                _.data.items[i] = 0;
            }
        }
    }

    /// Reads `dst.len` bytes from the 512-byte header starting at `offset`.
    pub fn readHeaderBytes(offset: u64, dst: []u8): !void {
        if (offset + (dst.len as u64) > (HEADER_LEN as u64)) {
            return CfbError.UnexpectedEof;
        }
        const start = offset as usize;
        if (start + dst.len > _.data.items.len) {
            return CfbError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = _.data.items[start + i];
        }
    }

    /// Writes `src` into the 512-byte header starting at `offset`.
    pub fn writeHeaderBytes(*_, offset: u64, src: []const u8): !void {
        if (offset + (src.len as u64) > (HEADER_LEN as u64)) {
            return CfbError.UnexpectedEof;
        }
        const start = offset as usize;
        if (start + src.len > _.data.items.len) {
            return CfbError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            _.data.items[start + i] = src[i];
        }
    }

    /// Writes a little-endian `u32` directly into the header at `offset`.
    pub fn writeHeaderU32(*_, offset: u64, value: u32): !void {
        let tmp: [4]u8 = [0; 4];
        * = writeU32LE(&tmp, 0, value);
        try _.writeHeaderBytes(offset, &tmp);
    }

    /// Validates that reading/writing `len` bytes starting at `(sector_id, offset_within_sector)`
    /// stays within the allocated sector count, returning the absolute byte offset.
    fn checkContiguousBounds(
        sector_id: u32,
        offset_within_sector: u64,
        len: usize,
    ): !usize {
        const slen = _.sectorLen() as u64;
        if (offset_within_sector > slen) {
            return CfbError.SectorOutOfBounds;
        }
        if (len == 0) {
            if (sector_id >= _.sector_count) {
                return CfbError.SectorOutOfBounds;
            }
            return (((sector_id as u64) + 1) * slen + offset_within_sector) as usize;
        }
        const end = (sector_id as u64) * slen + offset_within_sector + (len as u64);
        const last_sector = (end - 1) / slen;
        if (last_sector >= (_.sector_count as u64)) {
            return CfbError.SectorOutOfBounds;
        }
        return (((sector_id as u64) + 1) * slen + offset_within_sector) as usize;
    }

    /// Reads bytes starting at `offset_within_sector` inside `sector_id` and continuing
    /// through consecutive sectors. Returns the number of bytes read.
    pub fn readContiguous(
        sector_id: u32,
        offset_within_sector: u64,
        dst: []u8,
    ): !usize {
        const start = try _.checkContiguousBounds(sector_id, offset_within_sector, dst.len);
        if (dst.len == 0) return 0;
        if (start >= _.data.items.len) return 0;
        const avail = _.data.items.len - start;
        const n = if (dst.len < avail) dst.len else avail;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            dst[i] = _.data.items[start + i];
        }
        return n;
    }

    /// Writes bytes starting at `offset_within_sector` inside `sector_id` and continuing
    /// through consecutive sectors. Returns the number of bytes written.
    pub fn writeContiguous(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        offset_within_sector: u64,
        src: []const u8,
    ): !usize {
        const start = try _.checkContiguousBounds(sector_id, offset_within_sector, src.len);
        if (src.len == 0) return 0;
        try _.ensureLen(alloc, start + src.len);
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            _.data.items[start + i] = src[i];
        }
        return src.len;
    }

    /// Reads `dst.len` bytes within a single sector `sector_id` starting at `offset_within_sector`.
    pub fn readSectorBytes(
        sector_id: u32,
        offset_within_sector: u64,
        dst: []u8,
    ): !void {
        const slen = _.sectorLen() as u64;
        if (sector_id >= _.sector_count) {
            return CfbError.SectorOutOfBounds;
        }
        if (offset_within_sector + (dst.len as u64) > slen) {
            return CfbError.UnexpectedEof;
        }
        const start = (((sector_id as u64) + 1) * slen + offset_within_sector) as usize;
        if (start + dst.len > _.data.items.len) {
            return CfbError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = _.data.items[start + i];
        }
    }

    /// Writes `src` within a single sector `sector_id` starting at `offset_within_sector`.
    pub fn writeSectorBytes(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        offset_within_sector: u64,
        src: []const u8,
    ): !void {
        const slen = _.sectorLen() as u64;
        if (sector_id >= _.sector_count) {
            return CfbError.SectorOutOfBounds;
        }
        if (offset_within_sector + (src.len as u64) > slen) {
            return CfbError.UnexpectedEof;
        }
        const start = (((sector_id as u64) + 1) * slen + offset_within_sector) as usize;
        try _.ensureLen(alloc, start + src.len);
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            _.data.items[start + i] = src[i];
        }
    }

    /// Reads bytes within a subsector (e.g. a 128-byte directory entry slot).
    pub fn readSubsector(
        sector_id: u32,
        subsector_index: u32,
        subsector_len: usize,
        offset_within_subsector: u64,
        dst: []u8,
    ): !void {
        if (offset_within_subsector + (dst.len as u64) > (subsector_len as u64)) {
            return CfbError.UnexpectedEof;
        }
        const off = (subsector_index as u64) * (subsector_len as u64) + offset_within_subsector;
        try _.readSectorBytes(sector_id, off, dst);
    }

    /// Writes bytes within a subsector (e.g. a 128-byte directory entry slot).
    pub fn writeSubsector(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        subsector_index: u32,
        subsector_len: usize,
        offset_within_subsector: u64,
        src: []const u8,
    ): !void {
        if (offset_within_subsector + (src.len as u64) > (subsector_len as u64)) {
            return CfbError.UnexpectedEof;
        }
        const off = (subsector_index as u64) * (subsector_len as u64) + offset_within_subsector;
        try _.writeSectorBytes(alloc, sector_id, off, src);
    }

    /// Reserves sector `sector_id` just past the end of the file without writing
    /// its contents yet (caller is about to overwrite all of it).
    pub fn reserveSector(*_, alloc: std.mem.Allocator, sector_id: u32): !void {
        if (sector_id == _.sector_count) {
            _.sector_count += 1;
            const end_byte = ((_.sector_count as u64) + 1) * (_.sectorLen() as u64);
            try _.ensureLen(alloc, end_byte as usize);
        }
    }

    /// Creates or resets sector `sector_id` using the specified `SectorInit` pattern.
    pub fn initSector(*_, alloc: std.mem.Allocator, sector_id: u32, init_kind: SectorInit): !void {
        if (sector_id > _.sector_count) {
            return CfbError.SectorOutOfBounds;
        }
        if (sector_id == _.sector_count) {
            _.sector_count += 1;
        }
        const slen = _.sectorLen();
        const start = (((sector_id as u64) + 1) * (slen as u64)) as usize;
        try _.ensureLen(alloc, start + slen);
        let slice = _.data.items[start .. start + slen];
        switch (init_kind) {
            .Zero => {
                let i: usize = 0;
                while (i < slen) : (i += 1) {
                    slice[i] = 0;
                }
            },
            .Fat => {
                const entries = slen / 4;
                let i: usize = 0;
                while (i < entries) : (i += 1) {
                    * = writeU32LE(slice, i * 4, FREE_SECTOR);
                }
            },
            .Difat => {
                const entries = (slen - 4) / 4;
                let i: usize = 0;
                while (i < entries) : (i += 1) {
                    * = writeU32LE(slice, i * 4, FREE_SECTOR);
                }
                * = writeU32LE(slice, slen - 4, END_OF_CHAIN);
            },
            .Dir => {
                const count = slen / DIR_ENTRY_LEN;
                const unalloc = DirEntry.unallocated();
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    try unalloc.writeTo(slice, i * DIR_ENTRY_LEN);
                }
            },
        }
    }

    /// Flushes changes (no-op for in-memory buffer, kept for API parity).
    pub fn flush(*_): !void {}
}

// ========================================================================= //
// Allocator (FAT + DIFAT Sector Allocation & Chain Management)
// ========================================================================= //

/// Manages regular sector allocation and chain linkage via the FAT and DIFAT.
pub struct Allocator {
    sectors: Sectors,
    difat_sector_ids: std.ArrayList(u32),
    difat: std.ArrayList(u32),
    fat: std.ArrayList(u32),
    free_sectors: std.ArrayList(u32),
    chain_cache_start: u32?,
    chain_cache_ids: std.ArrayList(u32),

    /// Constructs and validates an `Allocator` from parsed DIFAT and FAT tables.
    pub static fn init(
        alloc: std.mem.Allocator,
        sectors: Sectors,
        difat_sector_ids: std.ArrayList(u32),
        difat: std.ArrayList(u32),
        fat: std.ArrayList(u32),
        validation: Validation,
    ): !Allocator {
        let a = Allocator{
            sectors: sectors,
            difat_sector_ids: difat_sector_ids,
            difat: difat,
            fat: fat,
            free_sectors: .empty,
            chain_cache_start: null,
            chain_cache_ids: .empty,
        };
        errdefer a.deinit(alloc);
        try a.validate(alloc, validation);
        return a;
    }

    /// Releases all memory owned by this allocator.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sectors.deinit(alloc);
        _.difat_sector_ids.deinit(alloc);
        _.difat.deinit(alloc);
        _.fat.deinit(alloc);
        _.free_sectors.deinit(alloc);
        _.chain_cache_ids.deinit(alloc);
        _.chain_cache_start = null;
    }

    pub fn version(): Version {
        return _.sectors.version();
    }

    pub fn sectorLen(): usize {
        return _.sectors.sectorLen();
    }

    pub fn numSectors(): u32 {
        return _.sectors.numSectors();
    }

    pub fn asBytes(): []const u8 {
        return _.sectors.asBytes();
    }

    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        return _.sectors.toBytes(alloc);
    }

    pub fn intoBytes(*_, alloc: std.mem.Allocator): ![]u8 {
        const bytes = try _.sectors.intoBytes(alloc);
        _.difat_sector_ids.deinit(alloc);
        _.difat.deinit(alloc);
        _.fat.deinit(alloc);
        _.free_sectors.deinit(alloc);
        _.chain_cache_ids.deinit(alloc);
        _.chain_cache_start = null;
        return bytes;
    }

    /// Returns the next sector ID in the FAT chain after `sector_id`, or `END_OF_CHAIN`.
    pub fn next(sector_id: u32): !u32 {
        const idx = sector_id as usize;
        if (idx >= _.fat.items.len) {
            return CfbError.SectorOutOfBounds;
        }
        const next_id = _.fat.items[idx];
        if (next_id != END_OF_CHAIN
            && (next_id > MAX_REGULAR_SECTOR || (next_id as usize) >= _.fat.items.len))
        {
            return CfbError.InvalidFatEntry;
        }
        return next_id;
    }

    /// Validates FAT and DIFAT integrity under `Strict` or `Permissive` rules,
    /// and populates the `free_sectors` reuse list.
    pub fn validate(*_, alloc: std.mem.Allocator, validation: Validation): !void {
        const file_sectors = _.sectors.numSectors() as usize;
        if (_.fat.items.len > file_sectors) {
            if (validation.isStrict()) {
                return CfbError.MalformedFat;
            }
            _.fat.shrinkRetainingCapacity(file_sectors);
        }

        // Verify all DIFAT sectors are marked as DIFAT_SECTOR in the FAT.
        let i: usize = 0;
        while (i < _.difat_sector_ids.items.len) : (i += 1) {
            const difat_sec = _.difat_sector_ids.items[i] as usize;
            if (difat_sec >= _.fat.items.len) {
                return CfbError.MalformedFat;
            }
            if (_.fat.items[difat_sec] != DIFAT_SECTOR && validation.isStrict()) {
                return CfbError.MalformedFat;
            }
            _.fat.items[difat_sec] = DIFAT_SECTOR;
        }

        // Verify all FAT sectors listed in DIFAT are marked as FAT_SECTOR in the FAT.
        i = 0;
        while (i < _.difat.items.len) : (i += 1) {
            const fat_sec = _.difat.items[i] as usize;
            if (fat_sec >= _.fat.items.len) {
                return CfbError.MalformedFat;
            }
            if (_.fat.items[fat_sec] != FAT_SECTOR && validation.isStrict()) {
                return CfbError.MalformedFat;
            }
            _.fat.items[fat_sec] = FAT_SECTOR;
        }

        // Check all FAT entries for out-of-range links, double pointees, and INVALID_SECTOR.
        let pointees: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer pointees.deinit(alloc);

        let from_sec: usize = 0;
        while (from_sec < _.fat.items.len) : (from_sec += 1) {
            const to_sec = _.fat.items[from_sec];
            if (to_sec <= MAX_REGULAR_SECTOR) {
                if ((to_sec as usize) >= _.fat.items.len) {
                    if (validation.isStrict()) {
                        return CfbError.MalformedFat;
                    }
                    _.fat.items[from_sec] = END_OF_CHAIN;
                    continue;
                }
                if (pointees.contains(to_sec)) {
                    if (validation.isStrict()) {
                        return CfbError.MalformedFat;
                    }
                    _.fat.items[from_sec] = END_OF_CHAIN;
                    continue;
                }
                try pointees.put(alloc, to_sec, 1);
            } else if (to_sec == INVALID_SECTOR) {
                return CfbError.MalformedFat;
            }
        }

        // Collect all free sectors.
        _.free_sectors.clearRetainingCapacity();
        let idx: usize = 0;
        while (idx < _.fat.items.len) : (idx += 1) {
            if (_.fat.items[idx] == FREE_SECTOR) {
                try _.free_sectors.append(alloc, idx as u32);
            }
        }
    }

    /// Opens a `Chain` starting at `start_sector_id`, reusing the cached chain
    /// sector list if it matches `start_sector_id`.
    pub fn openChain(
        *_,
        alloc: std.mem.Allocator,
        start_sector_id: u32,
        init_kind: SectorInit,
    ): !Chain {
        if (cached := _.chain_cache_start) {
            if (cached == start_sector_id) {
                _.chain_cache_start = null;
                let ids: std.ArrayList(u32) = .empty;
                ids = _.chain_cache_ids;
                _.chain_cache_ids = .empty;
                return Chain.fromSectorIds(_, ids, init_kind);
            }
        }
        return Chain.init(alloc, _, start_sector_id, init_kind);
    }

    /// Caches a chain's sector ID list for fast subsequent re-opening.
    pub fn cacheChain(*_, alloc: std.mem.Allocator, start_sector_id: u32, ids: std.ArrayList(u32)) {
        _.chain_cache_ids.deinit(alloc);
        _.chain_cache_start = start_sector_id;
        _.chain_cache_ids = ids;
    }

    /// Discards the cached chain sector ID list.
    pub fn invalidateChainCache(*_, alloc: std.mem.Allocator) {
        _.chain_cache_start = null;
        _.chain_cache_ids.clearRetainingCapacity();
        * = alloc;
    }

    /// Reads contiguous bytes from sectors starting at `(sector_id, offset_within_sector)`.
    pub fn readContiguous(sector_id: u32, offset_within_sector: u64, dst: []u8): !usize {
        return _.sectors.readContiguous(sector_id, offset_within_sector, dst);
    }

    /// Writes contiguous bytes to sectors starting at `(sector_id, offset_within_sector)`.
    pub fn writeContiguous(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        offset_within_sector: u64,
        src: []const u8,
    ): !usize {
        return _.sectors.writeContiguous(alloc, sector_id, offset_within_sector, src);
    }

    pub fn readSectorBytes(sector_id: u32, offset_within_sector: u64, dst: []u8): !void {
        try _.sectors.readSectorBytes(sector_id, offset_within_sector, dst);
    }

    pub fn writeSectorBytes(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        offset_within_sector: u64,
        src: []const u8,
    ): !void {
        try _.sectors.writeSectorBytes(alloc, sector_id, offset_within_sector, src);
    }

    pub fn writeHeaderU32(*_, offset: u64, value: u32): !void {
        try _.sectors.writeHeaderU32(offset, value);
    }

    pub fn readSubsector(
        sector_id: u32,
        subsector_index: u32,
        subsector_len: usize,
        offset_within_subsector: u64,
        dst: []u8,
    ): !void {
        try _.sectors.readSubsector(sector_id, subsector_index, subsector_len, offset_within_subsector, dst);
    }

    pub fn writeSubsector(
        *_,
        alloc: std.mem.Allocator,
        sector_id: u32,
        subsector_index: u32,
        subsector_len: usize,
        offset_within_subsector: u64,
        src: []const u8,
    ): !void {
        try _.sectors.writeSubsector(alloc, sector_id, subsector_index, subsector_len, offset_within_subsector, src);
    }

    /// Allocates a new single-sector chain and returns its starting sector ID.
    pub fn beginChain(*_, alloc: std.mem.Allocator, init_kind: SectorInit): !u32 {
        return _.allocateSector(alloc, init_kind);
    }

    /// Extends the chain containing `start_sector_id` by one newly allocated sector.
    pub fn extendChain(
        *_,
        alloc: std.mem.Allocator,
        start_sector_id: u32,
        init_kind: SectorInit,
    ): !u32 {
        let last_sector_id = start_sector_id;
        while (true) {
            const next_id = _.fat.items[last_sector_id as usize];
            if (next_id == END_OF_CHAIN) break;
            last_sector_id = next_id;
        }
        const new_sector_id = try _.allocateSector(alloc, init_kind);
        try _.setFat(alloc, last_sector_id, new_sector_id);
        return new_sector_id;
    }

    /// Appends `count` sectors to the chain ending at `last_sector_id` (or starts
    /// a new chain if `last_sector_id == END_OF_CHAIN`), writing consecutive FAT
    /// entries in batched runs.
    pub fn extendChainBy(
        *_,
        alloc: std.mem.Allocator,
        last_sector_id: u32,
        count: usize,
        init_kind: SectorInit,
        uninit: usize,
    ): !std.ArrayList(u32) {
        let sector_ids: std.ArrayList(u32) = .empty;
        errdefer sector_ids.deinit(alloc);
        try sector_ids.ensureTotalCapacity(alloc, count);

        let index: usize = 0;
        while (index < count) : (index += 1) {
            const sector_id = try _.takeSectorId(alloc);
            if (index < uninit) {
                if ((sector_id as usize) == _.fat.items.len - 1
                    && sector_id == _.sectors.numSectors())
                {
                    try _.sectors.reserveSector(alloc, sector_id);
                }
            } else {
                try _.sectors.initSector(alloc, sector_id, init_kind);
            }
            try sector_ids.append(alloc, sector_id);
        }

        // Write FAT entries for each contiguous run of sector IDs in one batch.
        let start: usize = 0;
        let run_vals: std.ArrayList(u32) = .empty;
        defer run_vals.deinit(alloc);
        while (start < sector_ids.items.len) {
            let end = start + 1;
            while (end < sector_ids.items.len
                && sector_ids.items[end] == sector_ids.items[end - 1] + 1)
            {
                end += 1;
            }
            run_vals.clearRetainingCapacity();
            let i: usize = start;
            while (i < end) : (i += 1) {
                const next_val: u32 = if (i + 1 < sector_ids.items.len)
                    sector_ids.items[i + 1]
                else
                    END_OF_CHAIN;
                try run_vals.append(alloc, next_val);
            }
            try _.setFatRun(alloc, sector_ids.items[start], run_vals.items);
            start = end;
        }

        if (last_sector_id != END_OF_CHAIN && count > 0) {
            try _.setFat(alloc, last_sector_id, sector_ids.items[0]);
        }
        return sector_ids;
    }

    /// Allocates one sector, sets its FAT entry to `END_OF_CHAIN`, and initializes it.
    fn allocateSector(*_, alloc: std.mem.Allocator, init_kind: SectorInit): !u32 {
        const sector_id = try _.takeSectorId(alloc);
        try _.setFat(alloc, sector_id, END_OF_CHAIN);
        try _.sectors.initSector(alloc, sector_id, init_kind);
        return sector_id;
    }

    /// Reserves a sector ID from `free_sectors` or appends a new sector at the end,
    /// adding a new FAT sector (and DIFAT sector if needed) when the FAT is full.
    fn takeSectorId(*_, alloc: std.mem.Allocator): !u32 {
        if (_.free_sectors.items.len > 0) {
            const sector_id = _.free_sectors.pop().?;
            _.fat.items[sector_id as usize] = END_OF_CHAIN;
            return sector_id;
        }
        const fat_entries_per_sector = _.sectorLen() / 4;
        if ((_.fat.items.len % fat_entries_per_sector) == 0) {
            try _.appendFatSector(alloc);
        }
        const new_sector = _.fat.items.len as u32;
        try _.fat.append(alloc, END_OF_CHAIN);
        return new_sector;
    }

    /// Writes `values` into `fat[index .. index + values.len]` and persists them
    /// to the backing FAT sectors in batched writes.
    fn setFatRun(*_, alloc: std.mem.Allocator, index: u32, values: []const u32): !void {
        _.chain_cache_start = null;
        const fat_entries_per_sector = _.sectorLen() / 4;
        let bytes: std.ArrayList(u8) = .empty;
        defer bytes.deinit(alloc);
        let done: usize = 0;
        while (done < values.len) {
            const fat_index = (index as usize) + done;
            const index_within_sector = fat_index % fat_entries_per_sector;
            const avail_in_sec = fat_entries_per_sector - index_within_sector;
            const rem = values.len - done;
            const count = if (avail_in_sec < rem) avail_in_sec else rem;

            bytes.clearRetainingCapacity();
            try bytes.resize(alloc, count * 4);
            let k: usize = 0;
            while (k < count) : (k += 1) {
                * = writeU32LE(bytes.items, k * 4, values[done + k]);
            }
            const fat_sector_id = _.difat.items[fat_index / fat_entries_per_sector];
            try _.sectors.writeSectorBytes(
                alloc,
                fat_sector_id,
                (index_within_sector * 4) as u64,
                bytes.items,
            );
            k = 0;
            while (k < count) : (k += 1) {
                _.fat.items[fat_index + k] = values[done + k];
            }
            done += count;
        }
    }

    /// Appends a new FAT sector at the end of the file, updating DIFAT and Header.
    fn appendFatSector(*_, alloc: std.mem.Allocator): !void {
        const new_fat_sector_id = _.fat.items.len as u32;
        try _.sectors.initSector(alloc, new_fat_sector_id, .Fat);

        const difat_index = _.difat.items.len;
        try _.difat.append(alloc, new_fat_sector_id);
        try _.setFat(alloc, new_fat_sector_id, FAT_SECTOR);

        if (difat_index < NUM_DIFAT_ENTRIES_IN_HEADER) {
            const offset = 76 + 4 * (difat_index as u64);
            try _.sectors.writeHeaderU32(offset, new_fat_sector_id);
        } else {
            const difat_entries_per_sector = (_.sectorLen() - 4) / 4;
            const difat_sector_index = (difat_index - NUM_DIFAT_ENTRIES_IN_HEADER) / difat_entries_per_sector;
            if (difat_sector_index >= _.difat_sector_ids.items.len) {
                const new_difat_sector_id = _.fat.items.len as u32;
                try _.sectors.initSector(alloc, new_difat_sector_id, .Difat);
                try _.setFat(alloc, new_difat_sector_id, DIFAT_SECTOR);
                if (_.difat_sector_ids.items.len > 0) {
                    const last_id = _.difat_sector_ids.items[_.difat_sector_ids.items.len - 1];
                    let link_buf: [4]u8 = [0; 4];
                    * = writeU32LE(&link_buf, 0, new_difat_sector_id);
                    try _.sectors.writeSectorBytes(
                        alloc,
                        last_id,
                        (_.sectorLen() as u64) - 4,
                        &link_buf,
                    );
                }
                try _.difat_sector_ids.append(alloc, new_difat_sector_id);
                try _.sectors.writeHeaderU32(68, _.difat_sector_ids.items[0]);
                try _.sectors.writeHeaderU32(72, _.difat_sector_ids.items.len as u32);
            }
            const difat_sector_id = _.difat_sector_ids.items[difat_sector_index];
            const index_within_difat_sector = difat_index
                - NUM_DIFAT_ENTRIES_IN_HEADER
                - difat_sector_index * difat_entries_per_sector;
            let entry_buf: [4]u8 = [0; 4];
            * = writeU32LE(&entry_buf, 0, new_fat_sector_id);
            try _.sectors.writeSectorBytes(
                alloc,
                difat_sector_id,
                4 * (index_within_difat_sector as u64),
                &entry_buf,
            );
        }

        // Update total FAT sector count in header (offset 44).
        try _.sectors.writeHeaderU32(44, _.difat.items.len as u32);
    }

    /// Terminates the chain at `sector_id` and frees all subsequent sectors.
    pub fn freeChainAfter(*_, alloc: std.mem.Allocator, sector_id: u32): !void {
        const next_id = try _.next(sector_id);
        try _.setFat(alloc, sector_id, END_OF_CHAIN);
        try _.freeChain(alloc, next_id);
    }

    /// Frees every sector in the chain starting at `start_sector_id`.
    pub fn freeChain(*_, alloc: std.mem.Allocator, start_sector_id: u32): !void {
        let sector_id = start_sector_id;
        while (sector_id != END_OF_CHAIN) {
            const next_id = try _.next(sector_id);
            try _.freeSector(alloc, sector_id);
            sector_id = next_id;
        }
    }

    /// Deallocates a single sector and pushes it onto `free_sectors`.
    fn freeSector(*_, alloc: std.mem.Allocator, sector_id: u32): !void {
        const idx = sector_id as usize;
        if (idx < _.fat.items.len && _.fat.items[idx] == FREE_SECTOR) {
            return CfbError.InvalidFatEntry;
        }
        try _.setFat(alloc, sector_id, FREE_SECTOR);
        try _.free_sectors.append(alloc, sector_id);
    }

    /// Sets `fat[index] = value` in memory and writes the 4-byte entry to the FAT sector.
    fn setFat(*_, alloc: std.mem.Allocator, index: u32, value: u32): !void {
        _.chain_cache_start = null;
        const idx = index as usize;
        const fat_entries_per_sector = _.sectorLen() / 4;
        const fat_sector_id = _.difat.items[idx / fat_entries_per_sector];
        const offset_within_sector = 4 * ((idx % fat_entries_per_sector) as u64);
        let tmp: [4]u8 = [0; 4];
        * = writeU32LE(&tmp, 0, value);
        try _.sectors.writeSectorBytes(alloc, fat_sector_id, offset_within_sector, &tmp);
        if (idx == _.fat.items.len) {
            try _.fat.append(alloc, value);
        } else {
            _.fat.items[idx] = value;
        }
    }

    pub fn flush(*_): !void {
        try _.sectors.flush();
    }
}

// ========================================================================= //
// Chain (Regular Sector Chain Reader / Writer / Seeker)
// ========================================================================= //

/// A seekable, readable, writable view over a FAT-linked chain of regular sectors.
pub struct Chain {
    allocator: *Allocator,
    init_kind: SectorInit,
    sector_ids: std.ArrayList(u32),
    offset_from_start: u64,

    /// Walks the FAT starting from `start_sector_id` and constructs a `Chain`.
    pub static fn init(
        alloc: std.mem.Allocator,
        allocator: *Allocator,
        start_sector_id: u32,
        init_kind: SectorInit,
    ): !Chain {
        let ids: std.ArrayList(u32) = .empty;
        errdefer ids.deinit(alloc);
        let current = start_sector_id;
        let seen: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer seen.deinit(alloc);
        while (current != END_OF_CHAIN) {
            if (seen.contains(current)) {
                return CfbError.LoopInChain;
            }
            try seen.put(alloc, current, 1);
            try ids.append(alloc, current);
            current = try allocator.next(current);
        }
        return Chain{
            allocator: allocator,
            init_kind: init_kind,
            sector_ids: ids,
            offset_from_start: 0,
        };
    }

    /// Constructs a `Chain` directly from a pre-validated sector ID list.
    pub static fn fromSectorIds(
        allocator: *Allocator,
        sector_ids: std.ArrayList(u32),
        init_kind: SectorInit,
    ): Chain {
        return Chain{
            allocator: allocator,
            init_kind: init_kind,
            sector_ids: sector_ids,
            offset_from_start: 0,
        };
    }

    /// Closes this chain, caching its sector ID list back into the allocator if non-empty.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.sector_ids.items.len > 0) {
            const start = _.sector_ids.items[0];
            const ids = _.sector_ids;
            _.sector_ids = .empty;
            _.allocator.cacheChain(alloc, start, ids);
        } else {
            _.sector_ids.deinit(alloc);
        }
    }

    /// Returns the first sector ID of this chain, or `END_OF_CHAIN` if empty.
    pub fn startSectorId(): u32 {
        if (_.sector_ids.items.len == 0) return END_OF_CHAIN;
        return _.sector_ids.items[0];
    }

    /// Returns the ordered slice of sector IDs in this chain.
    pub fn sectorIds(): []const u32 {
        return _.sector_ids.items;
    }

    /// Returns the number of sectors in this chain.
    pub fn numSectors(): usize {
        return _.sector_ids.items.len;
    }

    /// Returns the total byte capacity of this chain (`num_sectors * sector_len`).
    pub fn len(): u64 {
        return (_.allocator.sectorLen() as u64) * (_.sector_ids.items.len as u64);
    }

    /// Counts how many consecutive sectors starting at `index` are contiguous in
    /// the file, stopping once `wanted` bytes are covered.
    fn runLen(index: usize, offset_within_sector: u64, wanted: usize): usize {
        const slen = _.allocator.sectorLen() as u64;
        let run: usize = 1;
        while (index + run < _.sector_ids.items.len
            && _.sector_ids.items[index + run] == _.sector_ids.items[index + run - 1] + 1
            && (run as u64) * slen - offset_within_sector < (wanted as u64))
        {
            run += 1;
        }
        return run;
    }

    /// Appends `count` new sectors to the end of this chain.
    fn extendBy(*_, alloc: std.mem.Allocator, count: usize, uninit: usize): !void {
        const last_id: u32 = if (_.sector_ids.items.len > 0)
            _.sector_ids.items[_.sector_ids.items.len - 1]
        else
            END_OF_CHAIN;
        let new_ids = try _.allocator.extendChainBy(alloc, last_id, count, _.init_kind, uninit);
        defer new_ids.deinit(alloc);
        try _.sector_ids.appendSlice(alloc, new_ids.items);
    }

    /// Resizes this chain to the minimum number of sectors needed to hold `new_len` bytes.
    pub fn setLen(*_, alloc: std.mem.Allocator, new_len: u64): !void {
        const slen = _.allocator.sectorLen() as u64;
        const new_num_sectors: usize = if (new_len == 0)
            0
        else
            divCeilU64(new_len, slen) as usize;
        if (new_num_sectors == 0) {
            if (_.sector_ids.items.len > 0) {
                try _.allocator.freeChain(alloc, _.sector_ids.items[0]);
                _.sector_ids.clearRetainingCapacity();
            }
        } else if (new_num_sectors <= _.sector_ids.items.len) {
            if (new_num_sectors < _.sector_ids.items.len) {
                try _.allocator.freeChainAfter(alloc, _.sector_ids.items[new_num_sectors - 1]);
                _.sector_ids.shrinkRetainingCapacity(new_num_sectors);
            }
            try _.zeroTail(alloc, new_len);
        } else {
            try _.extendBy(alloc, new_num_sectors - _.sector_ids.items.len, 0);
        }
    }

    /// Zeroes bytes from `offset` to the end of the sector containing `offset`.
    pub fn zeroTail(*_, alloc: std.mem.Allocator, offset: u64): !void {
        const slen = _.allocator.sectorLen() as u64;
        const off_in_sec = offset % slen;
        if (off_in_sec == 0) return;
        const sec_idx = (offset / slen) as usize;
        if (sec_idx >= _.sector_ids.items.len) return;
        const sector_id = _.sector_ids.items[sec_idx];
        const zero_len = (slen - off_in_sec) as usize;
        let zeros = try alloc.alloc(u8, zero_len);
        defer alloc.free(zeros);
        let i: usize = 0;
        while (i < zero_len) : (i += 1) {
            zeros[i] = 0;
        }
        try _.allocator.writeSectorBytes(alloc, sector_id, off_in_sec, zeros);
    }

    /// Frees all sectors in this chain and clears the chain.
    pub fn free(*_, alloc: std.mem.Allocator): !void {
        const start = _.startSectorId();
        _.sector_ids.clearRetainingCapacity();
        _.sector_ids.deinit(alloc);
        try _.allocator.freeChain(alloc, start);
    }

    /// Seeks to a new byte offset within this chain.
    pub fn seek(*_, pos: SeekFrom): !u64 {
        const length = _.len();
        const new_offset: i64 = switch (pos) {
            .Start => |delta| delta as i64,
            .End => |delta| delta + (length as i64),
            .Current => |delta| delta + (_.offset_from_start as i64),
        };
        if (new_offset < 0 || (new_offset as u64) > length) {
            return CfbError.SeekOutOfBounds;
        }
        _.offset_from_start = new_offset as u64;
        return _.offset_from_start;
    }

    /// Reads up to `buf.len` bytes from the current position in this chain.
    pub fn read(*_, buf: []u8): !usize {
        const total_len = _.len();
        if (_.offset_from_start >= total_len || buf.len == 0) {
            return 0;
        }
        const remaining = total_len - _.offset_from_start;
        let max_len: usize = if ((buf.len as u64) < remaining) buf.len else (remaining as usize);
        const slen = _.allocator.sectorLen() as u64;
        const sec_idx = (_.offset_from_start / slen) as usize;
        const sector_id = _.sector_ids.items[sec_idx];
        const off_in_sec = _.offset_from_start % slen;
        const run = _.runLen(sec_idx, off_in_sec, max_len);
        const run_bytes = ((run as u64) * slen - off_in_sec) as usize;
        if (run_bytes < max_len) max_len = run_bytes;
        const n = try _.allocator.readContiguous(sector_id, off_in_sec, buf[0..max_len]);
        _.offset_from_start += n as u64;
        return n;
    }

    /// Reads exactly `buf.len` bytes from the chain, or returns `CfbError.UnexpectedEof`.
    pub fn readExact(*_, buf: []u8): !void {
        let done: usize = 0;
        while (done < buf.len) {
            const n = try _.read(buf[done..buf.len]);
            if (n == 0) return CfbError.UnexpectedEof;
            done += n;
        }
    }

    /// Writes up to `buf.len` bytes at the current position, extending the chain as needed.
    pub fn write(*_, alloc: std.mem.Allocator, buf: []const u8): !usize {
        if (buf.len == 0) return 0;
        const total_len = _.len();
        const slen = _.allocator.sectorLen() as u64;
        const end = _.offset_from_start + (buf.len as u64);
        if (end > total_len) {
            const extra = end - total_len;
            const count = divCeilU64(extra, slen) as usize;
            const filled = (extra / slen) as usize;
            try _.extendBy(alloc, count, filled);
        }
        const sec_idx = (_.offset_from_start / slen) as usize;
        const sector_id = _.sector_ids.items[sec_idx];
        const off_in_sec = _.offset_from_start % slen;
        const run = _.runLen(sec_idx, off_in_sec, buf.len);
        const run_bytes = ((run as u64) * slen - off_in_sec) as usize;
        const max_len = if (buf.len < run_bytes) buf.len else run_bytes;
        const n = try _.allocator.writeContiguous(alloc, sector_id, off_in_sec, buf[0..max_len]);
        _.offset_from_start += n as u64;
        return n;
    }

    /// Writes all bytes of `buf` into this chain.
    pub fn writeAll(*_, alloc: std.mem.Allocator, buf: []const u8): !void {
        let done: usize = 0;
        while (done < buf.len) {
            const n = try _.write(alloc, buf[done..buf.len]);
            if (n == 0) return CfbError.UnexpectedEof;
            done += n;
        }
    }

    pub fn flush(*_): !void {
        try _.allocator.flush();
    }
}

/// Integer ceiling division for u64 (`(a + b - 1) / b`, overflow-safe).
pub fn divCeilU64(a: u64, b: u64): u64 {
    if (a == 0) return 0;
    return ((a - 1) / b) + 1;
}
