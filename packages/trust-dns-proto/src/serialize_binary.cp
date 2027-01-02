// Source: crates.io/trust-dns-proto@0.23.2 (src/serialize/binary/mod.rs, encoder.rs, decoder.rs, restrict.rs)
// DNS binary wire format encoder, decoder, untrusted-data Restrict wrappers, and RFC 1035 label compression.

import {
    bytesEq,
    readU16BE,
    readU32BE,
    readU64BE,
    writeU16BE,
    writeU32BE,
    writeU64BE,
} from "cap:bin";
import { ProtoErr } from "./error.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Maximum DNS wire message size (65535 bytes for TCP; UDP default is 512 without EDNS0).
pub const MAX_DNS_MESSAGE_SIZE: usize = 65535;
pub const DEFAULT_UDP_MAX_SIZE: usize = 512;
pub const MAX_CHARACTER_DATA_LEN: usize = 255;
pub const MAX_COMPRESSION_OFFSET: usize = 0x3FFF;
pub const COMPRESSION_POINTER_MASK: u8 = 0xC0;
pub const MAX_NAME_WIRE_LEN: usize = 255;

/// Wire encoding mode (mirrors `serialize::binary::EncodeMode`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EncodeMode: u8 {
    /// Normal wire encoding (compression enabled, original case preserved unless canonical_names is set).
    Normal = 0,
    /// DNSSEC canonical signing mode (RFC 4034 §6.2: no compression, lowercase canonical names).
    Signing = 1,
}

