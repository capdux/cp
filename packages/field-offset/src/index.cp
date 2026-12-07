// Source: crates.io/field-offset@0.3.6 (https://github.com/Diggsey/rust-field-offset, MIT OR Apache-2.0) | Upstream LOC: 373 -> CP LOC: 368 (98.7%)
//
// Safe pointer-to-member implementation for CP.
// Ported from Rust `field-offset` v0.3.6 (`src/lib.rs`).
//
// Provides:
// - `AllowPin` / `NotPinned` marker types for structural pin projection
// - `Pin(Ptr)` lightweight pinned-pointer wrapper
// - `FieldOffset(T, U, PinFlag)` type-safe byte offset with forward (`apply*`)
//   and reverse (`unapply*`) pointer/reference projection, pin projection
//   (`applyPin` / `applyPinMut`), and composable chaining (`add`)
// - `offsetOf` / `offsetOfPinned` / `offsetOfNested` comptime constructors

const std = @import("std");

/// Type marker used in the `PinFlag` parameter of `FieldOffset` to specify that
/// projection from `Pin(*const T)` to `Pin(*const U)` (and mutable equivalents)
/// is valid for this field.
pub struct AllowPin {
    _marker: u0 = 0,
}

/// Type marker used in the `PinFlag` parameter of `FieldOffset` to specify that
/// projection on pinned pointers is not allowed for this field.
pub struct NotPinned {
    _marker: u0 = 0,
}

/// Returns `true` when `PinFlag` is `AllowPin`.
pub fn isPinAllowed(comptime PinFlag: type): bool {
    return PinFlag == AllowPin;
}

/// Computes the resulting pin flag when composing two `FieldOffset` values.
/// Only when both offsets allow pinning does the composed offset allow pinning.
pub fn CombinedPinFlag(comptime PinA: type, comptime PinB: type): type {
    if (PinA == AllowPin and PinB == AllowPin) {
        return AllowPin;
    }
    return NotPinned;
}

/// Lightweight pinned-pointer wrapper mirroring Rust's `core::pin::Pin<P>`.
///
/// Wraps a pointer type `Ptr` (typically `*const T` or `*T`) to express that
/// the pointee is pinned in memory and projections should only proceed through
/// structurally pinned `FieldOffset(..., AllowPin)` values.
pub fn Pin(comptime Ptr: type): type {
    return struct {
        const Self = @This();
        pointer: Ptr,

        /// Construct a `Pin` wrapper from a raw pointer without runtime checks.
        /// Caller must uphold the pinning invariant for the pointee.
        pub static fn newUnchecked(pointer: Ptr): Self {
            return Self { pointer: pointer };
        }

        /// Return the underlying pointer without consuming the wrapper.
        pub fn getRef(): Ptr {
            return _.pointer;
        }

        /// Return a copy of this `Pin` wrapper (borrow-style alias).
        pub fn asRef(): Self {
            return Self { pointer: _.pointer };
        }

        /// Unwrap the inner pointer, discarding the pin guarantee.
        pub fn intoInnerUnchecked(): Ptr {
            return _.pointer;
        }

        /// Project this `Pin(Ptr)` to `Pin(OutPtr)` by applying a mapping
        /// function to the inner pointer.
        pub fn mapUnchecked(
            comptime OutPtr: type,
            func: fn (Ptr) OutPtr,
        ): Pin(OutPtr) {
            return Pin(OutPtr).newUnchecked(func(_.pointer));
        }
    };
}

/// Validates that a field of type `U` at byte `offset` fits inside container `T`
/// and satisfies size bounds.
pub fn validateFieldBounds(comptime T: type, comptime U: type, offset: usize): bool {
    const t_size: usize = @sizeOf(T);
    const u_size: usize = @sizeOf(U);
    if (offset > t_size) {
        return false;
    }
    if (u_size > t_size - offset) {
        return false;
    }
    return true;
}

/// Returns the compile-time field type of `field_name` inside struct `T`.
pub fn FieldType(comptime T: type, comptime field_name: []const u8): type {
    return @FieldType(T, field_name);
}

