// Core entity reference abstractions, error types, range iterators, and 32-bit entity factories.
// Ported 1:1 from `cranelift-entity@0.138.1/src/lib.rs`.

const std = @import("std");

/// Maximum representable index for a standard 32-bit entity reference (`u32::MAX - 1`).
/// The value `u32::MAX` (`0xFFFF_FFFF`) is reserved as the sentinel for `PackedOption`.
pub const ENTITY_MAX_INDEX: u32 = 0xFFFF_FFFE;

/// Reserved sentinel bit pattern (`u32::MAX`) used by `ReservedValue` for 32-bit entities.
pub const ENTITY_RESERVED_BITS: u32 = 0xFFFF_FFFF;

/// Error returned when an allocation fails due to insufficient memory.
/// Mirrors `wasmtime_core::error::OutOfMemory`.
pub struct OutOfMemory {
    /// Requested number of bytes or elements that could not be allocated.
    pub requested: usize,

    /// Create a new `OutOfMemory` error recording the requested allocation size.
    pub static fn init(requested: usize): OutOfMemory {
        return OutOfMemory { requested: requested };
    }

    /// Return the requested byte/element count that triggered OOM.
    pub fn requestedBytes(): usize {
        return _.requested;
    }
}

/// Error returned by `PrimaryMap.getDisjointMut` when requested keys are invalid.
/// Mirrors `core::slice::GetDisjointMutError`.
pub enum GetDisjointMutError: u8 {
    /// One or more requested entity keys were out of bounds of the map.
    IndexOutOfBounds = 0,
    /// Two or more requested entity keys referred to the same element.
    OverlappingIndices = 1,
}

/// A type wrapping a small integer index should implement `EntityRef` so it can be used as the key
/// of a `PrimaryMap`, `SecondaryMap`, `SparseMap`, `EntitySet`, or `BoxedSlice`.
///
/// Mirrors Rust `cranelift_entity::EntityRef`.
pub trait EntityRef {
    /// Get the index that was used to create this entity reference.
    fn index(): usize;
}

/// Types that have a reserved value which cannot be created any other way.
///
/// Used by `PackedOption` to represent `None` without doubling the size of the type.
/// Mirrors Rust `cranelift_entity::packed_option::ReservedValue`.
pub trait ReservedValue {
    /// Checks whether this value is the reserved sentinel value.
    fn isReservedValue(): bool;
}

/// A half-open range `[start, end)` of entity references.
/// Mirrors `core::ops::Range<E>` for entity keys.
pub fn EntityRange(comptime E: type): type {
    return struct {
        const Self = @This();

        /// Inclusive lower bound of the entity range.
        pub start: E,
        /// Exclusive upper bound of the entity range.
        pub end: E,

        /// Construct a new half-open entity range `[start, end)`.
        pub static fn init(start: E, end: E): Self {
            return Self {
                start: start,
                end: end,
            };
        }

        /// Return `true` if the range contains no entities (`start >= end`).
        pub fn isEmpty(): bool {
            return _.start.index() >= _.end.index();
        }

        /// Return the number of entities in the range.
        pub fn len(): usize {
            const s = _.start.index();
            const e = _.end.index();
            if (e <= s) {
                return 0;
            }
            return e - s;
        }

        /// Return `true` if `entity` lies within `[start, end)`.
        pub fn contains(entity: E): bool {
            const idx = entity.index();
            return idx >= _.start.index() and idx < _.end.index();
        }

        /// Create a double-ended iterator yielding every entity in `[start, end)`.
        pub fn iter(): IterEntityRange(E) {
            return IterEntityRange(E).init(_.start, _.end);
        }
    };
}

/// Size hint tuple `(lower_bound, upper_bound)` matching Rust's `Iterator::size_hint`.
pub struct SizeHint {
    /// Guaranteed minimum number of remaining items.
    pub lower: usize,
    /// Optional exact/upper bound on remaining items.
    pub upper: usize?,

    /// Construct a `SizeHint` where the exact remaining length is known.
    pub static fn exact(n: usize): SizeHint {
        return SizeHint {
            lower: n,
            upper: n,
        };
    }
}

/// Double-ended, exact-size, fused iterator type returned by `iterEntityRange`.
/// Mirrors Rust `cranelift_entity::IterEntityRange<E>`.
pub fn IterEntityRange(comptime E: type): type {
    return struct {
        const Self = @This();

        pos: usize,
        rev_pos: usize,

        /// Create an iterator over `[start, end)`.
        pub static fn init(start: E, end: E): Self {
            const s = start.index();
            const e = end.index();
            return Self {
                pos: s,
                rev_pos: if (e >= s) e else s,
            };
        }

        /// Advance from the front and return the next entity, or `null` if exhausted.
        pub fn next(*_): E? {
            if (_.pos < _.rev_pos) {
                const i = _.pos;
                _.pos += 1;
                return E.new(i);
            }
            return null;
        }

        /// Advance from the back and return the previous entity, or `null` if exhausted.
        pub fn nextBack(*_): E? {
            if (_.rev_pos > _.pos) {
                _.rev_pos -= 1;
                return E.new(_.rev_pos);
            }
            return null;
        }

        /// Return the exact remaining length of the iterator.
        pub fn len(): usize {
            return _.rev_pos - _.pos;
        }

        /// Return `true` if no elements remain.
        pub fn isEmpty(): bool {
            return _.pos >= _.rev_pos;
        }

        /// Return the `(lower, upper)` size hint for remaining elements.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.rev_pos - _.pos);
        }
    };
}

