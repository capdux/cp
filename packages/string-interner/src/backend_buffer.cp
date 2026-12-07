// BufferBackend: compact var7-length-prefixed single-buffer backend (crates.io/string-interner@0.20.0)
const std = @import("std");
import {
    InternerError,
    expectValidSymbol,
    SymbolEntry,
} from "./symbol";

/// Result of decoding a var7-encoded `usize`.
pub struct VarUsizeDecoded {
    pub value: usize,
    pub bytes_read: usize,
}

/// Encode `value` using variable-length 7-bit encoding (LEB128/var7) into `buffer`.
/// Returns the number of bytes written.
pub fn encodeVarUsize(alloc: std.mem.Allocator, buffer: *std.ArrayList(u8), input: usize) -> InternerError!usize {
    if (input <= 0x7F) {
        buffer.append(alloc, @intCast(input)) catch return InternerError.OutOfMemory;
        return 1;
    }
    let value = input;
    let len_chunks: usize = 0;
    while (true) {
        let chunk: u8 = @as(u8, @intCast(value & 0x7F));
        value >>= 7;
        if (value != 0) {
            chunk |= 0x80;
        }
        buffer.append(alloc, chunk) catch return InternerError.OutOfMemory;
        len_chunks += 1;
        if (value == 0) break;
    }
    return len_chunks;
}

/// Decode a var7-encoded `usize` from `buffer` with bounds and overflow checks.
pub fn decodeVarUsize(buffer: []const u8): VarUsizeDecoded? {
    if (buffer.len == 0) return null;
    const first = buffer[0];
    if (first <= 0x7F) {
        return VarUsizeDecoded { value: @as(usize, first), bytes_read: 1 };
    }
    return decodeVarUsizeCold(buffer);
}

fn decodeVarUsizeCold(buffer: []const u8): VarUsizeDecoded? {
    const bit_width: usize = @bitSizeOf(usize);
    let result: usize = 0;
    let i: usize = 0;
    while (true) {
        if (i >= buffer.len) return null;
        const byte = buffer[i];
        const shift = i * 7;
        if (shift >= bit_width) return null;
        const low: usize = @as(usize, byte & 0x7F);
        const shift_amt: std.math.Log2Int(usize) = @intCast(shift);
        // Check for shift overflow
        if ((low << shift_amt) >> shift_amt != low) return null;
        const shifted = low << shift_amt;
        const sum_ov = @addWithOverflow(result, shifted);
        if (sum_ov[1] != 0) return null;
        result = sum_ov[0];
        if ((byte & 0x80) == 0) break;
        i += 1;
    }
    return VarUsizeDecoded { value: result, bytes_read: i + 1 };
}

/// Unchecked var7 decode for trusted offsets inside `BufferBackend`.
pub fn decodeVarUsizeUnchecked(buffer: []const u8): VarUsizeDecoded {
    const first = buffer[0];
    if (first <= 0x7F) {
        return VarUsizeDecoded { value: @as(usize, first), bytes_read: 1 };
    }
    let result: usize = 0;
    let i: usize = 0;
    while (true) {
        const byte = buffer[i];
        const shift_amt: std.math.Log2Int(usize) = @intCast(i * 7);
        result += @as(usize, byte & 0x7F) << shift_amt;
        if ((byte & 0x80) == 0) break;
        i += 1;
    }
    return VarUsizeDecoded { value: result, bytes_read: i + 1 };
}

struct ResolvedBufferSlice {
    bytes: []const u8,
    next_index: usize,
}

