// HPACK utilities & error definitions (ported from hpack.js/lib/hpack/utils.js)
const std = @import("std");

pub err HpackError {
    ZeroIndexedField,
    IndexedFieldOob,
    TableSizeTooLarge,
    TableSizeSanityCheckFailed,
    BufferTooSmallForInt,
    IncompleteInteger,
    IntegerOverflow,
    NotEnoughOctetsForString,
    EosInEncoding,
    InvalidHuffmanPadding,
    InvalidHuffmanCode,
    OutOfMemory,
}

/// Converts a byte slice into an owned ASCII/Latin-1 string copy.
pub fn stringify(allocator: std.mem.Allocator, arr: []const u8): HpackError![]u8 {
    return unsafe { allocator.dupe(u8, arr) } catch return HpackError.OutOfMemory;
}

/// Converts a UTF-8/ASCII string into an owned byte array (matching hpack.js utils.toArray).
pub fn toArray(allocator: std.mem.Allocator, str: []const u8): HpackError![]u8 {
    return unsafe { allocator.dupe(u8, str) } catch return HpackError.OutOfMemory;
}

/// Compares two byte slices for exact equality.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

/// Computes RFC 7541 §4.1 entry size: name.len + value.len + 32.
pub fn entrySize(name_len: usize, value_len: usize): usize {
    return name_len + value_len + 32;
}