/// Verified/unverified wrapper for an untrusted `u8` decoded from the wire.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RestrictU8 {
    value: u8 = 0;

    pub static fn init(val: u8): RestrictU8 {
        return RestrictU8 { value: val };
    }

    /// Explicitly unwrap the untrusted value after caller verification.
    pub fn unverified(): u8 {
        return _.value;
    }

    /// Verify that the value falls within `[min_val, max_val]`.
    pub fn verifyRange(min_val: u8, max_val: u8): ProtoErr!u8 {
        if (_.value < min_val || _.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    /// Verify that the value is at most `max_val`.
    pub fn verifyMax(max_val: u8): ProtoErr!u8 {
        if (_.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    /// Verify that the value equals `expected`.
    pub fn verifyEq(expected: u8): ProtoErr!u8 {
        if (_.value != expected) {
            return error.DecodeError;
        }
        return _.value;
    }

    /// Verify that the value is non-zero.
    pub fn verifyNonZero(): ProtoErr!u8 {
        if (_.value == 0) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn asUsize(): RestrictUsize {
        return RestrictUsize.init(_.value as usize);
    }

    pub fn checkedAdd(rhs: u8): ProtoErr!RestrictU8 {
        if ((_.value as u16) + (rhs as u16) > 255) {
            return error.Overflow;
        }
        return RestrictU8.init(_.value + rhs);
    }

    pub fn checkedSub(rhs: u8): ProtoErr!RestrictU8 {
        if (_.value < rhs) {
            return error.Overflow;
        }
        return RestrictU8.init(_.value - rhs);
    }
}

/// Verified/unverified wrapper for an untrusted `u16` decoded from the wire.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RestrictU16 {
    value: u16 = 0;

    pub static fn init(val: u16): RestrictU16 {
        return RestrictU16 { value: val };
    }

    pub fn unverified(): u16 {
        return _.value;
    }

    pub fn verifyRange(min_val: u16, max_val: u16): ProtoErr!u16 {
        if (_.value < min_val || _.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn verifyMax(max_val: u16): ProtoErr!u16 {
        if (_.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn verifyMin(min_val: u16): ProtoErr!u16 {
        if (_.value < min_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn verifyEq(expected: u16): ProtoErr!u16 {
        if (_.value != expected) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn asUsize(): RestrictUsize {
        return RestrictUsize.init(_.value as usize);
    }

    pub fn checkedAdd(rhs: u16): ProtoErr!RestrictU16 {
        if ((_.value as u32) + (rhs as u32) > 65535) {
            return error.Overflow;
        }
        return RestrictU16.init(_.value + rhs);
    }

    pub fn checkedSub(rhs: u16): ProtoErr!RestrictU16 {
        if (_.value < rhs) {
            return error.Overflow;
        }
        return RestrictU16.init(_.value - rhs);
    }

    pub fn checkedMul(rhs: u16): ProtoErr!RestrictU16 {
        if ((_.value as u32) * (rhs as u32) > 65535) {
            return error.Overflow;
        }
        return RestrictU16.init(_.value * rhs);
    }
}

/// Verified/unverified wrapper for an untrusted `u32` decoded from the wire.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RestrictU32 {
    value: u32 = 0;

    pub static fn init(val: u32): RestrictU32 {
        return RestrictU32 { value: val };
    }

    pub fn unverified(): u32 {
        return _.value;
    }

    pub fn verifyRange(min_val: u32, max_val: u32): ProtoErr!u32 {
        if (_.value < min_val || _.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn verifyMax(max_val: u32): ProtoErr!u32 {
        if (_.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn asUsize(): RestrictUsize {
        return RestrictUsize.init(_.value as usize);
    }

    pub fn checkedAdd(rhs: u32): ProtoErr!RestrictU32 {
        if ((_.value as u64) + (rhs as u64) > 0xFFFFFFFF) {
            return error.Overflow;
        }
        return RestrictU32.init(_.value + rhs);
    }

    pub fn checkedSub(rhs: u32): ProtoErr!RestrictU32 {
        if (_.value < rhs) {
            return error.Overflow;
        }
        return RestrictU32.init(_.value - rhs);
    }
}

/// Verified/unverified wrapper for an untrusted `usize` length or index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RestrictUsize {
    value: usize = 0;

    pub static fn init(val: usize): RestrictUsize {
        return RestrictUsize { value: val };
    }

    pub fn unverified(): usize {
        return _.value;
    }

    pub fn verifyRange(min_val: usize, max_val: usize): ProtoErr!usize {
        if (_.value < min_val || _.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn verifyMax(max_val: usize): ProtoErr!usize {
        if (_.value > max_val) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn verifyEq(expected: usize): ProtoErr!usize {
        if (_.value != expected) {
            return error.DecodeError;
        }
        return _.value;
    }

    pub fn checkedAdd(rhs: usize): ProtoErr!RestrictUsize {
        if (rhs > std.math.maxInt(usize) - _.value) {
            return error.Overflow;
        }
        return RestrictUsize.init(_.value + rhs);
    }

    pub fn checkedSub(rhs: usize): ProtoErr!RestrictUsize {
        if (_.value < rhs) {
            return error.Overflow;
        }
        return RestrictUsize.init(_.value - rhs);
    }

    pub fn checkedMul(rhs: usize): ProtoErr!RestrictUsize {
        if (rhs != 0 && _.value > std.math.maxInt(usize) / rhs) {
            return error.Overflow;
        }
        return RestrictUsize.init(_.value * rhs);
    }
}

/// Verified/unverified wrapper for an untrusted byte slice decoded from the wire.
@[Copy, Clone, Debug]
pub struct RestrictSlice {
    data: []const u8 = "";

    pub static fn init(slice: []const u8): RestrictSlice {
        return RestrictSlice { data: slice };
    }

    pub fn unverified(): []const u8 {
        return _.data;
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn verifyLen(expected: usize): ProtoErr![]const u8 {
        if (_.data.len != expected) {
            return error.IncorrectRDataLengthRead;
        }
        return _.data;
    }

    pub fn verifyMaxLen(max_len: usize): ProtoErr![]const u8 {
        if (_.data.len > max_len) {
            return error.CharacterDataTooLong;
        }
        return _.data;
    }

    pub fn verifyNonEmpty(): ProtoErr![]const u8 {
        if (_.data.len == 0) {
            return error.DecodeError;
        }
        return _.data;
    }

    pub fn verifyAscii(): ProtoErr![]const u8 {
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i] > 127) {
                return error.InvalidCharacter;
            }
            i += 1;
        }
        return _.data;
    }
}

/// Reserved placeholder in a `BinEncoder` buffer for backpatching lengths or headers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Place {
    offset: usize = 0;
    size: usize = 0;

    pub static fn init(offset: usize, size: usize): Place {
        return Place {
            offset: offset,
            size: size,
        };
    }

    pub fn endOffset(): usize {
        return _.offset + _.size;
    }
}

/// Stored compression pointer mapping a wire-encoded suffix to its byte offset in the message.
@[Copy, Clone, Debug]
pub struct NamePointerEntry {
    offset: u16 = 0;
    wire_buf: [MAX_NAME_WIRE_LEN]u8 = [0; MAX_NAME_WIRE_LEN];
    wire_len: u16 = 0;

    pub static fn init(offset: u16, wire_bytes: []const u8): NamePointerEntry {
        let entry = NamePointerEntry {
            offset: offset,
            wire_len: (if (wire_bytes.len <= MAX_NAME_WIRE_LEN) wire_bytes.len else MAX_NAME_WIRE_LEN) as u16,
        };
        let i: usize = 0;
        while (i < (entry.wire_len as usize)) {
            entry.wire_buf[i] = wire_bytes[i];
            i += 1;
        }
        return entry;
    }

    pub fn wireSlice(): []const u8 {
        return _.wire_buf[0..(_.wire_len as usize)];
    }
}

/// Compare two wire-encoded DNS label sequences ASCII case-insensitively.
pub fn wireNameEqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') { ca = ca + 32; }
        if (cb >= 'A' && cb <= 'Z') { cb = cb + 32; }
        if (ca != cb) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// DNS binary wire encoder with bounded max size, placeholder backpatching, and RFC 1035 label compression.
pub struct BinEncoder {
    alloc: std.mem.Allocator;
    buffer: OwnedBytes;
    offset: usize = 0;
    max_size: usize = MAX_DNS_MESSAGE_SIZE;
    mode: EncodeMode = EncodeMode.Normal;
    canonical_names: bool = false;
    name_pointers: ManagedVec<NamePointerEntry>;

    pub static fn init(alloc: std.mem.Allocator): BinEncoder {
        return BinEncoder {
            alloc: alloc,
            buffer: OwnedBytes.init(alloc),
            name_pointers: ManagedVec<NamePointerEntry>.init(alloc),
        };
    }

    pub static fn withMode(alloc: std.mem.Allocator, mode: EncodeMode): BinEncoder {
        return BinEncoder {
            alloc: alloc,
            buffer: OwnedBytes.init(alloc),
            mode: mode,
            canonical_names: mode == EncodeMode.Signing,
            name_pointers: ManagedVec<NamePointerEntry>.init(alloc),
        };
    }

    pub static fn withMaxSize(alloc: std.mem.Allocator, max_size: usize): BinEncoder {
        return BinEncoder {
            alloc: alloc,
            buffer: OwnedBytes.init(alloc),
            max_size: max_size,
            name_pointers: ManagedVec<NamePointerEntry>.init(alloc),
        };
    }

    pub static fn withOffset(alloc: std.mem.Allocator, offset: usize, mode: EncodeMode): ProtoErr!BinEncoder {
        let enc = BinEncoder {
            alloc: alloc,
            buffer: OwnedBytes.init(alloc),
            offset: offset,
            mode: mode,
            canonical_names: mode == EncodeMode.Signing,
            name_pointers: ManagedVec<NamePointerEntry>.init(alloc),
        };
        if (offset > 0) {
            if (offset > enc.max_size) {
                return error.MaxBufferSizeExceeded;
            }
            enc.buffer.reserve(offset) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < offset) {
                enc.buffer.appendByte(0) catch return error.OutOfMemory;
                i += 1;
            }
        }
        return enc;
    }

    pub fn deinit(*_) {
        _.buffer.deinit();
        _.name_pointers.deinit();
    }

    pub fn setMaxSize(*_, max_size: usize) {
        _.max_size = max_size;
    }

    pub fn maxSize(): usize {
        return _.max_size;
    }

    pub fn setMode(*_, mode: EncodeMode) {
        _.mode = mode;
        if (mode == EncodeMode.Signing) {
            _.canonical_names = true;
        }
    }

    pub fn getMode(): EncodeMode {
        return _.mode;
    }

    pub fn setCanonicalNames(*_, canonical: bool) {
        _.canonical_names = canonical;
    }

    pub fn isCanonicalNames(): bool {
        return _.canonical_names || _.mode == EncodeMode.Signing;
    }

    pub fn isSigning(): bool {
        return _.mode == EncodeMode.Signing;
    }

    pub fn getOffset(): usize {
        return _.offset;
    }

    pub fn setOffset(*_, new_offset: usize) {
        _.offset = new_offset;
    }

    pub fn len(): usize {
        return _.buffer.items.len;
    }

    pub fn isEmpty(): bool {
        return _.buffer.items.len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.buffer.items;
    }

    pub fn asMutSlice(*_): []u8 {
        return _.buffer.items;
    }

    pub fn intoOwnedSlice(*_): ProtoErr![]u8 {
        return _.buffer.toOwnedSlice() catch return error.OutOfMemory;
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.buffer.items.len) {
            _.buffer.truncate(new_len);
        }
        if (_.offset > new_len) {
            _.offset = new_len;
        }
        // Remove any compression pointers pointing at or beyond new_len.
        let keep: usize = 0;
        let i: usize = 0;
        while (i < _.name_pointers.items.len) {
            if ((_.name_pointers.items[i].offset as usize) < new_len) {
                _.name_pointers.items[keep] = _.name_pointers.items[i];
                keep += 1;
            }
            i += 1;
        }
        _.name_pointers.truncate(keep);
    }

    pub fn trim(*_) {
        _.truncate(_.offset);
    }

    pub fn clear(*_) {
        _.buffer.clearRetainingCapacity();
        _.name_pointers.clearRetainingCapacity();
        _.offset = 0;
    }

    /// Ensure the buffer has space up to `end` without exceeding `max_size`.
    fn ensureWriteCapacity(*_, end: usize): ProtoErr!void {
        if (end > _.max_size) {
            return error.MaxBufferSizeExceeded;
        }
        if (end > _.buffer.items.len) {
            const add = end - _.buffer.items.len;
            _.buffer.reserve(add) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < add) {
                _.buffer.appendByte(0) catch return error.OutOfMemory;
                i += 1;
            }
        }
    }

    /// Write raw bytes at the current offset and advance offset.
    pub fn emitVec(*_, data: []const u8): ProtoErr!void {
        if (data.len == 0) {
            return;
        }
        const end = _.offset + data.len;
        _.ensureWriteCapacity(end)?;
        let i: usize = 0;
        while (i < data.len) {
            _.buffer.items[_.offset + i] = data[i];
            i += 1;
        }
        _.offset = end;
    }

    /// Write raw bytes at an explicit offset without changing `_.offset`.
    pub fn writeAt(*_, at: usize, data: []const u8): ProtoErr!void {
        const end = at + data.len;
        _.ensureWriteCapacity(end)?;
        let i: usize = 0;
        while (i < data.len) {
            _.buffer.items[at + i] = data[i];
            i += 1;
        }
    }

    /// Emit a single byte.
    pub fn emit(*_, b: u8): ProtoErr!void {
        const end = _.offset + 1;
        _.ensureWriteCapacity(end)?;
        _.buffer.items[_.offset] = b;
        _.offset = end;
    }

    /// Alias for `emit(b)`.
    pub fn emitU8(*_, b: u8): ProtoErr!void {
        return _.emit(b);
    }

    /// Emit a 16-bit big-endian unsigned integer.
    pub fn emitU16(*_, val: u16): ProtoErr!void {
        let tmp: [2]u8 = [0; 2];
        * = writeU16BE(tmp[0..2], 0, val);
        return _.emitVec(tmp[0..2]);
    }

    /// Emit a 32-bit big-endian unsigned integer.
    pub fn emitU32(*_, val: u32): ProtoErr!void {
        let tmp: [4]u8 = [0; 4];
        * = writeU32BE(tmp[0..4], 0, val);
        return _.emitVec(tmp[0..4]);
    }

    /// Emit a 32-bit big-endian signed integer.
    pub fn emitI32(*_, val: i32): ProtoErr!void {
        const bits: u32 = @bitCast(val);
        return _.emitU32(bits);
    }

    /// Emit a 64-bit big-endian unsigned integer.
    pub fn emitU64(*_, val: u64): ProtoErr!void {
        let tmp: [8]u8 = [0; 8];
        * = writeU64BE(tmp[0..8], 0, val);
        return _.emitVec(tmp[0..8]);
    }

    /// Emit a 48-bit big-endian unsigned integer (used by TSIG time_signed).
    pub fn emitU48(*_, val: u64): ProtoErr!void {
        let tmp: [6]u8 = [
            ((val >> 40) & 0xFF) as u8,
            ((val >> 32) & 0xFF) as u8,
            ((val >> 24) & 0xFF) as u8,
            ((val >> 16) & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
            (val & 0xFF) as u8,
        ];
        return _.emitVec(tmp[0..6]);
    }

    /// Emit a DNS `<character-string>` (1-byte length prefix followed by up to 255 bytes).
    pub fn emitCharacterData(*_, data: []const u8): ProtoErr!void {
        if (data.len > MAX_CHARACTER_DATA_LEN) {
            return error.CharacterDataTooLong;
        }
        _.emit(data.len as u8)?;
        return _.emitVec(data);
    }

    /// Emit a slice of all bytes lowercase-folded if `isCanonicalNames()` is true.
    pub fn emitLabelBytes(*_, data: []const u8): ProtoErr!void {
        if (data.len > 63) {
            return error.LabelBytesTooLong;
        }
        const end = _.offset + 1 + data.len;
        _.ensureWriteCapacity(end)?;
        _.buffer.items[_.offset] = data.len as u8;
        const lower = _.isCanonicalNames();
        let i: usize = 0;
        while (i < data.len) {
            let b = data[i];
            if (lower && b >= 'A' && b <= 'Z') {
                b = b + 32;
            }
            _.buffer.items[_.offset + 1 + i] = b;
            i += 1;
        }
        _.offset = end;
    }

    /// Reserve 2 bytes for a backpatched `u16` (e.g., RDLENGTH).
    pub fn placeU16(*_): ProtoErr!Place {
        const p = Place.init(_.offset, 2);
        _.emitU16(0)?;
        return p;
    }

    /// Reserve 4 bytes for a backpatched `u32`.
    pub fn placeU32(*_): ProtoErr!Place {
        const p = Place.init(_.offset, 4);
        _.emitU32(0)?;
        return p;
    }

    /// Reserve `size` zeroed bytes for backpatching.
    pub fn placeBytes(*_, size: usize): ProtoErr!Place {
        const p = Place.init(_.offset, size);
        const end = _.offset + size;
        _.ensureWriteCapacity(end)?;
        let i: usize = 0;
        while (i < size) {
            _.buffer.items[_.offset + i] = 0;
            i += 1;
        }
        _.offset = end;
        return p;
    }

    /// Backpatch a previously reserved `Place` with a big-endian `u16`.
    pub fn patchU16(*_, place: Place, val: u16): ProtoErr!void {
        if (place.size != 2 || place.endOffset() > _.buffer.items.len) {
            return error.BufferTooSmall;
        }
        let tmp: [2]u8 = [0; 2];
        * = writeU16BE(tmp[0..2], 0, val);
        return _.writeAt(place.offset, tmp[0..2]);
    }

    /// Backpatch a previously reserved `Place` with a big-endian `u32`.
    pub fn patchU32(*_, place: Place, val: u32): ProtoErr!void {
        if (place.size != 4 || place.endOffset() > _.buffer.items.len) {
            return error.BufferTooSmall;
        }
        let tmp: [4]u8 = [0; 4];
        * = writeU32BE(tmp[0..4], 0, val);
        return _.writeAt(place.offset, tmp[0..4]);
    }

    /// Compute the number of bytes emitted since `place.endOffset()` and patch it as a `u16` length.
    pub fn patchLenU16(*_, place: Place): ProtoErr!u16 {
        const start = place.endOffset();
        if (_.offset < start) {
            return error.BufferTooSmall;
        }
        const written = _.offset - start;
        if (written > 65535) {
            return error.MaxBufferSizeExceeded;
        }
        const len_u16 = written as u16;
        _.patchU16(place, len_u16)?;
        return len_u16;
    }

    /// Look up an existing compression pointer offset for an uncompressed wire suffix.
    pub fn findNamePointer(wire_suffix: []const u8): u16? {
        if (_.mode == EncodeMode.Signing || wire_suffix.len == 0) {
            return null;
        }
        let i: usize = 0;
        while (i < _.name_pointers.items.len) {
            const entry = _.name_pointers.items[i];
            if (wireNameEqIgnoreCase(entry.wireSlice(), wire_suffix)) {
                return entry.offset;
            }
            i += 1;
        }
        return null;
    }

    /// Register a compression pointer for an uncompressed wire suffix at `offset`.
    pub fn registerNamePointer(*_, offset: usize, wire_suffix: []const u8): ProtoErr!void {
        if (_.mode == EncodeMode.Signing) {
            return;
        }
        if (offset > MAX_COMPRESSION_OFFSET || wire_suffix.len == 0 || wire_suffix.len > MAX_NAME_WIRE_LEN) {
            return;
        }
        // Avoid duplicate entries for the same suffix.
        if (_.findNamePointer(wire_suffix) != null) {
            return;
        }
        const entry = NamePointerEntry.init(offset as u16, wire_suffix);
        _.name_pointers.push(entry) catch return error.OutOfMemory;
    }

    /// Emit a 2-byte RFC 1035 compression pointer (`0xC000 | offset`).
    pub fn emitCompressionPointer(*_, target_offset: u16): ProtoErr!void {
        if ((target_offset as usize) > MAX_COMPRESSION_OFFSET) {
            return error.PointerNotPriorToLabel;
        }
        const ptr: u16 = 0xC000 | target_offset;
        return _.emitU16(ptr);
    }

    /// Number of compression pointer entries currently tracked.
    pub fn pointerCount(): usize {
        return _.name_pointers.items.len;
    }
}

/// DNS binary wire decoder over an immutable byte slice with bounds checking and pointer jumps.
@[Copy, Clone, Debug]
pub struct BinDecoder {
    buffer: []const u8 = "";
    index: usize = 0;

    pub static fn init(buffer: []const u8): BinDecoder {
        return BinDecoder {
            buffer: buffer,
            index: 0,
        };
    }

    pub static fn initWithOffset(buffer: []const u8, offset: usize): ProtoErr!BinDecoder {
        if (offset > buffer.len) {
            return error.NotEnoughBytes;
        }
        return BinDecoder {
            buffer: buffer,
            index: offset,
        };
    }

    /// Create a cloned decoder positioned at `new_index` (used for following compression pointers).
    pub fn cloneAt(new_index: usize): ProtoErr!BinDecoder {
        if (new_index > _.buffer.len) {
            return error.NotEnoughBytes;
        }
        return BinDecoder {
            buffer: _.buffer,
            index: new_index,
        };
    }

    pub fn getIndex(): usize {
        return _.index;
    }

    pub fn setIndex(*_, new_index: usize): ProtoErr!void {
        if (new_index > _.buffer.len) {
            return error.NotEnoughBytes;
        }
        _.index = new_index;
    }

    pub fn len(): usize {
        return _.buffer.len;
    }

    pub fn remaining(): usize {
        if (_.index >= _.buffer.len) {
            return 0;
        }
        return _.buffer.len - _.index;
    }

    pub fn isEmpty(): bool {
        return _.index >= _.buffer.len;
    }

    pub fn fullBuffer(): []const u8 {
        return _.buffer;
    }

    pub fn remainingSlice(): []const u8 {
        if (_.index >= _.buffer.len) {
            return "";
        }
        return _.buffer[_.index.._.buffer.len];
    }

    pub fn sliceFrom(start: usize): []const u8 {
        if (start > _.index || _.index > _.buffer.len) {
            return "";
        }
        return _.buffer[start.._.index];
    }

    pub fn peek(): u8? {
        if (_.index >= _.buffer.len) {
            return null;
        }
        return _.buffer[_.index];
    }

    pub fn peekU16(): u16? {
        return readU16BE(_.buffer, _.index);
    }

    pub fn peekSlice(n: usize): ([]const u8)? {
        if (n > _.remaining()) {
            return null;
        }
        return _.buffer[_.index..(_.index + n)];
    }

    pub fn advance(*_, n: usize): ProtoErr!void {
        if (n > _.remaining()) {
            return error.NotEnoughBytes;
        }
        _.index += n;
    }

    pub fn pop(*_): ProtoErr!RestrictU8 {
        if (_.index >= _.buffer.len) {
            return error.NotEnoughBytes;
        }
        const b = _.buffer[_.index];
        _.index += 1;
        return RestrictU8.init(b);
    }

    pub fn readU8(*_): ProtoErr!RestrictU8 {
        return _.pop();
    }

    pub fn readU16(*_): ProtoErr!RestrictU16 {
        if (v := readU16BE(_.buffer, _.index)) {
            _.index += 2;
            return RestrictU16.init(v);
        }
        return error.NotEnoughBytes;
    }

    pub fn readU32(*_): ProtoErr!RestrictU32 {
        if (v := readU32BE(_.buffer, _.index)) {
            _.index += 4;
            return RestrictU32.init(v);
        }
        return error.NotEnoughBytes;
    }

    pub fn readI32(*_): ProtoErr!i32 {
        const raw = (_.readU32()?).unverified();
        return @bitCast(raw);
    }

    pub fn readU48(*_): ProtoErr!u64 {
        if (_.remaining() < 6) {
            return error.NotEnoughBytes;
        }
        const b = _.buffer[_.index..(_.index + 6)];
        _.index += 6;
        const val: u64 = ((b[0] as u64) << 40)
            | ((b[1] as u64) << 32)
            | ((b[2] as u64) << 24)
            | ((b[3] as u64) << 16)
            | ((b[4] as u64) << 8)
            | (b[5] as u64);
        return val;
    }

    pub fn readU64(*_): ProtoErr!u64 {
        if (v := readU64BE(_.buffer, _.index)) {
            _.index += 8;
            return v;
        }
        return error.NotEnoughBytes;
    }

    pub fn readSlice(*_, n: usize): ProtoErr!RestrictSlice {
        if (n > _.remaining()) {
            return error.NotEnoughBytes;
        }
        const s = _.buffer[_.index..(_.index + n)];
        _.index += n;
        return RestrictSlice.init(s);
    }

    pub fn readVec(*_, alloc: std.mem.Allocator, n: usize): ProtoErr![]u8 {
        const s = (_.readSlice(n)?).unverified();
        let out = unsafe { alloc.alloc(u8, s.len) } catch return error.OutOfMemory;
        let i: usize = 0;
        while (i < s.len) {
            out[i] = s[i];
            i += 1;
        }
        return out;
    }

    /// Read a DNS `<character-string>` (1-byte length followed by payload bytes).
    pub fn readCharacterData(*_): ProtoErr!RestrictSlice {
        const len_byte = (_.pop()?).unverified() as usize;
        return _.readSlice(len_byte);
    }

    /// Read a 4-byte IPv4 address in network byte order.
    pub fn readIpv4(*_): ProtoErr![4]u8 {
        const s = (_.readSlice(4)?).unverified();
        const out: [4]u8 = [s[0], s[1], s[2], s[3]];
        return out;
    }

    /// Read a 16-byte IPv6 address in network byte order.
    pub fn readIpv6(*_): ProtoErr![16]u8 {
        const s = (_.readSlice(16)?).unverified();
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) {
            out[i] = s[i];
            i += 1;
        }
        return out;
    }

    /// Create a sub-decoder restricted to the next `n` bytes, advancing this decoder by `n`.
    /// Note: does NOT preserve earlier message bytes for compression pointers; use `boundedEnd` when
    /// decoding RDATA that may contain compressed domain names.
    pub fn subDecoder(*_, n: usize): ProtoErr!BinDecoder {
        const s = (_.readSlice(n)?).unverified();
        return BinDecoder.init(s);
    }

    /// Return a new decoder sharing the full message prefix up to `_.index + n` for compression pointers,
    /// starting at `_.index`, and advance this decoder by `n`.
    pub fn readBoundedSliceDecoder(*_, n: usize): ProtoErr!BinDecoder {
        if (n > _.remaining()) {
            return error.NotEnoughBytes;
        }
        const start = _.index;
        const end = start + n;
        _.index = end;
        return BinDecoder {
            buffer: _.buffer[0..end],
            index: start,
        };
    }

    /// Verify that a bounded read consumed exactly `expected_len` bytes starting from `start_index`.
    pub fn verifyConsumed(start_index: usize, expected_len: usize): ProtoErr!void {
        if (_.index < start_index) {
            return error.IncorrectRDataLengthRead;
        }
        const consumed = _.index - start_index;
        if (consumed != expected_len) {
            return error.IncorrectRDataLengthRead;
        }
    }
}

/// Compare two byte slices in canonical lexicographical order (RFC 4034 §6.3).
pub fn compareWireBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) { return -1; }
        if (a[i] > b[i]) { return 1; }
        i += 1;
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

/// Helper to duplicate a byte slice using `alloc`.
pub fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): ProtoErr![]u8 {
    let out = unsafe { alloc.alloc(u8, src.len) } catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < src.len) {
        out[i] = src[i];
        i += 1;
    }
    return out;
}

/// Helper to compare two byte slices for equality via `cap:bin`.
pub fn wireBytesEq(a: []const u8, b: []const u8): bool {
    return bytesEq(a, b);
}

/// Helper to encode a byte slice as uppercase hex into `dst`.
pub fn encodeHexUpperInto(dst: []u8, src: []const u8): ProtoErr![]const u8 {
    const hex_chars = "0123456789ABCDEF";
    if (dst.len < src.len * 2) {
        return error.BufferTooSmall;
    }
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        dst[i * 2] = hex_chars[(b >> 4) as usize];
        dst[i * 2 + 1] = hex_chars[(b & 0x0F) as usize];
        i += 1;
    }
    return dst[0..(src.len * 2)];
}

/// Helper to encode a byte slice as lowercase hex into `dst`.
pub fn encodeHexLowerInto(dst: []u8, src: []const u8): ProtoErr![]const u8 {
    const hex_chars = "0123456789abcdef";
    if (dst.len < src.len * 2) {
        return error.BufferTooSmall;
    }
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        dst[i * 2] = hex_chars[(b >> 4) as usize];
        dst[i * 2 + 1] = hex_chars[(b & 0x0F) as usize];
        i += 1;
    }
    return dst[0..(src.len * 2)];
}

/// Decode a single ASCII hex character to its 4-bit nibble value.
pub fn hexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') { return ch - '0'; }
    if (ch >= 'a' && ch <= 'f') { return ch - 'a' + 10; }
    if (ch >= 'A' && ch <= 'F') { return ch - 'A' + 10; }
    return null;
}

/// Decode an ASCII hex string (ignoring optional internal whitespace) into `dst`.
pub fn decodeHexInto(dst: []u8, src: []const u8): ProtoErr![]u8 {
    let out_len: usize = 0;
    let high_nibble: u8? = null;
    let i: usize = 0;
    while (i < src.len) {
        const ch = src[i];
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            i += 1;
            continue;
        }
        const nib = hexNibble(ch) ?? return error.InvalidHex;
        if (hi := high_nibble) {
            if (out_len >= dst.len) {
                return error.BufferTooSmall;
            }
            dst[out_len] = (hi << 4) | nib;
            out_len += 1;
            high_nibble = null;
        } else {
            high_nibble = nib;
        }
        i += 1;
    }
    if (high_nibble != null) {
        return error.InvalidHex;
    }
    return dst[0..out_len];
}

/// Decode an ASCII hex string into an allocated byte buffer.
pub fn decodeHexAlloc(alloc: std.mem.Allocator, src: []const u8): ProtoErr![]u8 {
    let out = OwnedBytes.init(alloc);
    let high_nibble: u8? = null;
    let i: usize = 0;
    while (i < src.len) {
        const ch = src[i];
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
            i += 1;
            continue;
        }
        const nib = hexNibble(ch) ?? return error.InvalidHex;
        if (hi := high_nibble) {
            out.appendByte((hi << 4) | nib) catch return error.OutOfMemory;
            high_nibble = null;
        } else {
            high_nibble = nib;
        }
        i += 1;
    }
    if (high_nibble != null) {
        return error.InvalidHex;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

// ============================================================================
// Zero-Heap FixedBinEncoder, EncoderCheckpoint & Wire Scanning Helpers
// ============================================================================

/// Saved rollback checkpoint for a `BinEncoder` (used for RFC 1035 §4.1.1 UDP truncation rollback).
@[Copy, Clone, Debug]
pub struct EncoderCheckpoint {
    offset: usize = 0;
    buf_len: usize = 0;
    pointer_count: usize = 0;

    pub static fn capture(enc: *const BinEncoder): EncoderCheckpoint {
        return EncoderCheckpoint {
            offset: enc.offset,
            buf_len: enc.buffer.items.len,
            pointer_count: enc.name_pointers.items.len,
        };
    }

    pub fn restore(enc: *BinEncoder) {
        enc.truncate(_.buf_len);
        enc.offset = _.offset;
        if (_.pointer_count < enc.name_pointers.items.len) {
            enc.name_pointers.truncate(_.pointer_count);
        }
    }
}

/// Zero-allocation DNS binary wire encoder backed by a caller-owned fixed byte slice.
/// Ideal for stack-allocated 512-byte UDP queries and hot-path packet encoding.
pub struct FixedBinEncoder {
    buf: []u8;
    offset: usize = 0;

    pub static fn init(buf: []u8): FixedBinEncoder {
        return FixedBinEncoder { buf: buf, offset: 0 };
    }

    pub fn getOffset(): usize { return _.offset; }
    pub fn remaining(): usize { return _.buf.len - _.offset; }
    pub fn asWrittenSlice(): []const u8 { return _.buf[0.._.offset]; }
    pub fn reset(*_) { _.offset = 0; }

    pub fn emit(*_, b: u8): ProtoErr!void {
        if (_.offset >= _.buf.len) { return error.MaxBufferSizeExceeded; }
        _.buf[_.offset] = b;
        _.offset += 1;
    }

    pub fn emitU16(*_, val: u16): ProtoErr!void {
        if (_.offset + 2 > _.buf.len) { return error.MaxBufferSizeExceeded; }
        * = writeU16BE(_.buf, _.offset, val);
        _.offset += 2;
    }

    pub fn emitU32(*_, val: u32): ProtoErr!void {
        if (_.offset + 4 > _.buf.len) { return error.MaxBufferSizeExceeded; }
        * = writeU32BE(_.buf, _.offset, val);
        _.offset += 4;
    }

    pub fn emitU64(*_, val: u64): ProtoErr!void {
        if (_.offset + 8 > _.buf.len) { return error.MaxBufferSizeExceeded; }
        * = writeU64BE(_.buf, _.offset, val);
        _.offset += 8;
    }

    pub fn emitVec(*_, data: []const u8): ProtoErr!void {
        if (_.offset + data.len > _.buf.len) { return error.MaxBufferSizeExceeded; }
        let i: usize = 0;
        while (i < data.len) {
            _.buf[_.offset + i] = data[i];
            i += 1;
        }
        _.offset += data.len;
    }

    pub fn emitCharacterData(*_, data: []const u8): ProtoErr!void {
        if (data.len > MAX_CHARACTER_DATA_LEN) { return error.CharacterDataTooLong; }
        _.emit(data.len as u8)?;
        return _.emitVec(data);
    }
}

/// Fast zero-allocation wire domain name skipper (advances `decoder` past a wire name or compression pointer).
pub fn skipWireName(decoder: *BinDecoder): ProtoErr!usize {
    const start = decoder.getIndex();
    let total_len: usize = 0;
    while (true) {
        const b = (decoder.pop()?).unverified();
        if (b == 0) {
            total_len += 1;
            break;
        }
        const high = b & COMPRESSION_POINTER_MASK;
        if (high == COMPRESSION_POINTER_MASK) {
            * = decoder.pop()?;
            total_len += 2;
            break;
        }
        if (high != 0) {
            return error.UnrecognizedLabelCode;
        }
        const label_len = b as usize;
        total_len += 1 + label_len;
        if (total_len > MAX_NAME_WIRE_LEN) {
            return error.DomainNameTooLong;
        }
        decoder.advance(label_len)?;
    }
    return decoder.getIndex() - start;
}

/// Peek the 16-bit DNS message transaction ID from a raw packet buffer without advancing a decoder.
pub fn peekDnsMessageId(packet: []const u8): u16? {
    return readU16BE(packet, 0);
}

/// Peek the 16-bit DNS header flags word from a raw packet buffer.
pub fn peekDnsHeaderFlags(packet: []const u8): u16? {
    return readU16BE(packet, 2);
}

/// Extract the 4-bit RCODE from a raw DNS header flags word.
pub fn headerFlagsRcode(flags: u16): u8 {
    return (flags & 0x000F) as u8;
}

/// Extract the 4-bit OPCODE from a raw DNS header flags word.
pub fn headerFlagsOpcode(flags: u16): u8 {
    return ((flags >> 11) & 0x000F) as u8;
}
