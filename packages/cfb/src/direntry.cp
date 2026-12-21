// 128-byte CFB Directory Entry binary codec, public Entry metadata view, and Entries iterator.

const std = @import("std");
import {
    readU16LE,
    readU32LE,
    readU64LE,
    writeU16LE,
    writeU32LE,
    writeU64LE,
} from "cap:bin";
import { strEq } from "cap:ascii";
import {
    DIR_ENTRY_LEN,
    ROOT_DIR_NAME,
    MAX_REGULAR_STREAM_ID,
    NO_STREAM,
    END_OF_CHAIN,
    MINI_STREAM_CUTOFF,
    CfbError,
    Color,
    ObjType,
    Version,
    Validation,
    Uuid16,
} from "./consts.cp";
import { Timestamp } from "./header.cp";
import { decodeUtf16, encodeUtf16Into, validateNameSlice } from "./path.cp";

// ========================================================================= //
// DirEntry (128-byte on-disk directory entry record)
// ========================================================================= //

/// Internal representation of a single 128-byte directory entry in a CFB file.
pub struct DirEntry {
    name: []u8,
    obj_type: ObjType,
    color: Color,
    left_sibling: u32,
    right_sibling: u32,
    child: u32,
    clsid: Uuid16,
    state_bits: u32,
    creation_time: Timestamp,
    modified_time: Timestamp,
    start_sector: u32,
    stream_len: u64,

    /// Allocates a new `DirEntry` for a Storage, Stream, or Root object.
    pub static fn init(
        alloc: std.mem.Allocator,
        name: string,
        obj_type: ObjType,
        timestamp: Timestamp,
    ): !DirEntry {
        const owned_name = try unsafe { alloc.dupe(u8, name) };
        return DirEntry{
            name: owned_name,
            obj_type: obj_type,
            color: .Black,
            left_sibling: NO_STREAM,
            right_sibling: NO_STREAM,
            child: NO_STREAM,
            clsid: Uuid16.nil(),
            state_bits: 0,
            creation_time: timestamp,
            modified_time: timestamp,
            // According to MS-CFB section 2.6.3, starting sector is 0 for storage entries.
            start_sector: if (obj_type == .Storage) 0 else END_OF_CHAIN,
            stream_len: 0,
        };
    }

    /// Creates an unallocated directory entry (all zeros except sibling/child == NO_STREAM).
    pub static fn unallocated(): DirEntry {
        return DirEntry{
            name: "",
            obj_type: .Unallocated,
            color: .Red,
            left_sibling: NO_STREAM,
            right_sibling: NO_STREAM,
            child: NO_STREAM,
            clsid: Uuid16.nil(),
            state_bits: 0,
            creation_time: Timestamp.zero(),
            modified_time: Timestamp.zero(),
            start_sector: 0,
            stream_len: 0,
        };
    }

    /// Creates the default empty root directory entry (`"Root Entry"`).
    pub static fn emptyRootEntry(alloc: std.mem.Allocator): !DirEntry {
        return DirEntry.init(alloc, ROOT_DIR_NAME, .Root, Timestamp.zero());
    }

    /// Deep-clones this directory entry (including its owned name buffer).
    pub fn clone(alloc: std.mem.Allocator): !DirEntry {
        const owned_name: []u8 = if (_.name.len > 0)
            try unsafe { alloc.dupe(u8, _.name) }
        else
            "";
        return DirEntry{
            name: owned_name,
            obj_type: _.obj_type,
            color: _.color,
            left_sibling: _.left_sibling,
            right_sibling: _.right_sibling,
            child: _.child,
            clsid: _.clsid,
            state_bits: _.state_bits,
            creation_time: _.creation_time,
            modified_time: _.modified_time,
            start_sector: _.start_sector,
            stream_len: _.stream_len,
        };
    }