/// Iterate over a half-open `EntityRange(E)`, yielding a sequence of `E` items.
/// Mirrors Rust `cranelift_entity::iter_entity_range`.
pub fn iterEntityRange(comptime E: type, range: EntityRange(E)): IterEntityRange(E) {
    return IterEntityRange(E).init(range.start, range.end);
}

/// Comptime factory providing the standard 32-bit entity reference implementation.
///
/// Mirrors Rust's `entity_impl!(Entity, "prefix")` macro, producing a distinct
/// nominal type per `(display_prefix, tag)` with:
/// - `new(index: usize)` / `index()` (`EntityRef`)
/// - `reservedValue()` / `isReservedValue()` (`ReservedValue`)
/// - `fromU32(x: u32)` / `asU32()`
/// - `fromBits(x: u32)` / `asBits()`
/// - `eql(other)` / `cmp(other)` / `hash()`
/// - `format(allocator)` / `formatInto(buf)` displaying `"<prefix><index>"` (e.g. `"block12"`).
pub fn EntityType(comptime display_prefix: []const u8, comptime tag: u32): type {
    return struct {
        const Self = @This();

        /// Display prefix string used when formatting this entity type.
        pub const DISPLAY_PREFIX: []const u8 = display_prefix;
        /// Nominal type discriminator tag so distinct entity types with the same prefix stay distinct.
        pub const TYPE_TAG: u32 = tag;

        /// Raw 32-bit backing storage (valid index `< u32::MAX` or sentinel `u32::MAX`).
        pub raw: u32,

        /// Create a new entity reference from a `usize` index.
        /// Panics in debug builds if `idx >= u32::MAX`.
        pub static fn new(idx: usize): Self {
            std.debug.assert(idx < @as(usize, @intCast(ENTITY_RESERVED_BITS)));
            return Self { raw: @as(u32, @intCast(idx)) };
        }

        /// Get the `usize` index that was used to create this entity reference.
        pub fn index(): usize {
            return @as(usize, @intCast(_.raw));
        }

        /// Create an instance of the reserved sentinel value (`u32::MAX`).
        pub static fn reservedValue(): Self {
            return Self { raw: ENTITY_RESERVED_BITS };
        }

        /// Check whether this instance holds the reserved sentinel value (`u32::MAX`).
        pub fn isReservedValue(): bool {
            return _.raw == ENTITY_RESERVED_BITS;
        }

        /// Create a new instance from a `u32`.
        /// Panics in debug builds if `x == u32::MAX`.
        pub static fn fromU32(x: u32): Self {
            std.debug.assert(x < ENTITY_RESERVED_BITS);
            return Self { raw: x };
        }

        /// Return the underlying index value as a `u32`.
        pub fn asU32(): u32 {
            return _.raw;
        }

        /// Return the opaque raw bit encoding for this instance.
        ///
        /// The value returned by this method should only be passed to `fromBits`.
        pub fn asBits(): u32 {
            return _.raw;
        }

        /// Create a new instance from the opaque raw bit encoding produced by `asBits`.
        pub static fn fromBits(bits: u32): Self {
            return Self { raw: bits };
        }

        /// Equality comparison between two entity references.
        pub fn eql(other: Self): bool {
            return _.raw == other.raw;
        }

        /// Ordering comparison between two entity references.
        pub fn cmp(other: Self): std.math.Order {
            return std.math.order(_.raw, other.raw);
        }

        /// Less-than comparison helper.
        pub fn lessThan(other: Self): bool {
            return _.raw < other.raw;
        }

        /// Return a 64-bit hash of the underlying entity index.
        pub fn hash(): u64 {
            return @as(u64, @intCast(_.raw)) *% 0x9E37_79B9_7F4A_7C15;
        }

        /// Format this entity as `"<prefix><index>"` into a caller-provided stack buffer.
        pub fn formatInto(buf: []u8): ![]const u8 {
            return std.fmt.bufPrint(buf, "{s}{d}", .{ DISPLAY_PREFIX, _.raw });
        }

        /// Format this entity as `"<prefix><index>"` using an allocator.
        pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
            return std.fmt.allocPrint(allocator, "{s}{d}", .{ DISPLAY_PREFIX, _.raw });
        }
    };
}

/// Convenience default 32-bit entity reference type (`"e0"`, `"e1"`, ...).
/// Useful for generic tests and callers that do not need a custom display prefix.
pub const Entity32 = EntityType("e", 0);
