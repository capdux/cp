// Top-level CompoundFile and OpenOptions implementation tying together
// Header, Sectors, Allocator, Directory, MiniAllocator, Entries, and Stream.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { readU32LE, writeU32LE } from "cap:bin";
import {
    HEADER_LEN,
    DIR_ENTRY_LEN,
    NUM_DIFAT_ENTRIES_IN_HEADER,
    MINI_STREAM_CUTOFF,
    MAX_REGULAR_SECTOR,
    DIFAT_SECTOR,
    FAT_SECTOR,
    END_OF_CHAIN,
    FREE_SECTOR,
    ROOT_STREAM_ID,
    NO_STREAM,
    DEFAULT_STREAM_MAX_BUFFER_SIZE,
    CfbError,
    ObjType,
    Version,
    Validation,
    Uuid16,
} from "./consts.cp";
import { Header, Timestamp } from "./header.cp";
import {
    nameChainFromPath,
    pathFromNameChain,
    joinPath,
} from "./path.cp";
import { DirEntry, Entry, Entries, EntriesOrder } from "./direntry.cp";
import { Sectors, Allocator } from "./sector.cp";
import { Directory } from "./directory.cp";
import { MiniAllocator } from "./minialloc.cp";
import { Stream } from "./stream.cp";

// ========================================================================= //
// Internal Traversal Helpers
// ========================================================================= //

struct WalkFrame {
    parent_path: []u8,
    stream_id: u32,
    visit_siblings: bool,
}

struct StreamParentPair {
    stream_id: u32,
    parent_id: u32,
}

// ========================================================================= //
// OpenOptions
// ========================================================================= //

/// Configuration options for opening or creating a `CompoundFile`.
pub struct OpenOptions {
    max_buffer_size: usize,
    validation: Validation,

    /// Creates a new `OpenOptions` with default settings (Permissive validation, 1 MiB buffer cap).
    pub static fn init(): OpenOptions {
        return OpenOptions{
            max_buffer_size: DEFAULT_STREAM_MAX_BUFFER_SIZE,
            validation: .Permissive,
        };
    }

    /// Sets the maximum internal buffer size for opened streams.
    pub fn withMaxBufferSize(*_, size: usize): OpenOptions {
        _.max_buffer_size = size;
        return _.*;
    }

    /// Enables strict MS-CFB specification validation when opening files.
    pub fn withStrict(*_): OpenOptions {
        _.validation = .Strict;
        return _.*;
    }

    /// Opens an existing compound file from raw bytes using these options.
    pub fn open(alloc: std.mem.Allocator, data: []const u8): !CompoundFile {
        return CompoundFile.openInternal(alloc, data, _.validation, _.max_buffer_size);
    }

    /// Creates a new empty V4 compound file using these options.
    pub fn create(alloc: std.mem.Allocator): !CompoundFile {
        return CompoundFile.createWithVersionAndOptions(alloc, .V4, _.max_buffer_size);
    }

    /// Creates a new empty compound file with the specified `ver` using these options.
    pub fn createWithVersion(alloc: std.mem.Allocator, ver: Version): !CompoundFile {
        return CompoundFile.createWithVersionAndOptions(alloc, ver, _.max_buffer_size);
    }
}

// ========================================================================= //
// CompoundFile
// ========================================================================= //

/// A Microsoft Compound File Binary (CFB / OLE2 structured storage) archive
/// backed by an in-memory byte buffer.
pub struct CompoundFile {
    alloc: std.mem.Allocator,
    minialloc: MiniAllocator,
    max_buffer_size: usize,

    // --------------------------------------------------------------------- //
    // Constructors & Lifecycle
    // --------------------------------------------------------------------- //

    /// Creates a new, empty V4 compound file in memory.
    pub static fn create(alloc: std.mem.Allocator): !CompoundFile {
        return CompoundFile.createWithVersionAndOptions(alloc, .V4, DEFAULT_STREAM_MAX_BUFFER_SIZE);
    }

    /// Creates a new, empty compound file of the given CFB `ver` (V3 or V4).
    pub static fn createWithVersion(alloc: std.mem.Allocator, ver: Version): !CompoundFile {
        return CompoundFile.createWithVersionAndOptions(alloc, ver, DEFAULT_STREAM_MAX_BUFFER_SIZE);
    }

