// CFB MiniAllocator (MiniFAT + MiniStream allocation/freeing/validation) and MiniChain (64-byte mini-sector I/O).

const std = @import("std");
import { writeU32LE } from "cap:bin";
import {
    MINI_SECTOR_LEN,
    MINI_STREAM_CUTOFF,
    MAX_REGULAR_SECTOR,
    END_OF_CHAIN,
    FREE_SECTOR,
    NO_STREAM,
    CfbError,
    SeekFrom,
    ObjType,
    Version,
    Validation,
    Uuid16,
} from "./consts.cp";
import { Timestamp } from "./header.cp";
import { DirEntry } from "./direntry.cp";
import { Chain, SectorInit, divCeilU64 } from "./sector.cp";
import { Directory } from "./directory.cp";

// ========================================================================= //
// MiniAllocator (MiniFAT + Root Mini-Stream Manager)
// ========================================================================= //

struct ClaimCollision {
    sector_id: u32,
    other_stream_id: u32,
}

/// Manages mini-sector allocation via the MiniFAT and the root entry's mini-stream,
/// wrapping `Directory` and guarding against shared-sector corruption.
pub struct MiniAllocator {
    directory: Directory,
    minifat: std.ArrayList(u32),
    minifat_start_sector: u32,
    free_mini_sectors: std.ArrayList(u32),
    mini_stream_sectors: std.ArrayList(u32),
    mini_stream_sectors_loaded: bool,
    minifat_sectors: std.ArrayList(u32),
    minifat_sectors_loaded: bool,
    shared_streams: std.AutoHashMapUnmanaged(u32, u8),

    /// Constructs and validates a `MiniAllocator` from a `Directory` and parsed MiniFAT.
    pub static fn init(
        alloc: std.mem.Allocator,
        directory: Directory,
        minifat: std.ArrayList(u32),
        minifat_start_sector: u32,
        validation: Validation,
    ): !MiniAllocator {
        let ma = MiniAllocator{
            directory: directory,
            minifat: minifat,
            minifat_start_sector: minifat_start_sector,
            free_mini_sectors: .empty,
            mini_stream_sectors: .empty,
            mini_stream_sectors_loaded: false,
            minifat_sectors: .empty,
            minifat_sectors_loaded: false,
            shared_streams: .empty,
        };
        errdefer ma.deinit(alloc);
        try ma.validate(alloc, validation);
        return ma;
    }

