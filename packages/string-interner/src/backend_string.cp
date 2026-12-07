// StringBackend: single contiguous string buffer + end offsets (crates.io/string-interner@0.20.0)
const std = @import("std");
import {
    InternerError,
    DefaultSymbol,
    expectValidSymbol,
    SymbolEntry,
} from "./symbol";

/// Represents a `[start, end)` byte range into the `StringBackend` buffer.
pub struct Span {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        return _.end - _.start;
    }

    pub fn eql(other: Span): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// An interner backend that accumulates all interned string contents into one
/// contiguous byte buffer, tracking end offsets in a separate `ends` vector.
///
/// Characteristics:
/// - Fill: good | Resolve: ok | Allocations: good | Footprint: good
/// - Contiguous symbols: yes | Iteration: good
pub fn StringBackend(comptime S: type): type {
    return struct {
        const Self = @This();
        pub const Symbol = S;
        pub const Entry = SymbolEntry(S);

        ends: std.ArrayList(usize),
        buffer: std.ArrayList(u8),

        /// Iterator yielding `(symbol, string)` pairs in insertion order.
        pub const Iter = struct {
            backend: *const Self,
            start: usize,
            index: usize,

            pub fn next(*_): Entry? {
                if (_.index >= _.backend.ends.items.len) return null;
                const id = _.index;
                const to = _.backend.ends.items[id];
                const start_pos = _.start;
                _.start = to;
                _.index += 1;
                const sym = S.tryFromUsize(id) ?? return null;
                return Entry {
                    symbol: sym,
                    str: _.backend.spanToStr(Span { start: start_pos, end: to }),
                };
            }

            pub fn remaining(): usize {
                return _.backend.ends.items.len - _.index;
            }
        };

        /// Create a new empty `StringBackend`.
        pub static fn init(): Self {
            return Self {
                ends: std.ArrayList(usize).empty,
                buffer: std.ArrayList(u8).empty,
            };
        }

        /// Create a new `StringBackend` preallocated for `cap` strings.
        /// Uses Google's approximate average word length of 5 bytes.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize) -> InternerError!Self {
            const default_word_len: usize = 5;
            let ends = std.ArrayList(usize).initCapacity(alloc, cap) catch return InternerError.OutOfMemory;
            errdefer ends.deinit(alloc);
            let buffer = std.ArrayList(u8).initCapacity(alloc, cap * default_word_len) catch return InternerError.OutOfMemory;
            return Self {
                ends: ends,
                buffer: buffer,
            };
        }

        /// Release all heap memory owned by this backend.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.ends.deinit(alloc);
            _.buffer.deinit(alloc);
        }

        /// Deep-clone this backend using `alloc`.
        pub fn clone(alloc: std.mem.Allocator) -> InternerError!Self {
            let ends = std.ArrayList(usize).initCapacity(alloc, _.ends.items.len) catch return InternerError.OutOfMemory;
            errdefer ends.deinit(alloc);
            ends.appendSlice(alloc, _.ends.items) catch return InternerError.OutOfMemory;

            let buffer = std.ArrayList(u8).initCapacity(alloc, _.buffer.items.len) catch return InternerError.OutOfMemory;
            errdefer buffer.deinit(alloc);
            buffer.appendSlice(alloc, _.buffer.items) catch return InternerError.OutOfMemory;

            return Self {
                ends: ends,
                buffer: buffer,
            };
        }

        /// Return the number of interned strings stored in this backend.
        pub fn len(): usize {
            return _.ends.items.len;
        }

        /// Return `true` if no strings have been interned.
        pub fn isEmpty(): bool {
            return _.ends.items.len == 0;
        }

        /// Return the slice associated with `span`.
        pub fn spanToStr(span: Span): []const u8 {
            return _.buffer.items[span.start..span.end];
        }

        /// Map a symbol to its `[start, end)` byte span, or `null` if invalid.
        pub fn symbolToSpan(symbol: S): Span? {
            const idx = symbol.toUsize();
            if (idx >= _.ends.items.len) return null;
            const to = _.ends.items[idx];
            const start_pos: usize = if (idx == 0) 0 else _.ends.items[idx - 1];
            return Span { start: start_pos, end: to };
        }

        /// Unchecked symbol-to-span lookup; caller must guarantee `symbol` is valid.
        pub fn symbolToSpanUnchecked(symbol: S): Span {
            const idx = symbol.toUsize();
            const to = _.ends.items[idx];
            const start_pos: usize = if (idx == 0) 0 else _.ends.items[idx - 1];
            return Span { start: start_pos, end: to };
        }

        /// Intern `str_val` by appending it to the contiguous buffer and recording its end offset.
        pub fn intern(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!S {
            const sym = try expectValidSymbol(S, _.ends.items.len);
            _.buffer.appendSlice(alloc, str_val) catch return InternerError.OutOfMemory;
            const to = _.buffer.items.len;
            _.ends.append(alloc, to) catch {
                _.buffer.shrinkRetainingCapacity(to - str_val.len);
                return InternerError.OutOfMemory;
            };
            return sym;
        }

        /// Intern a static string (forwards to `intern` for `StringBackend`).
        pub fn internStatic(*_, alloc: std.mem.Allocator, str_val: []const u8) -> InternerError!S {
            return _.intern(alloc, str_val);
        }

        /// Shrink internal capacities to fit currently stored strings.
        pub fn shrinkToFit(*_, alloc: std.mem.Allocator) {
            _.ends.shrinkAndFree(alloc, _.ends.items.len);
            _.buffer.shrinkAndFree(alloc, _.buffer.items.len);
        }

        /// Resolve `symbol` to its interned string slice, or `null` if out of bounds.
        pub fn resolve(symbol: S): ([]const u8)? {
            const span = _.symbolToSpan(symbol) ?? return null;
            return _.spanToStr(span);
        }

        /// Unchecked resolution; caller guarantees `symbol` came from this backend.
        pub fn resolveUnchecked(symbol: S): []const u8 {
            return _.spanToStr(_.symbolToSpanUnchecked(symbol));
        }

        /// Create an iterator over all `(symbol, string)` entries.
        pub fn iter(): Iter {
            return Iter {
                backend: _,
                start: 0,
                index: 0,
            };
        }

        /// Compare two `StringBackend` instances for sequence equality.
        pub fn eql(other: *const Self): bool {
            if (_.ends.items.len != other.ends.items.len) return false;
            let it_a = _.iter();
            let it_b = other.iter();
            while (a := it_a.next()) {
                const b = it_b.next() ?? return false;
                if (!std.mem.eql(u8, a.str, b.str)) return false;
            }
            return true;
        }
    };
}

/// The default backend recommended for general use (`StringBackend(DefaultSymbol)`).
pub const DefaultBackend = StringBackend(DefaultSymbol);