    /// Frees the owned name buffer if non-empty.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = "";
        }
    }

    /// Returns true if this entry is a stream.
    pub fn isStream(): bool {
        return _.obj_type == .Stream;
    }

    /// Returns true if this entry is a storage (including root).
    pub fn isStorage(): bool {
        return _.obj_type == .Storage || _.obj_type == .Root;
    }

    /// Returns true if this entry is the root storage.
    pub fn isRoot(): bool {
        return _.obj_type == .Root;
    }

    /// Returns true if this entry is unallocated.
    pub fn isUnallocated(): bool {
        return _.obj_type == .Unallocated;
    }

    /// Returns true if this stream's payload resides in the mini-stream.
    pub fn usesMiniStream(): bool {
        return _.obj_type == .Stream && _.stream_len < (MINI_STREAM_CUTOFF as u64);
    }

    /// Reads and validates a 128-byte CFB directory entry from `src` at `offset`.
    pub static fn readFrom(
        alloc: std.mem.Allocator,
        src: []const u8,
        offset: usize,
        version: Version,
        validation: Validation,
    ): !DirEntry {
        if (offset + DIR_ENTRY_LEN > src.len) {
            return CfbError.UnexpectedEof;
        }
        const buf = src[offset .. offset + DIR_ENTRY_LEN];

        // Bytes 0..64: 32 UTF-16LE code units for name
        let name_chars: [32]u16 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            name_chars[i] = readU16LE(buf, i * 2) ?? return CfbError.UnexpectedEof;
        }
        // Bytes 64..66: Name length in bytes (including NUL terminator)
        const name_len_bytes = readU16LE(buf, 64) ?? return CfbError.UnexpectedEof;
        if (name_len_bytes > 64) {
            return CfbError.MalformedDirEntry;
        }
        if ((name_len_bytes % 2) != 0) {
            return CfbError.MalformedDirEntry;
        }
        const name_len_chars: usize = if (name_len_bytes > 0)
            ((name_len_bytes / 2) - 1) as usize
        else
            0;
        // Strict mode requires NUL termination at name_chars[name_len_chars].
        if (validation.isStrict() && name_chars[name_len_chars] != 0) {
            return CfbError.MalformedDirEntry;
        }

        let name = try decodeUtf16(alloc, name_chars[0..name_len_chars]);
        errdefer {
            if (name.len > 0) unsafe { alloc.free(name); }
        }

        // Byte 66: Object Type
        const obj_type = ObjType.fromByte(buf[66]) ?? return CfbError.MalformedDirEntry;

        // Validate name according to object type.
        if (obj_type == .Root) {
            if (!strEq(name, ROOT_DIR_NAME)) {
                if (validation.isStrict()) {
                    return CfbError.MalformedDirEntry;
                }
                if (name.len > 0) unsafe { alloc.free(name); }
                name = try unsafe { alloc.dupe(u8, ROOT_DIR_NAME) };
            }
        } else {
            validateNameSlice(name) catch {
                return CfbError.MalformedDirEntry;
            };
        }

        // Byte 67: Color Flag
        const color = Color.fromByte(buf[67]) ?? return CfbError.MalformedDirEntry;

        // Bytes 68..72: Left Sibling ID
        let left_sibling = readU32LE(buf, 68) ?? return CfbError.UnexpectedEof;
        if (left_sibling != NO_STREAM && left_sibling > MAX_REGULAR_STREAM_ID) {
            if (validation.isStrict()) {
                return CfbError.MalformedDirEntry;
            }
            left_sibling = NO_STREAM;
        }

        // Bytes 72..76: Right Sibling ID
        let right_sibling = readU32LE(buf, 72) ?? return CfbError.UnexpectedEof;
        if (right_sibling != NO_STREAM && right_sibling > MAX_REGULAR_STREAM_ID) {
            if (validation.isStrict()) {
                return CfbError.MalformedDirEntry;
            }
            right_sibling = NO_STREAM;
        }

        // Bytes 76..80: Child ID
        let child = readU32LE(buf, 76) ?? return CfbError.UnexpectedEof;
        if (child != NO_STREAM) {
            if (obj_type == .Stream) {
                if (validation.isStrict()) {
                    return CfbError.MalformedDirEntry;
                }
                child = NO_STREAM;
            } else if (child > MAX_REGULAR_STREAM_ID) {
                if (validation.isStrict()) {
                    return CfbError.MalformedDirEntry;
                }
                child = NO_STREAM;
            }
        }

        // Bytes 80..96: CLSID (16 bytes mixed-endian GUID)
        let clsid = try Uuid16.readClsid(buf, 80);
        if (obj_type == .Stream && !clsid.isNil()) {
            if (validation.isStrict()) {
                return CfbError.MalformedDirEntry;
            }
            clsid = Uuid16.nil();
        }

        // Bytes 96..100: State Bits
        const state_bits = readU32LE(buf, 96) ?? return CfbError.UnexpectedEof;

        // Bytes 100..108: Creation Time
        let creation_time = try Timestamp.readFrom(buf, 100);
        if (obj_type == .Stream && !creation_time.isZero()) {
            if (validation.isStrict()) {
                return CfbError.MalformedDirEntry;
            }
            creation_time = Timestamp.zero();
        }

        // Bytes 108..116: Modified Time
        let modified_time = try Timestamp.readFrom(buf, 108);
        if (obj_type == .Stream && !modified_time.isZero()) {
            if (validation.isStrict()) {
                return CfbError.MalformedDirEntry;
            }
            modified_time = Timestamp.zero();
        }

        // Bytes 116..120: Starting Sector Location
        let start_sector = readU32LE(buf, 116) ?? return CfbError.UnexpectedEof;

        // Bytes 120..128: Stream Size (masked to 32 bits for V3)
        const raw_stream_len = readU64LE(buf, 120) ?? return CfbError.UnexpectedEof;
        let stream_len = raw_stream_len & version.streamLenMask();

        if (obj_type == .Storage) {
            if (validation.isStrict() && start_sector != 0) {
                return CfbError.MalformedDirEntry;
            }
            start_sector = 0;
            if (validation.isStrict() && stream_len != 0) {
                return CfbError.MalformedDirEntry;
            }
            stream_len = 0;
        }

        return DirEntry{
            name: name,
            obj_type: obj_type,
            color: color,
            left_sibling: left_sibling,
            right_sibling: right_sibling,
            child: child,
            clsid: clsid,
            state_bits: state_bits,
            creation_time: creation_time,
            modified_time: modified_time,
            start_sector: start_sector,
            stream_len: stream_len,
        };
    }

    /// Serializes this 128-byte directory entry into `dst` at `offset`.
    pub fn writeTo(dst: []u8, offset: usize): !void {
        if (offset + DIR_ENTRY_LEN > dst.len) {
            return CfbError.UnexpectedEof;
        }
        let buf = dst[offset .. offset + DIR_ENTRY_LEN];
        let i: usize = 0;
        while (i < DIR_ENTRY_LEN) : (i += 1) {
            buf[i] = 0;
        }

        // Encode name into UTF-16LE (up to 31 code units + NUL)
        let utf16_buf: [32]u16 = [0; 32];
        const name_len = try encodeUtf16Into(_.name, utf16_buf[0..31]);
        i = 0;
        while (i < name_len) : (i += 1) {
            * = writeU16LE(buf, i * 2, utf16_buf[i]);
        }

        // Byte 64..66: Name length in bytes (including terminating NUL)
        // Note: For unallocated entries (empty name), MS-CFB writes 2 bytes (the NUL)
        // or 0 bytes; upstream rust-cfb writes (name_len + 1) * 2 = 2.
        const name_len_bytes: u16 = ((name_len + 1) * 2) as u16;
        * = writeU16LE(buf, 64, name_len_bytes);
        buf[66] = _.obj_type.asByte();
        buf[67] = _.color.asByte();
        * = writeU32LE(buf, 68, _.left_sibling);
        * = writeU32LE(buf, 72, _.right_sibling);
        * = writeU32LE(buf, 76, _.child);
        try _.clsid.writeClsid(buf, 80);
        * = writeU32LE(buf, 96, _.state_bits);
        try _.creation_time.writeTo(buf, 100);
        try _.modified_time.writeTo(buf, 108);
        * = writeU32LE(buf, 116, _.start_sector);
        * = writeU64LE(buf, 120, _.stream_len);
    }

    /// Compares two directory entries for full field-by-field equality.
    pub fn eql(other: DirEntry): bool {
        if (!strEq(_.name, other.name)) return false;
        if (_.obj_type != other.obj_type) return false;
        if (_.color != other.color) return false;
        if (_.left_sibling != other.left_sibling) return false;
        if (_.right_sibling != other.right_sibling) return false;
        if (_.child != other.child) return false;
        if (!_.clsid.eql(other.clsid)) return false;
        if (_.state_bits != other.state_bits) return false;
        if (!_.creation_time.eql(other.creation_time)) return false;
        if (!_.modified_time.eql(other.modified_time)) return false;
        if (_.start_sector != other.start_sector) return false;
        if (_.stream_len != other.stream_len) return false;
        return true;
    }
}

