// Source: crates.io/cfb@0.17.0 (https://github.com/mdsteele/rust-cfb, MIT) | Upstream LOC: 6451 -> CP LOC: 6812 (105.6%)
// Microsoft Compound File Binary (CFB / OLE2 structured storage) reader & writer in pure CP.

const std = @import("std");

// Re-export constants, enums, error set, sector diagnostics, and Uuid16.
export {
    HEADER_LEN,
    DIR_ENTRY_LEN,
    NUM_DIFAT_ENTRIES_IN_HEADER,
    MAGIC_NUMBER,
    MINOR_VERSION,
    BYTE_ORDER_MARK,
    MINI_SECTOR_SHIFT,
    MINI_SECTOR_LEN,
    MINI_STREAM_CUTOFF,
    DEFAULT_STREAM_MAX_BUFFER_SIZE,
    MAX_REGULAR_SECTOR,
    INVALID_SECTOR,
    DIFAT_SECTOR,
    FAT_SECTOR,
    END_OF_CHAIN,
    FREE_SECTOR,
    ROOT_DIR_NAME,
    MAX_NAME_LEN,
    OBJ_TYPE_UNALLOCATED,
    OBJ_TYPE_STORAGE,
    OBJ_TYPE_STREAM,
    OBJ_TYPE_ROOT,
    COLOR_RED,
    COLOR_BLACK,
    ROOT_STREAM_ID,
    MAX_REGULAR_STREAM_ID,
    NO_STREAM,
    CfbError,
    Ordering,
    SeekFrom,
    Color,
    ObjType,
    Version,
    Validation,
    SectorRange,
    SectorSpan,
    prettifySectors,
    UuidFields,
    Uuid16,
} from "./consts.cp";

// Re-export Header and Timestamp.
export {
    UNIX_EPOCH_TIMESTAMP,
    TICKS_PER_SECOND,
    UnixTime,
    Timestamp,
    durationToTimestampDelta,
    timestampDeltaToUnixTime,
    Header,
} from "./header.cp";

// Re-export CFB path & UTF-16LE utilities.
export {
    cfbUppercaseChar,
    utf16Len,
    encodeUtf16Into,
    encodeUtf16,
    decodeUtf16,
    compareNames,
    makeNameIndexKey,
    validateName,
    validateNameSlice,
    nameChainFromPath,
    pathFromNameChain,
    canonicalizePath,
    joinPath,
    nameFromPath,
    parentPath,
} from "./path.cp";

// Re-export DirEntry, Entry, EntriesOrder, and Entries iterator.
export {
    DirEntry,
    Entry,
    EntriesOrder,
    Entries,
} from "./direntry.cp";

// Re-export Sector I/O, FAT/DIFAT Allocator, and regular Chain.
export {
    SectorInit,
    Sectors,
    Allocator,
    Chain,
    divCeilU64,
} from "./sector.cp";

// Re-export Directory RB-tree manager.
export { Directory } from "./directory.cp";

// Re-export MiniAllocator and MiniChain.
export { MiniAllocator, MiniChain } from "./minialloc.cp";

// Re-export StreamBuffer and Stream.
export {
    STREAM_BUFFER_MIN,
    STREAM_BUFFER_GROWTH_FACTOR,
    StreamBuffer,
    Stream,
    streamCapacity,
    readDataFromStream,
    writeDataToStream,
    resizeStream,
} from "./stream.cp";

// Re-export CompoundFile and OpenOptions.
import { Version } from "./consts.cp";
import { CompoundFile, OpenOptions } from "./compound.cp";
export { CompoundFile, OpenOptions };

// ========================================================================= //
// Top-Level Convenience Functions (matching rust-cfb crate root API)
// ========================================================================= //

/// Creates a new empty V4 `CompoundFile` in memory.
pub fn create(alloc: std.mem.Allocator): !CompoundFile {
    return CompoundFile.create(alloc);
}

/// Creates a new empty `CompoundFile` of the specified `ver` (`Version.V3` or `Version.V4`).
pub fn createWithVersion(alloc: std.mem.Allocator, ver: Version): !CompoundFile {
    return CompoundFile.createWithVersion(alloc, ver);
}

/// Opens an existing `CompoundFile` from raw bytes with Permissive validation.
pub fn open(alloc: std.mem.Allocator, data: []const u8): !CompoundFile {
    return CompoundFile.open(alloc, data);
}

/// Opens an existing `CompoundFile` from raw bytes with Strict MS-CFB validation.
pub fn openStrict(alloc: std.mem.Allocator, data: []const u8): !CompoundFile {
    return CompoundFile.openStrict(alloc, data);
}