    /// Creates a new, empty compound file of the given `ver` and stream buffer cap.
    pub static fn createWithVersionAndOptions(
        alloc: std.mem.Allocator,
        ver: Version,
        max_buffer_size: usize,
    ): !CompoundFile {
        const sector_len = ver.sectorLen();
        const total_len = 3 * sector_len;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        try buf.resize(alloc, total_len);
        let i: usize = 0;
        while (i < total_len) : (i += 1) {
            buf.items[i] = 0;
        }

        // Sector -1 (bytes 0..sector_len): Header (+ zero padding for V4).
        const header = Header.initDefault(ver);
        try header.writeTo(buf.items[0..HEADER_LEN]);

        // Sector 0 (bytes sector_len..2*sector_len): Initial FAT sector.
        let fat = ManagedVec<u32>.init(alloc);
        try fat.push(FAT_SECTOR);
        try fat.push(END_OF_CHAIN);

        const fat_off = sector_len;
        const fat_entries_per_sector = sector_len / 4;
        i = 0;
        while (i < fat_entries_per_sector) : (i += 1) {
            const val: u32 = if (i < fat.items.len) fat.items[i] else FREE_SECTOR;
            * = writeU32LE(buf.items, fat_off + i * 4, val);
        }

        let difat = ManagedVec<u32>.init(alloc);
        try difat.push(0);

        const difat_sector_ids: std.ArrayList(u32) = .empty;

        // Sector 1 (bytes 2*sector_len..3*sector_len): Initial Directory sector.
        const dir_off = 2 * sector_len;
        let root_entry = try DirEntry.emptyRootEntry(alloc);
        try root_entry.writeTo(buf.items, dir_off);
        const unalloc = DirEntry.unallocated();
        const entries_per_sec = ver.dirEntriesPerSector();
        i = 1;
        while (i < entries_per_sec) : (i += 1) {
            try unalloc.writeTo(buf.items, dir_off + i * DIR_ENTRY_LEN);
        }

        let dir_entries = ManagedVec<DirEntry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < dir_entries.items.len) : (k += 1) {
                dir_entries.items[k].deinit(alloc);
            }
            dir_entries.deinit();
        }
        try dir_entries.push(root_entry);

        const sectors = try Sectors.initOwned(ver, buf);
        const allocator = try Allocator.init(alloc, sectors, difat_sector_ids, difat, fat, .Strict);
        const directory = try Directory.init(alloc, allocator, dir_entries, 1, .Strict);
        const minifat: std.ArrayList(u32) = .empty;
        const minialloc = try MiniAllocator.init(alloc, directory, minifat, END_OF_CHAIN, .Strict);

        return CompoundFile{
            alloc: alloc,
            minialloc: minialloc,
            max_buffer_size: max_buffer_size,
        };
    }

    /// Opens an existing compound file from raw bytes using Permissive validation.
    pub static fn open(alloc: std.mem.Allocator, data: []const u8): !CompoundFile {
        return CompoundFile.openInternal(alloc, data, .Permissive, DEFAULT_STREAM_MAX_BUFFER_SIZE);
    }

    /// Opens an existing compound file from raw bytes using Strict MS-CFB validation.
    pub static fn openStrict(alloc: std.mem.Allocator, data: []const u8): !CompoundFile {
        return CompoundFile.openInternal(alloc, data, .Strict, DEFAULT_STREAM_MAX_BUFFER_SIZE);
    }

    /// Opens an existing compound file from raw bytes with custom `OpenOptions`.
    pub static fn openWithOptions(
        alloc: std.mem.Allocator,
        data: []const u8,
        opts: OpenOptions,
    ): !CompoundFile {
        return CompoundFile.openInternal(alloc, data, opts.validation, opts.max_buffer_size);
    }

    /// Internal full binary parser for MS-CFB files (V3 and V4).
    pub static fn openInternal(
        alloc: std.mem.Allocator,
        data: []const u8,
        validation: Validation,
        max_buffer_size: usize,
    ): !CompoundFile {
        const inner_len = data.len as u64;
        if (inner_len < (HEADER_LEN as u64)) {
            return CfbError.FileTooSmall;
        }

        // 1. Parse and validate the 512-byte header.
        const header = try Header.readFrom(data, validation);
        const sector_len = header.version.sectorLen();
        if (inner_len > ((MAX_REGULAR_SECTOR as u64) + 1) * (sector_len as u64)) {
            return CfbError.FileTooLarge;
        }
        if (inner_len < (sector_len as u64)) {
            return CfbError.FileTooSmall;
        }

        let sectors = try Sectors.initFromBytes(alloc, header.version, data);
        let sectors_owned = true;
        errdefer {
            if (sectors_owned) sectors.deinit(alloc);
        }
        const num_sectors = sectors.numSectors();

        const entries_per_sector = sector_len / 4;
        let sector_buf = try unsafe { alloc.alloc(u8, sector_len) };
        defer { unsafe { alloc.free(sector_buf); } }

        // 2. Read DIFAT (109 header entries + linked DIFAT sectors).
        let difat: std.ArrayList(u32) = .empty;
        let difat_owned = true;
        errdefer {
            if (difat_owned) difat.deinit(alloc);
        }
        try difat.appendSlice(alloc, &header.initial_difat_entries);

        let seen_difat: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer seen_difat.deinit(alloc);
        let difat_sector_ids = ManagedVec<u32>.init(alloc);
        let difat_ids_owned = true;
        errdefer {
            if (difat_ids_owned) difat_sector_ids.deinit();
        }

        let current_difat_sector = header.first_difat_sector;
        while (current_difat_sector != END_OF_CHAIN && current_difat_sector != FREE_SECTOR) {
            if (current_difat_sector > MAX_REGULAR_SECTOR) {
                return CfbError.InvalidDifatEntry;
            }
            if (current_difat_sector >= num_sectors) {
                return CfbError.SectorOutOfBounds;
            }
            if (seen_difat.contains(current_difat_sector)) {
                return CfbError.DuplicateSector;
            }
            try seen_difat.put(alloc, current_difat_sector, 1);
            try difat_sector_ids.push(current_difat_sector);

            try sectors.readSectorBytes(current_difat_sector, 0, sector_buf);
            let k: usize = 0;
            while (k < (entries_per_sector - 1)) : (k += 1) {
                const next_fat = readU32LE(sector_buf, k * 4) ?? return CfbError.UnexpectedEof;
                if (next_fat != FREE_SECTOR && next_fat > MAX_REGULAR_SECTOR) {
                    return CfbError.InvalidDifatEntry;
                }
                try difat.append(alloc, next_fat);
            }
            current_difat_sector = readU32LE(sector_buf, (entries_per_sector - 1) * 4) ?? return CfbError.UnexpectedEof;
            if (validation.isStrict() && current_difat_sector == FREE_SECTOR) {
                return CfbError.InvalidDifatEntry;
            }
        }

        if (validation.isStrict() && (header.num_difat_sectors as usize) != difat_sector_ids.items.len) {
            return CfbError.MalformedHeader;
        }

        // Permissive: strip erroneous trailing zero padding in extra DIFAT sectors.
        if (!validation.isStrict()) {
            while (difat.items.len > NUM_DIFAT_ENTRIES_IN_HEADER
                && difat.items.len > (header.num_fat_sectors as usize)
                && difat.items[difat.items.len - 1] == 0)
            {
                * = difat.pop();
            }
        }
        while (difat.items.len > 0 && difat.items[difat.items.len - 1] == FREE_SECTOR) {
            * = difat.pop();
        }
        if (validation.isStrict() && (header.num_fat_sectors as usize) != difat.items.len) {
            return CfbError.MalformedHeader;
        }

        // 3. Read FAT sectors listed in DIFAT.
        let fat = ManagedVec<u32>.init(alloc);
        let fat_owned = true;
        errdefer {
            if (fat_owned) fat.deinit();
        }
        let seen_fat: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer seen_fat.deinit(alloc);

        let i: usize = 0;
        while (i < difat.items.len) : (i += 1) {
            const sector_index = difat.items[i];
            if (sector_index >= num_sectors) {
                return CfbError.SectorOutOfBounds;
            }
            if (seen_fat.contains(sector_index)) {
                if (sector_index == 0 && !validation.isStrict()) {
                    continue;
                }
                return CfbError.DuplicateSector;
            }
            try seen_fat.put(alloc, sector_index, 1);
            try sectors.readSectorBytes(sector_index, 0, sector_buf);
            let k: usize = 0;
            while (k < entries_per_sector) : (k += 1) {
                const fat_val = readU32LE(sector_buf, k * 4) ?? return CfbError.UnexpectedEof;
                try fat.push(fat_val);
            }
        }

        // Strip trailing padding past EOF.
        if (!validation.isStrict()) {
            while (fat.items.len > (num_sectors as usize)) {
                const last = fat.items[fat.items.len - 1];
                if (last == 0 || last == DIFAT_SECTOR || last == FAT_SECTOR || last == FREE_SECTOR) {
                    * = fat.pop();
                } else {
                    break;
                }
            }
        }
        while (fat.items.len > (num_sectors as usize)
            && fat.items[fat.items.len - 1] == FREE_SECTOR)
        {
            * = fat.pop();
        }
        while (fat.items.len < (num_sectors as usize)) {
            try fat.push(FREE_SECTOR);
        }

        sectors_owned = false;
        difat_ids_owned = false;
        difat_owned = false;
        fat_owned = false;

        let allocator = try Allocator.init(alloc, sectors, difat_sector_ids, difat, fat, validation);
        let alloc_owned = true;
        errdefer {
            if (alloc_owned) allocator.deinit(alloc);
        }

        // 4. Read Directory chain.
        let dir_entries = ManagedVec<DirEntry>.init(alloc);
        let dir_entries_owned = true;
        errdefer {
            if (dir_entries_owned) {
                let k: usize = 0;
                while (k < dir_entries.items.len) : (k += 1) {
                    dir_entries.items[k].deinit(alloc);
                }
                dir_entries.deinit();
            }
        }

        let seen_dir: std.AutoHashMapUnmanaged(u32, u8) = .empty;
        defer seen_dir.deinit(alloc);
        let current_dir_sector = header.first_dir_sector;
        let dir_sector_count: u32 = 1;
        const entries_per_dir_sec = header.version.dirEntriesPerSector();

        while (current_dir_sector != END_OF_CHAIN) {
            if (validation.isStrict()
                && header.version == .V4
                && dir_sector_count > header.num_dir_sectors)
            {
                return CfbError.MalformedDirectory;
            }
            if (current_dir_sector > MAX_REGULAR_SECTOR) {
                return CfbError.MalformedDirectory;
            }
            if (current_dir_sector >= num_sectors) {
                return CfbError.SectorOutOfBounds;
            }
            if (seen_dir.contains(current_dir_sector)) {
                return CfbError.DuplicateSector;
            }
            try seen_dir.put(alloc, current_dir_sector, 1);

            try allocator.readSectorBytes(current_dir_sector, 0, sector_buf);
            let slot: usize = 0;
            while (slot < entries_per_dir_sec) : (slot += 1) {
                const de = try DirEntry.readFrom(
                    alloc,
                    sector_buf,
                    slot * DIR_ENTRY_LEN,
                    header.version,
                    validation,
                );
                try dir_entries.push(de);
            }
            current_dir_sector = try allocator.next(current_dir_sector);
            dir_sector_count += 1;
        }

        alloc_owned = false;
        dir_entries_owned = false;

        let directory = try Directory.init(alloc, allocator, dir_entries, header.first_dir_sector, validation);
        let dir_owned = true;
        errdefer {
            if (dir_owned) directory.deinit(alloc);
        }

        // 5. Read MiniFAT chain.
        let minifat = ManagedVec<u32>.init(alloc);
        let minifat_owned = true;
        errdefer {
            if (minifat_owned) minifat.deinit();
        }
        {
            let chain = try directory.openChain(alloc, header.first_minifat_sector, .Fat);
            defer chain.deinit(alloc);
            if (validation.isStrict() && (header.num_minifat_sectors as usize) != chain.numSectors()) {
                return CfbError.MalformedMiniFat;
            }
            const total_mf_bytes = chain.len() as usize;
            if (total_mf_bytes > 0) {
                let mf_buf = try unsafe { alloc.alloc(u8, total_mf_bytes) };
                defer { unsafe { alloc.free(mf_buf); } }
                try chain.readExact(mf_buf);
                const num_entries = total_mf_bytes / 4;
                let k: usize = 0;
                while (k < num_entries) : (k += 1) {
                    const mf_val = readU32LE(mf_buf, k * 4) ?? return CfbError.UnexpectedEof;
                    try minifat.push(mf_val);
                }
                while (minifat.items.len > 0 && minifat.items[minifat.items.len - 1] == FREE_SECTOR) {
                    * = minifat.pop();
                }
            }
        }

        dir_owned = false;
        minifat_owned = false;

        const minialloc = try MiniAllocator.init(
            alloc,
            directory,
            minifat,
            header.first_minifat_sector,
            validation,
        );

        return CompoundFile{
            alloc: alloc,
            minialloc: minialloc,
            max_buffer_size: max_buffer_size,
        };
    }

    /// Releases all resources owned by this `CompoundFile`.
    pub fn deinit(*_) {
        _.minialloc.deinit(_.alloc);
    }

    // --------------------------------------------------------------------- //
    // Inspection & Serialization
    // --------------------------------------------------------------------- //

    /// Returns the CFB format version (`Version.V3` or `Version.V4`).
    pub fn version(): Version {
        return _.minialloc.version();
    }

    /// Returns a read-only view of the raw serialized CFB bytes.
    pub fn asBytes(): []const u8 {
        return _.minialloc.asBytes();
    }

    /// Copies the raw serialized CFB bytes into a newly allocated buffer.
    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        return _.minialloc.toBytes(alloc);
    }

    /// Consumes this `CompoundFile` and returns its owned raw byte buffer.
    pub fn intoInner(*_): ![]u8 {
        return _.minialloc.intoBytes(_.alloc);
    }

    /// Returns metadata for the root storage object (`"/"`).
    pub fn rootEntry(alloc: std.mem.Allocator): !Entry {
        const root = _.minialloc.rootDirEntry();
        const root_path = try unsafe { alloc.dupe(u8, "/") };
        errdefer { unsafe { alloc.free(root_path); } }
        return Entry.fromDirEntry(alloc, &root, root_path);
    }

    /// Returns metadata for the storage or stream object at `path`.
    pub fn entry(alloc: std.mem.Allocator, path: string): !Entry {
        let names = try nameChainFromPath(alloc, path);
        defer names.deinit(alloc);
        const canon_path = try pathFromNameChain(alloc, names.items);
        errdefer { unsafe { alloc.free(canon_path); } }
        const stream_id = (try _.minialloc.streamIdForNameChain(alloc, names.items)) ?? return CfbError.NotFound;
        const de = _.minialloc.dirEntry(stream_id);
        return Entry.fromDirEntry(alloc, &de, canon_path);
    }

    /// Returns true if a storage or stream exists at `path`.
    pub fn exists(path: string): bool {
        let names = nameChainFromPath(_.alloc, path) catch return false;
        defer names.deinit(_.alloc);
        const id = _.minialloc.streamIdForNameChain(_.alloc, names.items) catch return false;
        return id != null;
    }

    /// Returns true if a stream exists at `path`.
    pub fn isStream(path: string): bool {
        let names = nameChainFromPath(_.alloc, path) catch return false;
        defer names.deinit(_.alloc);
        const id_opt = _.minialloc.streamIdForNameChain(_.alloc, names.items) catch return false;
        if (sid := id_opt) {
            return _.minialloc.dirEntry(sid).obj_type == .Stream;
        }
        return false;
    }

    /// Returns true if a storage (including root) exists at `path`.
    pub fn isStorage(path: string): bool {
        let names = nameChainFromPath(_.alloc, path) catch return false;
        defer names.deinit(_.alloc);
        const id_opt = _.minialloc.streamIdForNameChain(_.alloc, names.items) catch return false;
        if (sid := id_opt) {
            return _.minialloc.dirEntry(sid).obj_type != .Stream;
        }
        return false;
    }

    // --------------------------------------------------------------------- //
    // Directory Traversal (readRootStorage, readStorage, walk, walkStorage)
    // --------------------------------------------------------------------- //

    /// Returns an `Entries` iterator over the immediate children of the root storage.
    pub fn readRootStorage(alloc: std.mem.Allocator): !Entries {
        const start = _.minialloc.rootDirEntry().child;
        return _.collectEntries(alloc, .Nonrecursive, "/", start);
    }

    /// Returns an `Entries` iterator over the immediate children of the storage at `path`.
    pub fn readStorage(alloc: std.mem.Allocator, path: string): !Entries {
        let names = try nameChainFromPath(alloc, path);
        defer names.deinit(alloc);
        const canon_path = try pathFromNameChain(alloc, names.items);
        defer { unsafe { alloc.free(canon_path); } }
        const stream_id = (try _.minialloc.streamIdForNameChain(alloc, names.items)) ?? return CfbError.NotFound;
        const de = _.minialloc.dirEntry(stream_id);
        if (de.obj_type == .Stream) {
            return CfbError.NotAStorage;
        }
        return _.collectEntries(alloc, .Nonrecursive, canon_path, de.child);
    }

    /// Returns a preorder `Entries` iterator over all entries in the compound file,
    /// starting from and including the root entry (`"/"`).
    pub fn walk(alloc: std.mem.Allocator): !Entries {
        return _.collectEntries(alloc, .Preorder, "/", ROOT_STREAM_ID);
    }

    /// Returns a preorder `Entries` iterator over the subtree rooted at `path`
    /// (including `path` itself).
    pub fn walkStorage(alloc: std.mem.Allocator, path: string): !Entries {
        let names = try nameChainFromPath(alloc, path);
        defer names.deinit(alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(alloc, names.items)) ?? return CfbError.NotFound;
        const parent_slice: []const string = if (names.items.len > 0)
            names.items[0 .. names.items.len - 1]
        else
            names.items;
        const parent_path = try pathFromNameChain(alloc, parent_slice);
        defer { unsafe { alloc.free(parent_path); } }
        return _.collectEntries(alloc, .Preorder, parent_path, stream_id);
    }

    fn stackLeftSpine(
        alloc: std.mem.Allocator,
        stack: *std.ArrayList(WalkFrame),
        parent_path: string,
        start_id: u32,
    ): !void {
        let cur = start_id;
        while (cur != NO_STREAM) {
            const pcopy = try unsafe { alloc.dupe(u8, parent_path) };
            try stack.append(alloc, WalkFrame{
                parent_path: pcopy,
                stream_id: cur,
                visit_siblings: true,
            });
            cur = _.minialloc.dirEntry(cur).left_sibling;
        }
    }

    fn collectEntries(
        alloc: std.mem.Allocator,
        order: EntriesOrder,
        base_parent_path: string,
        start_id: u32,
    ): !Entries {
        let result = ManagedVec<Entry>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < result.items.len) : (k += 1) {
                result.items[k].deinit(alloc);
            }
            result.deinit();
        }
        let stack: std.ArrayList(WalkFrame) = .empty;
        defer {
            let k: usize = 0;
            while (k < stack.items.len) : (k += 1) {
                unsafe { alloc.free(stack.items[k].parent_path); }
            }
            stack.deinit(alloc);
        }

        switch (order) {
            .Nonrecursive => {
                try _.stackLeftSpine(alloc, &stack, base_parent_path, start_id);
            },
            .Preorder => {
                const pcopy = try unsafe { alloc.dupe(u8, base_parent_path) };
                try stack.append(alloc, WalkFrame{
                    parent_path: pcopy,
                    stream_id: start_id,
                    visit_siblings: false,
                });
            },
        }

        while (stack.items.len > 0) {
            const frame = stack.pop().?;
            defer { unsafe { alloc.free(frame.parent_path); } }
            const de = _.minialloc.dirEntry(frame.stream_id);
            const full_path = if (de.obj_type == .Root)
                try unsafe { alloc.dupe(u8, "/") }
            else
                try joinPath(alloc, frame.parent_path, de.name);
            errdefer { unsafe { alloc.free(full_path); } }

            if (frame.visit_siblings && de.right_sibling != NO_STREAM) {
                try _.stackLeftSpine(alloc, &stack, frame.parent_path, de.right_sibling);
            }
            if (order == .Preorder && de.obj_type != .Stream && de.child != NO_STREAM) {
                try _.stackLeftSpine(alloc, &stack, full_path, de.child);
            }

            const entry_item = try Entry.fromDirEntry(alloc, &de, full_path);
            try result.push(entry_item);
        }

        return Entries.fromList(alloc, result);
    }

    // --------------------------------------------------------------------- //
    // Storage Creation & Removal
    // --------------------------------------------------------------------- //

    fn parentStorageId(names: []const string): !u32 {
        const parent_id = (try _.minialloc.streamIdForNameChain(_.alloc, names)) ?? return CfbError.NotFound;
        if (_.minialloc.dirEntry(parent_id).obj_type == .Stream) {
            return CfbError.NotAStorage;
        }
        return parent_id;
    }

    /// Creates a new, empty storage object at `path`. The parent storage must exist.
    pub fn createStorage(*_, path: string): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        if ((try _.minialloc.streamIdForNameChain(_.alloc, names.items)) != null) {
            return CfbError.AlreadyExists;
        }
        if (names.items.len == 0) {
            return CfbError.AlreadyExists;
        }
        const name = names.pop().?;
        const parent_id = try _.parentStorageId(names.items);
        * = try _.minialloc.insertDirEntry(_.alloc, parent_id, name, .Storage);
    }

    /// Recursively creates a storage at `path` and any missing parent storages.
    pub fn createStorageAll(*_, path: string): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        let length: usize = 1;
        while (length < (names.items.len + 1)) : (length += 1) {
            const prefix = try pathFromNameChain(_.alloc, names.items[0..length]);
            defer { unsafe { _.alloc.free(prefix); } }
            if (_.isStorage(prefix)) continue;
            try _.createStorage(prefix);
        }
    }

    /// Removes the empty storage object at `path`.
    pub fn removeStorage(*_, path: string): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        const de = _.minialloc.dirEntry(stream_id);
        if (de.obj_type == .Root) return CfbError.CannotRemoveRoot;
        if (de.obj_type == .Stream) return CfbError.NotAStorage;
        if (de.child != NO_STREAM) return CfbError.StorageNotEmpty;
        const name = names.pop().?;
        const parent_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        try _.minialloc.removeDirEntry(_.alloc, parent_id, name);
    }

    /// Recursively removes the storage at `path` and all of its descendants.
    /// When called on `"/"`, removes all children while keeping the root storage.
    pub fn removeStorageAll(*_, path: string): !void {
        let entries = try _.walkStorage(_.alloc, path);
        defer entries.deinit();
        let idx = entries.items.items.len;
        while (idx > 0) {
            idx -= 1;
            const item = &entries.items.items[idx];
            if (item.isStream()) {
                try _.removeStream(item.path());
            } else if (!item.isRoot()) {
                try _.removeStorage(item.path());
            }
        }
    }

    // --------------------------------------------------------------------- //
    // Stream Open, Create, Remove & Convenience I/O
    // --------------------------------------------------------------------- //

    /// Opens an existing stream at `path` for reading, writing, and seeking.
    pub fn openStream(*_, path: string): !Stream {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        if (_.minialloc.dirEntry(stream_id).obj_type != .Stream) {
            return CfbError.NotAStream;
        }
        return Stream.init(_.alloc, &_.minialloc, stream_id, _.max_buffer_size);
    }

    /// Creates a new empty stream at `path`, truncating and replacing any existing stream.
    pub fn createStream(*_, path: string): !Stream {
        return _.createStreamInternal(path, true);
    }

    /// Creates a new empty stream at `path`, failing with `AlreadyExists` if one already exists.
    pub fn createNewStream(*_, path: string): !Stream {
        return _.createStreamInternal(path, false);
    }

    fn createStreamInternal(*_, path: string, overwrite: bool): !Stream {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        if (existing_id := try _.minialloc.streamIdForNameChain(_.alloc, names.items)) {
            if (_.minialloc.dirEntry(existing_id).obj_type != .Stream) {
                return CfbError.AlreadyExists;
            }
            if (!overwrite) {
                return CfbError.AlreadyExists;
            }
            let stream = try Stream.init(_.alloc, &_.minialloc, existing_id, _.max_buffer_size);
            errdefer stream.deinit();
            try stream.setLen(0);
            return stream;
        }
        if (names.items.len == 0) {
            return CfbError.AlreadyExists;
        }
        const name = names.pop().?;
        const parent_id = try _.parentStorageId(names.items);
        const new_id = try _.minialloc.insertDirEntry(_.alloc, parent_id, name, .Stream);
        return Stream.init(_.alloc, &_.minialloc, new_id, _.max_buffer_size);
    }

    /// Removes the stream at `path` and frees its regular or mini-sector chain.
    pub fn removeStream(*_, path: string): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        const de = _.minialloc.dirEntry(stream_id);
        if (de.obj_type != .Stream) {
            return CfbError.NotAStream;
        }
        const start_sector = de.start_sector;
        const is_mini = de.stream_len < (MINI_STREAM_CUTOFF as u64);
        try _.minialloc.checkNotShared(stream_id);
        if (is_mini) {
            try _.minialloc.freeMiniChain(_.alloc, start_sector);
        } else {
            try _.minialloc.freeChain(_.alloc, start_sector);
        }
        const name = names.pop().?;
        const parent_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        try _.minialloc.removeDirEntry(_.alloc, parent_id, name);
    }

    /// Convenience helper: opens `path` and reads its entire contents into a newly allocated buffer.
    pub fn readStreamBytes(*_, alloc: std.mem.Allocator, path: string): ![]u8 {
        let stream = try _.openStream(path);
        defer stream.deinit();
        return stream.readAll(alloc);
    }

    /// Convenience helper: creates or overwrites `path`, writes all `data`, and flushes.
    pub fn writeStreamBytes(*_, path: string, data: []const u8): !void {
        let stream = try _.createStream(path);
        defer stream.deinit();
        try stream.writeAll(data);
        try stream.flush();
    }

    // --------------------------------------------------------------------- //
    // Metadata Mutators (CLSID, State Bits, Timestamps)
    // --------------------------------------------------------------------- //

    /// Sets the COM CLSID for the storage object at `path`.
    pub fn setStorageClsid(*_, path: string, clsid: Uuid16): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        if (_.minialloc.dirEntry(stream_id).obj_type == .Stream) {
            return CfbError.NotAStorage;
        }
        try _.minialloc.updateClsid(_.alloc, stream_id, clsid);
    }

    /// Sets the 32-bit user-defined state bits for the storage (or object) at `path`.
    pub fn setStorageStateBits(*_, path: string, bits: u32): !void {
        try _.setStateBits(path, bits);
    }

    /// Sets the 32-bit user-defined state bits for the object at `path`.
    pub fn setStateBits(*_, path: string, bits: u32): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        try _.minialloc.updateStateBits(_.alloc, stream_id, bits);
    }

    /// Sets the modified timestamp for the storage at `path` (no-op on streams per MS-CFB spec).
    pub fn setTimestamp(*_, path: string, ts: Timestamp): !void {
        try _.setModifiedTime(path, ts);
    }

    /// Sets the modified timestamp for the storage at `path` (no-op on streams).
    pub fn setModifiedTime(*_, path: string, ts: Timestamp): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        try _.minialloc.updateModifiedTime(_.alloc, stream_id, ts);
    }

    /// Sets the creation timestamp for the storage at `path` (no-op on streams).
    pub fn setCreatedTime(*_, path: string, ts: Timestamp): !void {
        let names = try nameChainFromPath(_.alloc, path);
        defer names.deinit(_.alloc);
        const stream_id = (try _.minialloc.streamIdForNameChain(_.alloc, names.items)) ?? return CfbError.NotFound;
        try _.minialloc.updateCreatedTime(_.alloc, stream_id, ts);
    }

    /// Sets the modified timestamp for `path` to the current UTC time.
    pub fn touch(*_, path: string): !void {
        try _.setModifiedTime(path, Timestamp.now());
    }

    // --------------------------------------------------------------------- //
    // Compaction Copy (`copyTo`) & Flush
    // --------------------------------------------------------------------- //

    fn streamIdsWithParents(alloc: std.mem.Allocator): !std.ArrayList(StreamParentPair) {
        let out: std.ArrayList(StreamParentPair) = .empty;
        errdefer out.deinit(alloc);
        let stack: std.ArrayList(StreamParentPair) = .empty;
        defer stack.deinit(alloc);

        let cur = _.minialloc.dirEntry(ROOT_STREAM_ID).child;
        while (cur != NO_STREAM) {
            try stack.append(alloc, StreamParentPair{ stream_id: cur, parent_id: ROOT_STREAM_ID });
            cur = _.minialloc.dirEntry(cur).left_sibling;
        }

        while (stack.items.len > 0) {
            const pair = stack.pop().?;
            try out.append(alloc, pair);
            const de = _.minialloc.dirEntry(pair.stream_id);
            let r = de.right_sibling;
            while (r != NO_STREAM) {
                try stack.append(alloc, StreamParentPair{ stream_id: r, parent_id: pair.parent_id });
                r = _.minialloc.dirEntry(r).left_sibling;
            }
            if (de.obj_type != .Stream) {
                let c = de.child;
                while (c != NO_STREAM) {
                    try stack.append(alloc, StreamParentPair{ stream_id: c, parent_id: pair.stream_id });
                    c = _.minialloc.dirEntry(c).left_sibling;
                }
            }
        }
        return out;
    }

    /// Writes a freshly compacted copy of this compound file and returns it.
    /// Preserves CFB version, all storages/streams, data, CLSIDs, state bits, and timestamps.
    pub fn copyTo(*_, alloc: std.mem.Allocator): !CompoundFile {
        let copy = try CompoundFile.createWithVersion(alloc, _.version());
        errdefer copy.deinit();

        let source_ids = try _.streamIdsWithParents(alloc);
        defer source_ids.deinit(alloc);

        let copy_ids: std.AutoHashMapUnmanaged(u32, u32) = .empty;
        defer copy_ids.deinit(alloc);
        try copy_ids.put(alloc, ROOT_STREAM_ID, ROOT_STREAM_ID);

        let i: usize = 0;
        while (i < source_ids.items.len) : (i += 1) {
            const pair = source_ids.items[i];
            const de = _.minialloc.dirEntry(pair.stream_id);
            const parent_id = copy_ids.get(pair.parent_id) ?? return CfbError.MalformedDirectory;
            if ((try copy.minialloc.streamIdForChild(alloc, parent_id, de.name)) != null) {
                return CfbError.AlreadyExists;
            }
            const copy_id = try copy.minialloc.insertDirEntry(alloc, parent_id, de.name, de.obj_type);
            try copy_ids.put(alloc, pair.stream_id, copy_id);

            if (de.obj_type == .Stream && de.stream_len > 0) {
                let src_stream = try Stream.init(alloc, &_.minialloc, pair.stream_id, _.max_buffer_size);
                defer src_stream.deinit();
                let dst_stream = try Stream.init(alloc, &copy.minialloc, copy_id, copy.max_buffer_size);
                defer dst_stream.deinit();

                let tmp: [8192]u8 = [0; 8192];
                while (true) {
                    const n = try src_stream.read(&tmp);
                    if (n == 0) break;
                    try dst_stream.writeAll(tmp[0..n]);
                }
                try dst_stream.flush();
            }
        }

        // Copy metadata for root and all entries once tree construction is complete.
        const root_src = _.minialloc.dirEntry(ROOT_STREAM_ID);
        try copy.minialloc.updateMetadata(
            alloc,
            ROOT_STREAM_ID,
            root_src.state_bits,
            root_src.clsid,
            root_src.creation_time,
            root_src.modified_time,
        );
        i = 0;
        while (i < source_ids.items.len) : (i += 1) {
            const src_id = source_ids.items[i].stream_id;
            const dst_id = copy_ids.get(src_id) ?? continue;
            const src_entry = _.minialloc.dirEntry(src_id);
            try copy.minialloc.updateMetadata(
                alloc,
                dst_id,
                src_entry.state_bits,
                src_entry.clsid,
                src_entry.creation_time,
                src_entry.modified_time,
            );
        }

        try copy.flush();
        return copy;
    }

    /// Flushes all pending changes to the underlying backing buffer.
    pub fn flush(*_): !void {
        try _.minialloc.flush();
    }
}