// ========================================================================= //
// Entry (Public Metadata View of a Storage or Stream)
// ========================================================================= //

/// Metadata about a single object (storage or stream) in a compound file.
pub struct Entry {
    entry_name: []u8,
    entry_path: []u8,
    obj_type: ObjType,
    entry_clsid: Uuid16,
    entry_state_bits: u32,
    creation_time: Timestamp,
    modified_time: Timestamp,
    stream_len: u64,

    /// Creates a new `Entry` snapshot from an internal `DirEntry` and owned `path`.
    pub static fn fromDirEntry(
        alloc: std.mem.Allocator,
        dir_entry: *const DirEntry,
        owned_path: []u8,
    ): !Entry {
        const name_copy = try unsafe { alloc.dupe(u8, dir_entry.name) };
        return Entry{
            entry_name: name_copy,
            entry_path: owned_path,
            obj_type: dir_entry.obj_type,
            entry_clsid: dir_entry.clsid,
            entry_state_bits: dir_entry.state_bits,
            creation_time: dir_entry.creation_time,
            modified_time: dir_entry.modified_time,
            stream_len: dir_entry.stream_len,
        };
    }

    /// Deep-clones this `Entry`.
    pub fn clone(alloc: std.mem.Allocator): !Entry {
        const name_copy = try unsafe { alloc.dupe(u8, _.entry_name) };
        errdefer { unsafe { alloc.free(name_copy); } }
        const path_copy = try unsafe { alloc.dupe(u8, _.entry_path) };
        return Entry{
            entry_name: name_copy,
            entry_path: path_copy,
            obj_type: _.obj_type,
            entry_clsid: _.entry_clsid,
            entry_state_bits: _.entry_state_bits,
            creation_time: _.creation_time,
            modified_time: _.modified_time,
            stream_len: _.stream_len,
        };
    }