/// Represents a type-safe pointer-to-member for a field of type `U` within
/// container type `T`.
///
/// The `PinFlag` parameter may be `NotPinned` (default) or `AllowPin` to
/// enable projection from `Pin(*const T)` to `Pin(*const U)` and
/// `Pin(*T)` to `Pin(*U)`.
pub fn FieldOffset(
    comptime T: type,
    comptime U: type,
    comptime PinFlag: type,
): type {
    if (PinFlag != NotPinned and PinFlag != AllowPin) {
        @compileError("FieldOffset PinFlag must be AllowPin or NotPinned");
    }

    return struct {
        const Self = @This();

        /// The container type `T`.
        pub const Container = T;

        /// The target field type `U`.
        pub const Field = U;

        /// The pin projection flag (`AllowPin` or `NotPinned`).
        pub const PinMarker = PinFlag;

        /// Offset in bytes of field `U` within struct `T`.
        offset: usize,

        /// Construct a `FieldOffset` directly from a byte offset.
        ///
        /// Asserts that `offset + @sizeOf(U) <= @sizeOf(T)`.
        /// For `AllowPin` offsets, prefer `newFromOffsetPinned` or
        /// `asPinnedProjection`.
        pub static fn newFromOffset(offset: usize): Self {
            std.debug.assert(validateFieldBounds(T, U, offset));
            return Self { offset: offset };
        }

        /// Construct a `FieldOffset` directly from a byte offset, returning
        /// `null` instead of asserting if `offset + @sizeOf(U) > @sizeOf(T)`.
        pub static fn tryNewFromOffset(offset: usize): Self? {
            if (!validateFieldBounds(T, U, offset)) {
                return null;
            }
            return Self { offset: offset };
        }

        /// Construct a pinned `FieldOffset` directly from a byte offset.
        /// Only available when `PinFlag == AllowPin`.
        pub static fn newFromOffsetPinned(offset: usize): Self {
            if (PinFlag != AllowPin) {
                @compileError("newFromOffsetPinned requires PinFlag == AllowPin");
            }
            std.debug.assert(validateFieldBounds(T, U, offset));
            return Self { offset: offset };
        }

        /// Construct a `FieldOffset` from a pointer-mapping function that
        /// computes a field pointer from an uninitialized base pointer of `T`.
        ///
        /// The callback must NOT dereference the base pointer.
        pub static fn fromPointerFn(func: fn (*const T) *const U): Self {
            const dummy_base_addr: usize = @max(@alignOf(T), 64);
            const base_ptr: *const T = @ptrFromInt(dummy_base_addr);
            const field_ptr: *const U = func(base_ptr);
            const field_addr: usize = @intFromPtr(field_ptr);
            const computed: usize = field_addr -% dummy_base_addr;
            return Self.newFromOffset(computed);
        }

        /// Construct a `FieldOffset` for a named field of `T` using compile-time
        /// `@offsetOf(T, field_name)`.
        pub static fn ofField(comptime field_name: []const u8): Self {
            if (@FieldType(T, field_name) != U) {
                @compileError("FieldOffset.ofField: field type does not match U");
            }
            const off: usize = @offsetOf(T, field_name);
            return Self.newFromOffset(off);
        }

        /// Apply the field offset to a const pointer `*const T`, yielding `*const U`.
        pub fn applyPtr(x: *const T): *const U {
            const base_addr: usize = @intFromPtr(x);
            return @ptrFromInt(base_addr + _.offset);
        }

        /// Apply the field offset to a mutable pointer `*T`, yielding `*U`.
        pub fn applyPtrMut(x: *T): *U {
            const base_addr: usize = @intFromPtr(x);
            return @ptrFromInt(base_addr + _.offset);
        }

        /// Apply the field offset to a const reference-like pointer `*const T`.
        pub fn apply(x: *const T): *const U {
            return _.applyPtr(x);
        }

        /// Apply the field offset to a mutable reference-like pointer `*T`.
        pub fn applyMut(x: *T): *U {
            return _.applyPtrMut(x);
        }

        /// Return the raw byte offset for this field offset.
        pub fn getByteOffset(): usize {
            return _.offset;
        }

        /// Reverse-project a const field pointer `*const U` back to the
        /// enclosing container pointer `*const T`.
        ///
        /// Safety: `x` must genuinely point to the field represented by `_`
        /// inside a valid instance of `T`.
        pub fn unapplyPtr(x: *const U): *const T {
            const field_addr: usize = @intFromPtr(x);
            return @ptrFromInt(field_addr - _.offset);
        }

        /// Reverse-project a mutable field pointer `*U` back to the enclosing
        /// container pointer `*T`.
        ///
        /// Safety: `x` must genuinely point to the field represented by `_`
        /// inside a valid mutable instance of `T`.
        pub fn unapplyPtrMut(x: *U): *T {
            const field_addr: usize = @intFromPtr(x);
            return @ptrFromInt(field_addr - _.offset);
        }

        /// Reverse-project a const reference-like pointer `*const U` to `*const T`.
        pub fn unapply(x: *const U): *const T {
            return _.unapplyPtr(x);
        }

        /// Reverse-project a mutable reference-like pointer `*U` to `*T`.
        pub fn unapplyMut(x: *U): *T {
            return _.unapplyPtrMut(x);
        }

        /// Upgrade this offset to allow projection on pinned pointers
        /// (`Pin(*const T)` -> `Pin(*const U)` and `Pin(*T)` -> `Pin(*U)`).
        ///
        /// Caller must ensure structural pinning rules are upheld for `U`.
        pub fn asPinnedProjection(): FieldOffset(T, U, AllowPin) {
            return FieldOffset(T, U, AllowPin).newFromOffsetPinned(_.offset);
        }

        /// Downgrade this offset by removing the `AllowPin` flag.
        pub fn asUnpinnedProjection(): FieldOffset(T, U, NotPinned) {
            return FieldOffset(T, U, NotPinned).newFromOffset(_.offset);
        }

        /// Apply this field offset to a pinned const pointer `Pin(*const T)`.
        /// Only available when `PinFlag == AllowPin`.
        pub fn applyPin(x: Pin(*const T)): Pin(*const U) {
            if (PinFlag != AllowPin) {
                @compileError("applyPin requires FieldOffset(..., AllowPin)");
            }
            return Pin(*const U).newUnchecked(_.apply(x.getRef()));
        }

        /// Apply this field offset to a pinned mutable pointer `Pin(*T)`.
        /// Only available when `PinFlag == AllowPin`.
        pub fn applyPinMut(x: Pin(*T)): Pin(*U) {
            if (PinFlag != AllowPin) {
                @compileError("applyPinMut requires FieldOffset(..., AllowPin)");
            }
            return Pin(*U).newUnchecked(_.applyMut(x.getRef()));
        }

        /// Chain this `FieldOffset(T, U, PinFlag)` with another
        /// `FieldOffset(U, V, OtherPin)`, producing a composed offset from `T`
        /// directly to `V`.
        ///
        /// The resulting offset has `AllowPin` iff both operands have `AllowPin`.
        pub fn add(
            comptime V: type,
            comptime OtherPin: type,
            other: FieldOffset(U, V, OtherPin),
        ): FieldOffset(T, V, CombinedPinFlag(PinFlag, OtherPin)) {
            const OutPin = CombinedPinFlag(PinFlag, OtherPin);
            const combined_offset: usize = _.offset + other.offset;
            if (OutPin == AllowPin) {
                return FieldOffset(T, V, AllowPin).newFromOffsetPinned(combined_offset);
            }
            return FieldOffset(T, V, NotPinned).newFromOffset(combined_offset);
        }

        /// Clone / copy this `FieldOffset` by value.
        pub fn clone(): Self {
            return Self { offset: _.offset };
        }

        /// Compare two `FieldOffset` instances of the same type for equality.
        pub fn eql(other: Self): bool {
            return _.offset == other.offset;
        }

        /// Format this `FieldOffset` as `"FieldOffset(0x<hex>)"` into `buf`,
        /// returning the formatted slice (mirrors Rust `fmt::Debug`).
        pub fn formatDebug(buf: []u8): ![]const u8 {
            return std.fmt.bufPrint(buf, "FieldOffset(0x{x})", .{_.offset});
        }
    };
}