    /// Frees all memory owned by this `MiniAllocator`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.directory.deinit(alloc);
        _.minifat.deinit(alloc);
        _.free_mini_sectors.deinit(alloc);
        _.mini_stream_sectors.deinit(alloc);
        _.minifat_sectors.deinit(alloc);
        _.shared_streams.deinit(alloc);
    }

    pub fn version(): Version {
        return _.directory.version();
    }

    pub fn sectorLen(): usize {
        return _.directory.sectorLen();
    }

    pub fn asBytes(): []const u8 {
        return _.directory.asBytes();
    }

    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        return _.directory.toBytes(alloc);
    }

    pub fn intoBytes(*_, alloc: std.mem.Allocator): ![]u8 {
        _.minifat.deinit(alloc);
        _.free_mini_sectors.deinit(alloc);
        _.mini_stream_sectors.deinit(alloc);
        _.minifat_sectors.deinit(alloc);
        _.shared_streams.deinit(alloc);
        return _.directory.intoBytes(alloc);
    }

    pub fn rootDirEntry(): DirEntry {
        return _.directory.rootDirEntry();
    }

    pub fn dirEntry(stream_id: u32): DirEntry {
        return _.directory.dirEntry(stream_id);
    }

    pub fn streamIdForNameChain(alloc: std.mem.Allocator, names: []const string): !u32? {
        return _.directory.streamIdForNameChain(alloc, names);
    }

    pub fn streamIdForChild(alloc: std.mem.Allocator, parent_id: u32, name: string): !u32? {
        return _.directory.streamIdForChild(alloc, parent_id, name);
    }

    /// Returns the next mini-sector ID in the MiniFAT chain, or `END_OF_CHAIN`.
    pub fn nextMiniSector(sector_id: u32): !u32 {
        const idx = sector_id as usize;
        if (idx >= _.minifat.items.len) {
            return CfbError.SectorOutOfBounds;
        }
        const next_id = _.minifat.items[idx];
        if (next_id != END_OF_CHAIN
            && (next_id > MAX_REGULAR_SECTOR || (next_id as usize) >= _.minifat.items.len))
        {
            return CfbError.InvalidMiniFatEntry;
        }
        return next_id;
    }

    /// Opens a regular sector `Chain` starting at `start_sector_id`.
    pub fn openChain(*_, alloc: std.mem.Allocator, start_sector_id: u32, init_kind: SectorInit): !Chain {
        return _.directory.openChain(alloc, start_sector_id, init_kind);
    }

    /// Opens a 64-byte `MiniChain` starting at `start_sector_id`.
    pub fn openMiniChain(*_, alloc: std.mem.Allocator, start_sector_id: u32): !MiniChain {
        return MiniChain.init(alloc, _, start_sector_id);
    }

    /// Returns `CfbError.SharedStream` if `stream_id` shares sectors with another stream.
    pub fn checkNotShared(stream_id: u32): !void {
        if (_.shared_streams.contains(stream_id)) {
            return CfbError.SharedStream;
        }
    }

    // --------------------------------------------------------------------- //
    // MiniFAT & Stream Chain Validation
    // --------------------------------------------------------------------- //

    pub fn validate(*_, alloc: std.mem.Allocator, validation: Validation): !void {
        const root_entry = _.directory.rootDirEntry();
        const root_stream_mini_sectors = root_entry.stream_len / (MINI_SECTOR_LEN as u64);
        if (root_stream_mini_sectors < (_.minifat.items.len as u64)) {
            if (validation.isStrict()) {
                return CfbError.MalformedMiniFat;
            }
            _.minifat.shrinkRetainingCapacity(root_stream_mini_sectors as usize);
        }

        let pointees: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer pointees.deinit(alloc);

        let from_sec: usize = 0;
        while (from_sec < _.minifat.items.len) : (from_sec += 1) {
            const to_sec = _.minifat.items[from_sec];
            if (to_sec <= MAX_REGULAR_SECTOR) {
                if ((to_sec as usize) >= _.minifat.items.len) {
                    if (validation.isStrict()) {
                        return CfbError.MalformedMiniFat;
                    }
                    _.minifat.items[from_sec] = END_OF_CHAIN;
                    continue;
                }
                if (pointees.contains(to_sec)) {
                    if (validation.isStrict()) {
                        return CfbError.MalformedMiniFat;
                    }
                    _.minifat.items[from_sec] = END_OF_CHAIN;
                    continue;
                }
                try pointees.put(alloc, to_sec, 1);
            }
        }

        _.free_mini_sectors.clearRetainingCapacity();
        let idx: usize = 0;
        while (idx < _.minifat.items.len) : (idx += 1) {
            if (_.minifat.items[idx] == FREE_SECTOR) {
                try _.free_mini_sectors.append(alloc, idx as u32);
            }
        }

        try _.validateStreamChains(alloc, validation);
    }

    /// Checks that no regular sector or mini-sector is claimed by more than one stream.
    fn validateStreamChains(*_, alloc: std.mem.Allocator, validation: Validation): !void {
        let claimed: std.AutoHashMapUnmanaged(u32, u32) = .empty;
        defer claimed.deinit(alloc);

        // Claim all directory sectors as owned by system (NO_STREAM).
        const dir_secs = _.directory.dirSectorIds();
        let i: usize = 0;
        while (i < dir_secs.len) : (i += 1) {
            try claimed.put(alloc, dir_secs[i], NO_STREAM);
        }

        // Claim MiniFAT chain and root mini-stream chain.
        * = try _.claimRegularChain(alloc, &claimed, NO_STREAM, _.minifat_start_sector);
        * = try _.claimRegularChain(alloc, &claimed, NO_STREAM, _.directory.rootDirEntry().start_sector);

        let claimed_mini: std.AutoHashMapUnmanaged(u32, u32) = .empty;
        defer claimed_mini.deinit(alloc);

        let stream_ids = try _.directory.reachableStreamIds(alloc);
        defer stream_ids.deinit(alloc);

        i = 0;
        while (i < stream_ids.items.len) : (i += 1) {
            const sid = stream_ids.items[i];
            const entry = _.directory.dirEntry(sid);
            if (entry.obj_type != .Stream || entry.stream_len == 0) {
                continue;
            }
            const is_mini = entry.stream_len < (MINI_STREAM_CUTOFF as u64);
            const collision: ClaimCollision? = if (is_mini)
                try _.claimMiniChain(alloc, &claimed_mini, sid, entry.start_sector)
            else
                try _.claimRegularChain(alloc, &claimed, sid, entry.start_sector);

            if (col := collision) {
                if (validation.isStrict()) {
                    return CfbError.SharedStream;
                }
                try _.shared_streams.put(alloc, sid, 1);
                if (col.other_stream_id != NO_STREAM) {
                    try _.shared_streams.put(alloc, col.other_stream_id, 1);
                }
            }
        }
    }

    fn claimRegularChain(
        alloc: std.mem.Allocator,
        claimed: *std.AutoHashMapUnmanaged(u32, u32),
        stream_id: u32,
        start_sector_id: u32,
    ): !ClaimCollision? {
        let sector_id = start_sector_id;
        while (sector_id != END_OF_CHAIN) {
            const next_id = _.directory.nextSector(sector_id) catch {
                break;
            };
            if (other := claimed.get(sector_id)) {
                return ClaimCollision{ sector_id: sector_id, other_stream_id: other };
            }
            try claimed.put(alloc, sector_id, stream_id);
            sector_id = next_id;
        }
        return null;
    }

    fn claimMiniChain(
        alloc: std.mem.Allocator,
        claimed: *std.AutoHashMapUnmanaged(u32, u32),
        stream_id: u32,
        start_sector_id: u32,
    ): !ClaimCollision? {
        let sector_id = start_sector_id;
        while (sector_id != END_OF_CHAIN) {
            const next_id = _.nextMiniSector(sector_id) catch {
                break;
            };
            if (other := claimed.get(sector_id)) {
                return ClaimCollision{ sector_id: sector_id, other_stream_id: other };
            }
            try claimed.put(alloc, sector_id, stream_id);
            sector_id = next_id;
        }
        return null;
    }

    // --------------------------------------------------------------------- //
    // Cached Mini-Stream & MiniFAT Sector Tables
    // --------------------------------------------------------------------- //

    fn ensureMiniStreamSectors(*_, alloc: std.mem.Allocator): ![]const u32 {
        if (!_.mini_stream_sectors_loaded) {
            _.mini_stream_sectors.clearRetainingCapacity();
            const start = _.directory.rootDirEntry().start_sector;
            if (start != END_OF_CHAIN) {
                let chain = try _.directory.openChain(alloc, start, .Zero);
                defer chain.deinit(alloc);
                try _.mini_stream_sectors.appendSlice(alloc, chain.sectorIds());
            }
            _.mini_stream_sectors_loaded = true;
        }
        return _.mini_stream_sectors.items;
    }

    fn ensureMinifatSectors(*_, alloc: std.mem.Allocator): ![]const u32 {
        if (!_.minifat_sectors_loaded) {
            _.minifat_sectors.clearRetainingCapacity();
            if (_.minifat_start_sector != END_OF_CHAIN) {
                let chain = try _.directory.openChain(alloc, _.minifat_start_sector, .Fat);
                defer chain.deinit(alloc);
                try _.minifat_sectors.appendSlice(alloc, chain.sectorIds());
            }
            _.minifat_sectors_loaded = true;
        }
        return _.minifat_sectors.items;
    }

    /// Reads bytes starting at `offset_within_mini_sector` inside `mini_sector`.
    /// May span consecutive mini-sectors residing in the same regular sector.
    pub fn readWithinMiniSector(
        *_,
        alloc: std.mem.Allocator,
        mini_sector: u32,
        offset_within_mini_sector: u64,
        dst: []u8,
    ): !usize {
        if (dst.len == 0) return 0;
        const per_sec = (_.directory.sectorLen() / MINI_SECTOR_LEN) as u32;
        const sec_idx = (mini_sector / per_sec) as usize;
        const mini_within_sec = mini_sector % per_sec;
        const sectors = try _.ensureMiniStreamSectors(alloc);
        if (sec_idx >= sectors.len) {
            return CfbError.SectorOutOfBounds;
        }
        const sector_id = sectors[sec_idx];
        const byte_off = (mini_within_sec as u64) * (MINI_SECTOR_LEN as u64) + offset_within_mini_sector;
        const slen = _.directory.sectorLen() as u64;
        if (byte_off >= slen) return CfbError.SectorOutOfBounds;
        const avail = (slen - byte_off) as usize;
        const n = if (dst.len < avail) dst.len else avail;
        try _.directory.readSectorBytes(sector_id, byte_off, dst[0..n]);
        return n;
    }

    /// Writes bytes starting at `offset_within_mini_sector` inside `mini_sector`.
    /// May span consecutive mini-sectors residing in the same regular sector.
    pub fn writeWithinMiniSector(
        *_,
        alloc: std.mem.Allocator,
        mini_sector: u32,
        offset_within_mini_sector: u64,
        src: []const u8,
    ): !usize {
        if (src.len == 0) return 0;
        const per_sec = (_.directory.sectorLen() / MINI_SECTOR_LEN) as u32;
        const sec_idx = (mini_sector / per_sec) as usize;
        const mini_within_sec = mini_sector % per_sec;
        const sectors = try _.ensureMiniStreamSectors(alloc);
        if (sec_idx >= sectors.len) {
            return CfbError.SectorOutOfBounds;
        }
        const sector_id = sectors[sec_idx];
        const byte_off = (mini_within_sec as u64) * (MINI_SECTOR_LEN as u64) + offset_within_mini_sector;
        const slen = _.directory.sectorLen() as u64;
        if (byte_off >= slen) return CfbError.SectorOutOfBounds;
        const avail = (slen - byte_off) as usize;
        const n = if (src.len < avail) src.len else avail;
        try _.directory.writeSectorBytes(alloc, sector_id, byte_off, src[0..n]);
        return n;
    }

    // --------------------------------------------------------------------- //
    // Mini-Sector Allocation & Freeing
    // --------------------------------------------------------------------- //

    /// Appends `count` mini-sectors to the mini-chain ending at `last_mini_sector`
    /// (or starts a new mini-chain if `last_mini_sector == END_OF_CHAIN`).
    pub fn extendMiniChainBy(
        *_,
        alloc: std.mem.Allocator,
        last_mini_sector: u32,
        count: usize,
    ): !std.ArrayList(u32) {
        let mini_sectors: std.ArrayList(u32) = .empty;
        errdefer mini_sectors.deinit(alloc);
        try mini_sectors.ensureTotalCapacity(alloc, count);

        let appended: usize = 0;
        let _idx: usize = 0;
        while (_idx < count) : (_idx += 1) {
            const id = try _.takeMiniSectorId(alloc, &appended);
            try mini_sectors.append(alloc, id);
        }

        // Write MiniFAT entries for each contiguous run of mini-sector IDs.
        let start: usize = 0;
        let run_vals: std.ArrayList(u32) = .empty;
        defer run_vals.deinit(alloc);
        while (start < mini_sectors.items.len) {
            let end = start + 1;
            while (end < mini_sectors.items.len
                && mini_sectors.items[end] == mini_sectors.items[end - 1] + 1)
            {
                end += 1;
            }
            run_vals.clearRetainingCapacity();
            let i: usize = start;
            while (i < end) : (i += 1) {
                const next_val: u32 = if (i + 1 < mini_sectors.items.len)
                    mini_sectors.items[i + 1]
                else
                    END_OF_CHAIN;
                try run_vals.append(alloc, next_val);
            }
            try _.setMinifatRun(alloc, mini_sectors.items[start], run_vals.items);
            start = end;
        }

        if (last_mini_sector != END_OF_CHAIN && count > 0) {
            try _.setMinifat(alloc, last_mini_sector, mini_sectors.items[0]);
        }
        if (appended > 0) {
            try _.appendMiniSectors(alloc, appended);
        }
        return mini_sectors;
    }

    /// Picks a free mini-sector ID or allocates a new slot at the end of the MiniFAT.
    fn takeMiniSectorId(*_, alloc: std.mem.Allocator, appended: *usize): !u32 {
        while (_.free_mini_sectors.items.len > 0) {
            const free_idx = _.free_mini_sectors.pop().?;
            if ((free_idx as usize) < _.minifat.items.len
                && _.minifat.items[free_idx as usize] == FREE_SECTOR)
            {
                _.minifat.items[free_idx as usize] = END_OF_CHAIN;
                return free_idx;
            }
        }
        const entries_per_sector = _.directory.sectorLen() / 4;
        if (_.minifat_start_sector == END_OF_CHAIN) {
            _.minifat_start_sector = try _.directory.beginChain(alloc, .Fat);
            _.minifat_sectors.clearRetainingCapacity();
            try _.minifat_sectors.append(alloc, _.minifat_start_sector);
            _.minifat_sectors_loaded = true;
            try _.directory.writeHeaderU32(60, _.minifat_start_sector);
            try _.directory.writeHeaderU32(64, 1);
        } else if ((_.minifat.items.len % entries_per_sector) == 0) {
            const secs = try _.ensureMinifatSectors(alloc);
            const last_sec = secs[secs.len - 1];
            const new_sec = try _.directory.extendChain(alloc, last_sec, .Fat);
            try _.minifat_sectors.append(alloc, new_sec);
            try _.directory.writeHeaderU32(64, _.minifat_sectors.items.len as u32);
        }
        const new_mini = _.minifat.items.len as u32;
        try _.minifat.append(alloc, END_OF_CHAIN);
        appended.* += 1;
        return new_mini;
    }

    /// Extends the root entry's mini-stream by `count` mini-sectors (allocating
    /// regular backing sectors as needed).
    fn appendMiniSectors(*_, alloc: std.mem.Allocator, count: usize): !void {
        const root = _.directory.rootDirEntry();
        const mini_start = root.start_sector;
        const mini_len = root.stream_len;
        const slen = _.directory.sectorLen() as u64;
        const new_mini_len = mini_len + ((count * MINI_SECTOR_LEN) as u64);

        let new_start = mini_start;
        if (mini_start == END_OF_CHAIN) {
            new_start = try _.directory.beginChain(alloc, .Zero);
            _.mini_stream_sectors.clearRetainingCapacity();
            try _.mini_stream_sectors.append(alloc, new_start);
            _.mini_stream_sectors_loaded = true;
        }

        while (true) {
            const cur_secs = try _.ensureMiniStreamSectors(alloc);
            if ((cur_secs.len as u64) * slen >= new_mini_len) break;
            const last_sec = cur_secs[cur_secs.len - 1];
            const added = try _.directory.extendChain(alloc, last_sec, .Zero);
            try _.mini_stream_sectors.append(alloc, added);
        }

        try _.directory.updateRootStreamLocation(alloc, new_start, new_mini_len);
    }

    /// Frees a single mini-sector, zero-wipes its 64-byte payload, and trims
    /// trailing free mini-sectors from the root mini-stream length.
    fn freeMiniSector(*_, alloc: std.mem.Allocator, mini_sector: u32): !void {
        const idx = mini_sector as usize;
        if (idx >= _.minifat.items.len || _.minifat.items[idx] == FREE_SECTOR) {
            return CfbError.InvalidMiniFatEntry;
        }
        try _.setMinifat(alloc, mini_sector, FREE_SECTOR);
        const zeros: [MINI_SECTOR_LEN]u8 = [0; MINI_SECTOR_LEN];
        * = try _.writeWithinMiniSector(alloc, mini_sector, 0, &zeros);
        try _.free_mini_sectors.append(alloc, mini_sector);

        let mini_stream_len = _.directory.rootDirEntry().stream_len;
        while (_.minifat.items.len > 0
            && _.minifat.items[_.minifat.items.len - 1] == FREE_SECTOR)
        {
            mini_stream_len -= MINI_SECTOR_LEN as u64;
            * = _.minifat.pop();
        }

        // Retain only free_mini_sectors that are still below minifat.len.
        const new_len = _.minifat.items.len;
        let write_i: usize = 0;
        let read_i: usize = 0;
        while (read_i < _.free_mini_sectors.items.len) : (read_i += 1) {
            const fid = _.free_mini_sectors.items[read_i];
            if ((fid as usize) < new_len) {
                _.free_mini_sectors.items[write_i] = fid;
                write_i += 1;
            }
        }
        _.free_mini_sectors.shrinkRetainingCapacity(write_i);

        if (mini_stream_len != _.directory.rootDirEntry().stream_len) {
            try _.directory.updateRootStreamLen(alloc, mini_stream_len);
        }
    }

    /// Frees an entire mini-sector chain starting at `start_mini_sector`.
    pub fn freeMiniChain(*_, alloc: std.mem.Allocator, start_mini_sector: u32): !void {
        let cur = start_mini_sector;
        while (cur != END_OF_CHAIN) {
            const next_id = _.minifat.items[cur as usize];
            try _.freeMiniSector(alloc, cur);
            cur = next_id;
        }
    }

    /// Terminates the mini-chain at `mini_sector` and frees all subsequent mini-sectors.
    pub fn freeMiniChainAfter(*_, alloc: std.mem.Allocator, mini_sector: u32): !void {
        const next_id = _.minifat.items[mini_sector as usize];
        try _.setMinifat(alloc, mini_sector, END_OF_CHAIN);
        try _.freeMiniChain(alloc, next_id);
    }

    fn setMinifat(*_, alloc: std.mem.Allocator, index: u32, value: u32): !void {
        if ((index as usize) == _.minifat.items.len) {
            try _.minifat.append(alloc, value);
        }
        const single: [1]u32 = [value];
        try _.setMinifatRun(alloc, index, &single);
    }

    fn setMinifatRun(*_, alloc: std.mem.Allocator, index: u32, values: []const u32): !void {
        const entries_per_sector = _.directory.sectorLen() / 4;
        let bytes: std.ArrayList(u8) = .empty;
        defer bytes.deinit(alloc);
        let done: usize = 0;
        while (done < values.len) {
            const minifat_idx = (index as usize) + done;
            const idx_in_sec = minifat_idx % entries_per_sector;
            const avail = entries_per_sector - idx_in_sec;
            const rem = values.len - done;
            const count = if (avail < rem) avail else rem;

            bytes.clearRetainingCapacity();
            try bytes.resize(alloc, count * 4);
            let k: usize = 0;
            while (k < count) : (k += 1) {
                * = writeU32LE(bytes.items, k * 4, values[done + k]);
            }
            const mf_secs = try _.ensureMinifatSectors(alloc);
            const sec_idx = minifat_idx / entries_per_sector;
            if (sec_idx >= mf_secs.len) {
                return CfbError.MalformedMiniFat;
            }
            const sector_id = mf_secs[sec_idx];
            try _.directory.writeSectorBytes(alloc, sector_id, (idx_in_sec * 4) as u64, bytes.items);
            k = 0;
            while (k < count) : (k += 1) {
                _.minifat.items[minifat_idx + k] = values[done + k];
            }
            done += count;
        }
    }

    // --------------------------------------------------------------------- //
    // Delegated Directory Operations
    // --------------------------------------------------------------------- //

    pub fn freeChain(*_, alloc: std.mem.Allocator, start_sector_id: u32): !void {
        if (start_sector_id == _.directory.rootDirEntry().start_sector) {
            _.mini_stream_sectors_loaded = false;
            _.mini_stream_sectors.clearRetainingCapacity();
        }
        if (start_sector_id == _.minifat_start_sector) {
            _.minifat_sectors_loaded = false;
            _.minifat_sectors.clearRetainingCapacity();
        }
        try _.directory.freeChain(alloc, start_sector_id);
    }

    pub fn insertDirEntry(*_, alloc: std.mem.Allocator, parent_id: u32, name: string, obj_type: ObjType): !u32 {
        return _.directory.insertDirEntry(alloc, parent_id, name, obj_type);
    }

    pub fn removeDirEntry(*_, alloc: std.mem.Allocator, parent_id: u32, name: string): !void {
        try _.directory.removeDirEntry(alloc, parent_id, name);
    }

    pub fn updateStreamLocation(*_, alloc: std.mem.Allocator, stream_id: u32, start_sector: u32, stream_len: u64): !void {
        try _.directory.updateStreamLocation(alloc, stream_id, start_sector, stream_len);
    }

    pub fn updateClsid(*_, alloc: std.mem.Allocator, stream_id: u32, clsid: Uuid16): !void {
        try _.directory.updateClsid(alloc, stream_id, clsid);
    }

    pub fn updateStateBits(*_, alloc: std.mem.Allocator, stream_id: u32, bits: u32): !void {
        try _.directory.updateStateBits(alloc, stream_id, bits);
    }

    pub fn updateCreatedTime(*_, alloc: std.mem.Allocator, stream_id: u32, ts: Timestamp): !void {
        try _.directory.updateCreatedTime(alloc, stream_id, ts);
    }

    pub fn updateModifiedTime(*_, alloc: std.mem.Allocator, stream_id: u32, ts: Timestamp): !void {
        try _.directory.updateModifiedTime(alloc, stream_id, ts);
    }

    pub fn updateMetadata(
        *_,
        alloc: std.mem.Allocator,
        stream_id: u32,
        state_bits: u32,
        clsid: Uuid16,
        creation_time: Timestamp,
        modified_time: Timestamp,
    ): !void {
        try _.directory.updateMetadata(alloc, stream_id, state_bits, clsid, creation_time, modified_time);
    }

    pub fn flush(*_): !void {
        try _.directory.flush();
    }
}