/// An interner backend that packs all interned strings with var7 length prefixes
/// into a single byte buffer for minimal memory footprint.
///
/// Note: returned symbols are byte offsets and are NOT contiguous.
pub fn BufferBackend(comptime S: type): type {
    return struct {
        const Self = @This();
        pub const Symbol = S;
        pub const Entry = SymbolEntry(S);

        len_strings: usize,
        buffer: std.ArrayList(u8),

        /// Exact-size iterator over all `(symbol, string)` entries.
        pub const Iter = struct {
            backend: *const Self,
            remaining_count: usize,
            next_offset: usize,

            pub fn len(): usize {
                return _.remaining_count;
            }

            pub fn next(*_): Entry? {
                const resolved = _.backend.resolveIndexToStr(_.next_offset) ?? return null;
                const sym = S.tryFromUsize(_.next_offset) ?? return null;
                _.next_offset = resolved.next_index;
                _.remaining_count -= 1;
                return Entry {
                    symbol: sym,
                    str: resolved.bytes,
                };
            }
        };

        /// Create a new empty `BufferBackend`.
        pub static fn init(): Self {
            return Self {
                len_strings: 0,
                buffer: std.ArrayList(u8).empty,
            };
        }

        /// Create a new `BufferBackend` preallocated for `cap` strings.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> InternerError!Self {
            const len_usize: usize = @sizeOf(usize);
            const default_str_len: usize = 5;
            const bytes_per_string = default_str_len + len_usize;
            let buf = std.ArrayList(u8).initCapacity(alloc, cap * bytes_per_string) catch return InternerError.OutOfMemory;
            return Self {
                len_strings: 0,
                buffer: buf,
            };
        }

        /// Release all heap memory owned by this backend.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.buffer.deinit(alloc);
            _.len_strings = 0;
        }

        /// Deep-clone this backend using `alloc`.
        pub fn clone(alloc: std.mem.Allocator) -> InternerError!Self {
            let buf = std.ArrayList(u8).initCapacity(alloc, _.buffer.items.len) catch return InternerError.OutOfMemory;
            errdefer buf.deinit(alloc);
            buf.appendSlice(alloc, _.buffer.items) catch return InternerError.OutOfMemory;
            return Self {
                len_strings: _.len_strings,
                buffer: buf,
            };
        }

        /// Return the number of interned strings.
        pub fn len(): usize {
            return _.len_strings;
        }

        /// Return `true` if no strings have been interned.
        pub fn isEmpty(): bool {
            return _.len_strings == 0;
        }

        fn resolveIndexToStr(index: usize): ResolvedBufferSlice? {
            if (index >= _.buffer.items.len) return null;
            const tail = _.buffer.items[index.._.buffer.items.len];
            const decoded = decodeVarUsize(tail) ?? return null;
            const index_str = index + decoded.bytes_read;
            const end_ov = @addWithOverflow(index_str, decoded.value);
            if (end_ov[1] != 0 or end_ov[0] > _.buffer.items.len) return null;
            return ResolvedBufferSlice {
                bytes: _.buffer.items[index_str..end_ov[0]],
                next_index: end_ov[0],
            };
        }

        fn resolveIndexToStrUnchecked(index: usize): []const u8 {
            const tail = _.buffer.items[index.._.buffer.items.len];
            const decoded = decodeVarUsizeUnchecked(tail);
            const index_str = index + decoded.bytes_read;
            return _.buffer.items[index_str..index_str + decoded.value];
        }

        /// Intern `str_val` into the single buffer with a var7 length prefix.
        pub fn intern(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!S {
            const start_offset = _.buffer.items.len;
            const sym = try expectValidSymbol(S, start_offset);
            * = try encodeVarUsize(alloc, &_.buffer, str_val.len);
            _.buffer.appendSlice(alloc, str_val) catch {
                _.buffer.shrinkRetainingCapacity(start_offset);
                return InternerError.OutOfMemory;
            };
            _.len_strings += 1;
            return sym;
        }

        /// Intern a static string (forwards to `intern`).
        pub fn internStatic(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!S {
            return _.intern(alloc, str_val);
        }

        /// Shrink buffer capacity to fit exact stored byte length.
        pub fn shrinkToFit(*_, alloc: std.mem.Allocator) {
            _.buffer.shrinkAndFree(alloc, _.buffer.items.len);
        }

        /// Resolve `symbol` with full bounds and UTF-8 validation.
        pub fn resolve(symbol: S): ([]const u8)? {
            const resolved = _.resolveIndexToStr(symbol.toUsize()) ?? return null;
            if (!std.unicode.utf8ValidateSlice(resolved.bytes)) return null;
            return resolved.bytes;
        }

        /// Unchecked resolution; caller guarantees `symbol` came from this backend.
        pub fn resolveUnchecked(symbol: S): []const u8 {
            return _.resolveIndexToStrUnchecked(symbol.toUsize());
        }

        /// Create an iterator over all `(symbol, string)` entries.
        pub fn iter(): Iter {
            return Iter {
                backend: _,
                remaining_count: _.len_strings,
                next_offset: 0,
            };
        }

        /// Compare two `BufferBackend` instances for equality.
        pub fn eql(other: *const Self): bool {
            return _.len_strings == other.len_strings and std.mem.eql(u8, _.buffer.items, other.buffer.items);
        }
    };
}