/// Convenience alias for an unpinned `FieldOffset(T, U, NotPinned)`.
pub fn UnpinnedOffset(comptime T: type, comptime U: type): type {
    return FieldOffset(T, U, NotPinned);
}

/// Convenience alias for a pinned `FieldOffset(T, U, AllowPin)`.
pub fn PinnedOffset(comptime T: type, comptime U: type): type {
    return FieldOffset(T, U, AllowPin);
}

/// Construct a type-safe unpinned `FieldOffset` for `field_name` inside `T`.
///
/// Mirrors Rust's `offset_of!(T => field)`.
pub fn offsetOf(
    comptime T: type,
    comptime field_name: []const u8,
): FieldOffset(T, @FieldType(T, field_name), NotPinned) {
    const U = @FieldType(T, field_name);
    return FieldOffset(T, U, NotPinned).newFromOffset(@offsetOf(T, field_name));
}

/// Construct a type-safe pinned `FieldOffset` for `field_name` inside `T`.
pub fn offsetOfPinned(
    comptime T: type,
    comptime field_name: []const u8,
): FieldOffset(T, @FieldType(T, field_name), AllowPin) {
    const U = @FieldType(T, field_name);
    return FieldOffset(T, U, AllowPin).newFromOffsetPinned(@offsetOf(T, field_name));
}

/// Construct a composed unpinned `FieldOffset` for a two-level nested field
/// `T.outer_field.inner_field`.
///
/// Mirrors Rust's `offset_of!(T => outer: U => inner)`.
pub fn offsetOfNested(
    comptime T: type,
    comptime outer_field: []const u8,
    comptime inner_field: []const u8,
): FieldOffset(T, @FieldType(@FieldType(T, outer_field), inner_field), NotPinned) {
    const U = @FieldType(T, outer_field);
    const V = @FieldType(U, inner_field);
    const first = offsetOf(T, outer_field);
    const second = offsetOf(U, inner_field);
    return first.add(V, NotPinned, second);
}

/// Construct a composed pinned `FieldOffset` for a two-level nested field
/// `T.outer_field.inner_field`.
pub fn offsetOfNestedPinned(
    comptime T: type,
    comptime outer_field: []const u8,
    comptime inner_field: []const u8,
): FieldOffset(T, @FieldType(@FieldType(T, outer_field), inner_field), AllowPin) {
    const U = @FieldType(T, outer_field);
    const V = @FieldType(U, inner_field);
    const first = offsetOfPinned(T, outer_field);
    const second = offsetOfPinned(U, inner_field);
    return first.add(V, AllowPin, second);
}