// ========================================================================= //
// MiniChain (64-byte Mini-Sector Chain Reader / Writer / Seeker)
// ========================================================================= //

/// A seekable, readable, writable view over a MiniFAT-linked chain of 64-byte mini-sectors.
pub struct MiniChain {
    minialloc: *MiniAllocator,
    sector_ids: std.ArrayList(u32),
    offset_from_start: u64,

    /// Walks the MiniFAT starting from `start_sector_id` and constructs a `MiniChain`.
    pub static fn init(
        alloc: std.mem.Allocator,
        minialloc: *MiniAllocator,
        start_sector_id: u32,
    ): !MiniChain {
        let ids: std.ArrayList(u32) = .empty;
        errdefer ids.deinit(alloc);
        let cur = start_sector_id;
        let seen: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer seen.deinit(alloc);
        while (cur != END_OF_CHAIN) {
            if (seen.contains(cur)) {
                return CfbError.LoopInChain;
            }
            try seen.put(alloc, cur, 1);
            try ids.append(alloc, cur);
            cur = try minialloc.nextMiniSector(cur);
        }
        return MiniChain{
            minialloc: minialloc,
            sector_ids: ids,
            offset_from_start: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sector_ids.deinit(alloc);
    }

    pub fn startSectorId(): u32 {
        if (_.sector_ids.items.len == 0) return END_OF_CHAIN;
        return _.sector_ids.items[0];
    }

    pub fn sectorIds(): []const u32 {
        return _.sector_ids.items;
    }

    pub fn numSectors(): usize {
        return _.sector_ids.items.len;
    }

    pub fn len(): u64 {
        return (MINI_SECTOR_LEN as u64) * (_.sector_ids.items.len as u64);
    }

    /// Counts how many consecutive mini-sectors starting at `index` reside
    /// contiguously within the same regular sector.
    fn runLen(index: usize, offset_within_sector: u64, wanted: usize): usize {
        const mlen = MINI_SECTOR_LEN as u64;
        const per_sec = (_.minialloc.sectorLen() / MINI_SECTOR_LEN) as u32;
        const first = _.sector_ids.items[index];
        let run: usize = 1;
        while (index + run < _.sector_ids.items.len
            && _.sector_ids.items[index + run] == _.sector_ids.items[index + run - 1] + 1
            && (_.sector_ids.items[index + run] / per_sec) == (first / per_sec)
            && (run as u64) * mlen - offset_within_sector < (wanted as u64))
        {
            run += 1;
        }
        return run;
    }

    fn extendBy(*_, alloc: std.mem.Allocator, count: usize): !void {
        const last_id: u32 = if (_.sector_ids.items.len > 0)
            _.sector_ids.items[_.sector_ids.items.len - 1]
        else
            END_OF_CHAIN;
        let new_ids = try _.minialloc.extendMiniChainBy(alloc, last_id, count);
        defer new_ids.deinit(alloc);
        try _.sector_ids.appendSlice(alloc, new_ids.items);
    }

    /// Resizes this mini-chain to hold `new_len` bytes (`< MINI_STREAM_CUTOFF`).
    pub fn setLen(*_, alloc: std.mem.Allocator, new_len: u64): !void {
        const mlen = MINI_SECTOR_LEN as u64;
        const new_num_sectors: usize = if (new_len == 0)
            0
        else
            divCeilU64(new_len, mlen) as usize;
        if (new_num_sectors == 0) {
            if (_.sector_ids.items.len > 0) {
                try _.minialloc.freeMiniChain(alloc, _.sector_ids.items[0]);
                _.sector_ids.clearRetainingCapacity();
            }
        } else if (new_num_sectors <= _.sector_ids.items.len) {
            if (new_num_sectors < _.sector_ids.items.len) {
                try _.minialloc.freeMiniChainAfter(alloc, _.sector_ids.items[new_num_sectors - 1]);
                _.sector_ids.shrinkRetainingCapacity(new_num_sectors);
            }
            try _.zeroTail(alloc, new_len);
        } else {
            try _.extendBy(alloc, new_num_sectors - _.sector_ids.items.len);
        }
    }

    /// Zeroes bytes from `offset` to the end of the mini-sector containing it.
    pub fn zeroTail(*_, alloc: std.mem.Allocator, offset: u64): !void {
        const mlen = MINI_SECTOR_LEN as u64;
        const off_in_sec = offset % mlen;
        if (off_in_sec == 0) return;
        const sec_idx = (offset / mlen) as usize;
        if (sec_idx >= _.sector_ids.items.len) return;
        const sector_id = _.sector_ids.items[sec_idx];
        const zero_len = (mlen - off_in_sec) as usize;
        const zeros: [MINI_SECTOR_LEN]u8 = [0; MINI_SECTOR_LEN];
        * = try _.minialloc.writeWithinMiniSector(alloc, sector_id, off_in_sec, zeros[0..zero_len]);
    }

    /// Frees all mini-sectors in this chain.
    pub fn free(*_, alloc: std.mem.Allocator): !void {
        const start = _.startSectorId();
        _.sector_ids.clearRetainingCapacity();
        _.sector_ids.deinit(alloc);
        try _.minialloc.freeMiniChain(alloc, start);
    }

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

    pub fn read(*_, alloc: std.mem.Allocator, buf: []u8): !usize {
        const total_len = _.len();
        if (_.offset_from_start >= total_len || buf.len == 0) {
            return 0;
        }
        const remaining = total_len - _.offset_from_start;
        let max_len: usize = if ((buf.len as u64) < remaining) buf.len else (remaining as usize);
        const mlen = MINI_SECTOR_LEN as u64;
        const sec_idx = (_.offset_from_start / mlen) as usize;
        const sector_id = _.sector_ids.items[sec_idx];
        const off_in_sec = _.offset_from_start % mlen;
        const run = _.runLen(sec_idx, off_in_sec, max_len);
        const run_bytes = ((run as u64) * mlen - off_in_sec) as usize;
        if (run_bytes < max_len) max_len = run_bytes;
        const n = try _.minialloc.readWithinMiniSector(alloc, sector_id, off_in_sec, buf[0..max_len]);
        _.offset_from_start += n as u64;
        return n;
    }

    pub fn readExact(*_, alloc: std.mem.Allocator, buf: []u8): !void {
        let done: usize = 0;
        while (done < buf.len) {
            const n = try _.read(alloc, buf[done..buf.len]);
            if (n == 0) return CfbError.UnexpectedEof;
            done += n;
        }
    }

    pub fn write(*_, alloc: std.mem.Allocator, buf: []const u8): !usize {
        if (buf.len == 0) return 0;
        const total_len = _.len();
        const mlen = MINI_SECTOR_LEN as u64;
        const end = _.offset_from_start + (buf.len as u64);
        if (end > total_len) {
            const count = divCeilU64(end - total_len, mlen) as usize;
            try _.extendBy(alloc, count);
        }
        const sec_idx = (_.offset_from_start / mlen) as usize;
        const sector_id = _.sector_ids.items[sec_idx];
        const off_in_sec = _.offset_from_start % mlen;
        const run = _.runLen(sec_idx, off_in_sec, buf.len);
        const run_bytes = ((run as u64) * mlen - off_in_sec) as usize;
        const max_len = if (buf.len < run_bytes) buf.len else run_bytes;
        const n = try _.minialloc.writeWithinMiniSector(alloc, sector_id, off_in_sec, buf[0..max_len]);
        _.offset_from_start += n as u64;
        return n;
    }

    pub fn writeAll(*_, alloc: std.mem.Allocator, buf: []const u8): !void {
        let done: usize = 0;
        while (done < buf.len) {
            const n = try _.write(alloc, buf[done..buf.len]);
            if (n == 0) return CfbError.UnexpectedEof;
            done += n;
        }
    }

    pub fn flush(*_): !void {
        try _.minialloc.flush();
    }
}