    /// Releases memory owned by this `Entry`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entry_name.len > 0) {
            unsafe { alloc.free(_.entry_name); }
            _.entry_name = "";
        }
        if (_.entry_path.len > 0) {
            unsafe { alloc.free(_.entry_path); }
            _.entry_path = "";
        }
    }

    /// Returns the name of the object that this entry represents.
    pub fn name(): string {
        return _.entry_name;
    }

    /// Returns the canonical absolute path to this object within the compound file.
    pub fn path(): string {
        return _.entry_path;
    }

    /// Returns the underlying `ObjType` of this entry.
    pub fn objType(): ObjType {
        return _.obj_type;
    }

    /// Returns true if this entry is a stream object ("file").
    pub fn isStream(): bool {
        return _.obj_type == .Stream;
    }

    /// Returns true if this entry is a storage object ("directory"), including root.
    pub fn isStorage(): bool {
        return _.obj_type == .Storage || _.obj_type == .Root;
    }

    /// Returns true if this entry is specifically the root storage object.
    pub fn isRoot(): bool {
        return _.obj_type == .Root;
    }

    /// Returns the size in bytes of the stream (0 for non-root storages).
    pub fn len(): u64 {
        return _.stream_len;
    }

    /// Returns true if the stream length is zero.
    pub fn isEmpty(): bool {
        return _.stream_len == 0;
    }

    /// Returns the CLSID (COM class GUID) for this object.
    pub fn clsid(): Uuid16 {
        return _.entry_clsid;
    }

    /// Returns the user-defined 32-bit state bitflags for this object.
    pub fn stateBits(): u32 {
        return _.entry_state_bits;
    }

    /// Returns the creation `Timestamp` of this object.
    pub fn created(): Timestamp {
        return _.creation_time;
    }

    /// Returns the last-modified `Timestamp` of this object.
    pub fn modified(): Timestamp {
        return _.modified_time;
    }

    /// Returns the creation time in Unix seconds since 1970-01-01 UTC.
    pub fn createdUnixSecs(): i64 {
        return _.creation_time.toUnixSecs();
    }

    /// Returns the last-modified time in Unix seconds since 1970-01-01 UTC.
    pub fn modifiedUnixSecs(): i64 {
        return _.modified_time.toUnixSecs();
    }
}

// ========================================================================= //
// EntriesOrder & Entries Iterator
// ========================================================================= //

/// Traversal order for `Entries`.
pub enum EntriesOrder {
    /// Lists only the immediate children of a storage in CFB shortlex order.
    Nonrecursive,
    /// Walks a storage subtree in preorder (parent before children, siblings in shortlex order).
    Preorder,
}

/// Iterator over a snapshot of `Entry` objects produced by `walk`, `walkStorage`,
/// `readStorage`, or `readRootStorage`.
pub struct Entries {
    alloc: std.mem.Allocator,
    items: std.ArrayList(Entry),
    cursor: usize,

    /// Constructs an `Entries` iterator from an already populated list of `Entry` items.
    pub static fn fromList(alloc: std.mem.Allocator, list: std.ArrayList(Entry)): Entries {
        return Entries{
            alloc: alloc,
            items: list,
            cursor: 0,
        };
    }

    /// Frees all remaining and previously yielded `Entry` items owned by this iterator.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(_.alloc);
        }
        _.items.deinit(_.alloc);
        _.cursor = 0;
    }

    /// Advances the iterator and returns a pointer to the next `Entry`, or `null` when exhausted.
    pub fn next(*_): (*const Entry)? {
        if (_.cursor >= _.items.items.len) {
            return null;
        }
        const idx = _.cursor;
        _.cursor += 1;
        return &_.items.items[idx];
    }

    /// Returns the number of entries not yet yielded.
    pub fn remaining(): usize {
        if (_.cursor >= _.items.items.len) return 0;
        return _.items.items.len - _.cursor;
    }

    /// Returns the total number of entries in this traversal.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Returns true if no entries remain.
    pub fn isEmpty(): bool {
        return _.remaining() == 0;
    }

    /// Resets the iteration cursor back to the beginning.
    pub fn reset(*_) {
        _.cursor = 0;
    }

    /// Returns a read-only slice of all entries in this iterator.
    pub fn asSlice(): []const Entry {
        return _.items.items;
    }
}
