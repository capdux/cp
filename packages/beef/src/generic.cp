// Port of `beef/src/generic.rs` & `beef/src/traits.rs` — Generic compact `Cow`.
//
// `GenericCow(T, Cap)` stores:
//   - `ptr: [*]const T`  (1 word)
//   - `fat: usize`       (1 word: length for `Wide`, or `(cap << 32) | len` for `Lean`)
//   - `cap: Cap.Field`   (1 word `usize` for `Wide`, 0 bytes `void` for `Lean`)
//
// Total size on 64-bit:
//   - `beef.Cow(T)`      (`Wide`): 3 words (24 bytes)
//   - `beef.LeanCow(T)`  (`Lean`): 2 words (16 bytes)

const std = @import("std");
import { Wide, Unpacked } from "./wide.cp";
import { Lean } from "./lean.cp";

/// Errors returned by `beef` operations.
export const BeefError = error {
    NotBorrowed,
    CapacityOutOfBounds,
    LengthOutOfBounds,
    OutOfMemory,
};

/// Generic compact clone-on-write smart pointer for slices `[T]` and UTF-8
/// strings (`T = u8`).
///
/// Mirrors `beef::generic::Cow<'a, T, U>` with exact 3-word (`Wide`) and
/// 2-word (`Lean`) layouts.
export fn GenericCow(comptime T: type, comptime Cap: type) -> type {
    return struct {
        const Self = @This();
        const EmptySentinel = struct {
            var empty: [0]T = .{};
        };

        /// Pointer to borrowed or heap-owned contiguous element buffer.
        ptr: [*]const T,
        /// Packed length (and capacity for `Lean`). Always read via `Cap`.
        fat: usize,
        /// Capacity word for `Wide`, zero-sized `void` for `Lean`.
        cap: Cap.Field,

        // ====================================================================
        // Constructors
        // ====================================================================

        /// Creates a borrowed `Cow` referencing `slice` with zero allocation.
        pub static fn borrowed(slice: []const T) -> Self {
            const parts = Cap.empty(slice.len);
            return Self {
                ptr: slice.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Creates a `const`-compatible borrowed `Cow` from a UTF-8 string slice.
        /// Mirrors `beef::Cow::const_str` and `beef::lean::Cow::const_str`.
        pub static fn constStr(val: []const u8) -> Self {
            if (T != u8) {
                @compileError("constStr is only available for Cow(u8)");
            }
            const parts = Cap.empty(val.len);
            return Self {
                ptr: val.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Creates a `const`-compatible borrowed `Cow` from a slice `[]const T`.
        /// Mirrors `beef::Cow::const_slice`.
        pub static fn constSlice(val: []const T) -> Self {
            const parts = Cap.empty(val.len);
            return Self {
                ptr: val.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Creates an empty borrowed `Cow` with length 0 and capacity 0.
        pub static fn default() -> Self {
            return Self.borrowed(&EmptySentinel.empty);
        }

        /// Takes ownership of an already-allocated `ArrayListUnmanaged(T)` buffer.
        /// If `list.capacity == 0`, collapses cleanly to a borrowed empty slice
        /// (matching upstream `beef::Cow::owned(String::new())`).
        pub static fn owned(list: std.ArrayListUnmanaged(T)) -> !Self {
            if (list.capacity == 0) {
                return Self.default();
            }
            const parts = try Cap.store(list.items.len, list.capacity);
            return Self {
                ptr: list.items.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Takes ownership of a raw allocated slice `buf` where `len == cap == buf.len`.
        pub static fn ownedSlice(buf: []T) -> !Self {
            if (buf.len == 0) {
                return Self.default();
            }
            const parts = try Cap.store(buf.len, buf.len);
            return Self {
                ptr: buf.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Allocates an owned copy of `slice` using `alloc`.
        /// If `slice.len == 0`, returns an empty borrowed `Cow` without allocating.
        pub static fn ownedCopy(alloc: std.mem.Allocator, slice: []const T) -> !Self {
            if (slice.len == 0) {
                return Self.default();
            }
            const copy = try unsafe { alloc.dupe(T, slice) };
            errdefer { unsafe { alloc.free(copy); } }
            const parts = try Cap.store(copy.len, copy.len);
            return Self {
                ptr: copy.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Allocates an owned `Cow` with at least `initial_cap` pre-allocated capacity.
        pub static fn withCapacity(alloc: std.mem.Allocator, initial_cap: usize) -> !Self {
            if (initial_cap == 0) {
                return Self.default();
            }
            const buf = try unsafe { alloc.alloc(T, initial_cap) };
            errdefer { unsafe { alloc.free(buf); } }
            const parts = try Cap.store(0, buf.len);
            return Self {
                ptr: buf.ptr,
                fat: parts.fat,
                cap: parts.cap,
            };
        }

        /// Constructs a `Cow` from raw `(ptr, len, capacity)` parts.
        pub static fn fromRawParts(raw_ptr: [*]const T, length: usize, cap_val: usize) -> !Self {
            if (cap_val == 0) {
                const parts = Cap.empty(length);
                return Self { ptr: raw_ptr, fat: parts.fat, cap: parts.cap };
            }
            const parts = try Cap.store(length, cap_val);
            return Self { ptr: raw_ptr, fat: parts.fat, cap: parts.cap };
        }

        // ====================================================================
        // Destruction & Ownership Transitions
        // ====================================================================

        /// Frees the owned heap buffer if `isOwned()`, otherwise a no-op.
        pub fn deinit(alloc: std.mem.Allocator) {
            if (nz := Cap.maybe(_.fat, _.cap)) {
                const u = Cap.unpack(_.fat, nz);
                const full: []T = @constCast(_.ptr)[0..u.cap];
                unsafe { alloc.free(full); }
            }
        }

        /// Releases ownership and resets `self` to an empty borrowed `Cow`.
        pub fn clearAndFree(*_, alloc: std.mem.Allocator) {
            _.deinit(alloc);
            const empty_val = Self.default();
            _.ptr = empty_val.ptr;
            _.fat = empty_val.fat;
            _.cap = empty_val.cap;
        }

        /// Extracts an owned `ArrayListUnmanaged(T)`.
        /// If already owned, transfers the buffer with zero allocation (caller
        /// must NOT call `deinit` on the consumed `Cow` afterwards).
        /// If borrowed, duplicates the slice into a new `ArrayListUnmanaged(T)`.
        pub fn intoOwned(alloc: std.mem.Allocator) -> !std.ArrayListUnmanaged(T) {
            const ListT = std.ArrayListUnmanaged(T);
            if (nz := Cap.maybe(_.fat, _.cap)) {
                const u = Cap.unpack(_.fat, nz);
                const mptr: [*]T = @constCast(_.ptr);
                let res = ListT.empty;
                res.items = mptr[0..u.len];
                res.capacity = u.cap;
                return res;
            }
            const s = _.asSlice();
            if (s.len == 0) {
                return ListT.empty;
            }
            const copy = try unsafe { alloc.dupe(T, s) };
            let res = ListT.empty;
            res.items = copy;
            res.capacity = copy.len;
            return res;
        }

        /// Returns a newly allocated owned slice `[]T` containing a copy of the data,
        /// leaving `self` intact.
        pub fn toOwnedSlice(alloc: std.mem.Allocator) -> ![]T {
            return try unsafe { alloc.dupe(T, _.asSlice()) };
        }

        /// Extracts the borrowed slice, returning `BeefError.NotBorrowed` if owned.
        /// Mirrors `beef::Cow::unwrap_borrowed`.
        pub fn unwrapBorrowed() -> ![]const T {
            if (_.isOwned()) {
                return BeefError.NotBorrowed;
            }
            return _.asSlice();
        }

        /// Ensures the `Cow` is owned and returns a mutable slice `[]T` to its elements.
        /// If currently borrowed, clones the data into a fresh owned allocation.
        pub fn toMut(*_, alloc: std.mem.Allocator) -> ![]T {
            if (nz := Cap.maybe(_.fat, _.cap)) {
                const u = Cap.unpack(_.fat, nz);
                return @constCast(_.ptr)[0..u.len];
            }
            const s = _.asSlice();
            if (s.len == 0) {
                return @constCast(_.ptr)[0..0];
            }
            const copy = try unsafe { alloc.dupe(T, s) };
            errdefer { unsafe { alloc.free(copy); } }
            const parts = try Cap.store(copy.len, copy.len);
            _.ptr = copy.ptr;
            _.fat = parts.fat;
            _.cap = parts.cap;
            return copy;
        }

        /// Clones the `Cow`: borrowed stays borrowed (O(1)), owned allocates a
        /// fresh independent copy via `alloc`.
        pub fn clone(alloc: std.mem.Allocator) -> !Self {
            if (_.isBorrowed()) {
                return Self { ptr: _.ptr, fat: _.fat, cap: _.cap };
            }
            return try Self.ownedCopy(alloc, _.asSlice());
        }

        // ====================================================================
        // Inspection & Accessors
        // ====================================================================

        /// Returns `true` if data is borrowed or has 0 capacity.
        pub fn isBorrowed() -> bool {
            return Cap.maybe(_.fat, _.cap) == null;
        }

        /// Returns `true` if data is owned and has non-zero capacity.
        pub fn isOwned() -> bool {
            return Cap.maybe(_.fat, _.cap) != null;
        }

        /// Returns the logical slice length.
        pub fn len() -> usize {
            return Cap.len(_.fat);
        }

        /// Returns `true` if the logical slice length is 0.
        pub fn isEmpty() -> bool {
            return Cap.len(_.fat) == 0;
        }

        /// Returns the owned heap capacity, or `0` if borrowed.
        pub fn capacity() -> usize {
            return Cap.rawCapacity(_.fat, _.cap);
        }

        /// Returns a read-only slice view `[]const T` (mirrors `Deref` / `AsRef`).
        pub fn asSlice() -> []const T {
            return _.ptr[0..Cap.len(_.fat)];
        }

        /// Alias for `asSlice()` when `T == u8`.
        pub fn asStr() -> []const u8 {
            if (T != u8) {
                @compileError("asStr is only available for Cow(u8)");
            }
            return _.asSlice();
        }

        /// Returns the element at `index`, or `null` if out of bounds.
        pub fn get(index: usize) -> T? {
            const s = _.asSlice();
            if (index >= s.len) return null;
            return s[index];
        }

        // ====================================================================
        // Mutation Helpers (Auto-Promote Borrowed -> Owned)
        // ====================================================================

        /// Ensures at least `additional` spare elements can be appended without
        /// reallocating, promoting a borrowed `Cow` to owned if needed.
        pub fn reserve(*_, alloc: std.mem.Allocator, additional: usize) -> !void {
            const cur_len = _.len();
            const needed = cur_len + additional;
            const cur_cap = _.capacity();
            if (_.isOwned() and cur_cap >= needed) {
                return;
            }
            const next_cap = @max(needed, if (cur_cap == 0) @max(cur_len * 2, 8) else cur_cap * 2);
            let new_buf = try unsafe { alloc.alloc(T, next_cap) };
            errdefer { unsafe { alloc.free(new_buf); } }
            const cur_slice = _.asSlice();
            if (cur_slice.len > 0) {
                @memcpy(new_buf[0..cur_slice.len], cur_slice);
            }
            const parts = try Cap.store(cur_slice.len, new_buf.len);
            if (_.isOwned()) {
                unsafe { alloc.free(@constCast(_.ptr)[0..cur_cap]); }
            }
            _.ptr = new_buf.ptr;
            _.fat = parts.fat;
            _.cap = parts.cap;
        }

        /// Appends a single element, promoting to owned if borrowed.
        pub fn push(*_, alloc: std.mem.Allocator, item: T) -> !void {
            try _.reserve(alloc, 1);
            const cur_len = _.len();
            const cur_cap = _.capacity();
            let mptr: [*]T = @constCast(_.ptr);
            mptr[cur_len] = item;
            const parts = try Cap.store(cur_len + 1, cur_cap);
            _.fat = parts.fat;
            _.cap = parts.cap;
        }

        /// Appends all elements of `slice`, promoting to owned if borrowed.
        pub fn pushSlice(*_, alloc: std.mem.Allocator, slice: []const T) -> !void {
            if (slice.len == 0) return;
            try _.reserve(alloc, slice.len);
            const cur_len = _.len();
            const cur_cap = _.capacity();
            let mptr: [*]T = @constCast(_.ptr);
            @memcpy(mptr[cur_len .. cur_len + slice.len], slice);
            const parts = try Cap.store(cur_len + slice.len, cur_cap);
            _.fat = parts.fat;
            _.cap = parts.cap;
        }

        /// Truncates the logical length to `new_len` (no-op if `new_len >= len()`).
        pub fn truncate(*_, new_len: usize) {
            const cur_len = _.len();
            if (new_len >= cur_len) return;
            if (nz := Cap.maybe(_.fat, _.cap)) {
                const u = Cap.unpack(_.fat, nz);
                const parts = Cap.store(new_len, u.cap) catch unreachable;
                _.fat = parts.fat;
                _.cap = parts.cap;
            } else {
                const parts = Cap.empty(new_len);
                _.fat = parts.fat;
                _.cap = parts.cap;
            }
        }

        /// Sets logical length to 0 while preserving owned capacity if owned.
        pub fn clear(*_) {
            _.truncate(0);
        }

        /// Shrinks an owned allocation to fit its exact logical length.
        pub fn shrinkToFit(*_, alloc: std.mem.Allocator) -> !void {
            if (!_.isOwned()) return;
            const cur_len = _.len();
            const cur_cap = _.capacity();
            if (cur_len == cur_cap) return;
            if (cur_len == 0) {
                _.clearAndFree(alloc);
                return;
            }
            const shrunk = try unsafe { alloc.dupe(T, _.asSlice()) };
            errdefer { unsafe { alloc.free(shrunk); } }
            const parts = try Cap.store(shrunk.len, shrunk.len);
            unsafe { alloc.free(@constCast(_.ptr)[0..cur_cap]); }
            _.ptr = shrunk.ptr;
            _.fat = parts.fat;
            _.cap = parts.cap;
        }

        // ====================================================================
        // Equality, Ordering, Hashing, Formatting
        // ====================================================================

        /// Compares element-wise equality with another `Cow` of any capacity policy.
        pub fn eql(other: anytype) -> bool {
            return std.mem.eql(T, _.asSlice(), other.asSlice());
        }

        /// Compares element-wise equality against a raw slice `[]const T`.
        pub fn eqlSlice(other: []const T) -> bool {
            return std.mem.eql(T, _.asSlice(), other);
        }

        /// Lexicographic ordering against another `Cow` or slice.
        pub fn order(other: []const T) -> std.math.Order {
            return std.mem.order(T, _.asSlice(), other);
        }

        /// Computes a 64-bit Wyhash over the logical slice contents (matches
        /// `Hash` trait behavior: borrowed and owned with identical content
        /// produce identical hashes).
        pub fn hash() -> u64 {
            let hasher = std.hash.Wyhash.init(0);
            hasher.update(std.mem.sliceAsBytes(_.asSlice()));
            return hasher.final();
        }

        /// Splits the Cow into a borrowed slice prefix of length `n` (zero-copy).
        pub fn sliceView(start: usize, end: usize) -> []const T {
            const s = _.asSlice();
            const clamped_start = @min(start, s.len);
            const clamped_end = @min(@max(end, clamped_start), s.len);
            return s[clamped_start..clamped_end];
        }

        /// Checks whether `T == u8` string starts with `prefix`.
        pub fn startsWith(prefix: []const T) -> bool {
            return std.mem.startsWith(T, _.asSlice(), prefix);
        }

        /// Checks whether `T == u8` string ends with `suffix`.
        pub fn endsWith(suffix: []const T) -> bool {
            return std.mem.endsWith(T, _.asSlice(), suffix);
        }
    };
}
