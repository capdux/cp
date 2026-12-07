// Compact representation of `Option<T>` for types with a reserved value.
// Ported 1:1 from `cranelift-entity@0.138.1/src/packed_option.rs`.
//
// Small Cranelift types like 32-bit entity references are often used in tables and linked
// lists where an optional value is needed. Unfortunately, `T?` doubles the size of the
// table because of the tag byte + alignment padding. `PackedOption(T)` stores `T` directly
// and uses `T.reservedValue()` to represent `null` / `None`.

const std = @import("std");
import { OutOfMemory } from "./entity_ref.cp";

/// Packed representation of `T?` using `T.reservedValue()` to represent `None`.
///
/// Requires `T` to provide:
/// - `pub static fn reservedValue(): T`
/// - `pub fn isReservedValue(): bool`
///
/// Mirrors Rust `cranelift_entity::packed_option::PackedOption<T>`.
pub fn PackedOption(comptime T: type): type {
    return struct {
        const Self = @This();

        /// Underlying value, either a valid `T` or `T.reservedValue()` representing `None`.
        pub inner: T,

        /// Construct a `PackedOption` wrapping a raw `T`.
        ///
        /// To create `None`, pass `T.reservedValue()`. To create `Some(val)`,
        /// pass a non-reserved `val`.
        pub static fn new(val: T): Self {
            return Self { inner: val };
        }

        /// Create a default packed option representing `None` (`T.reservedValue()`).
        pub static fn none(): Self {
            return Self { inner: T.reservedValue() };
        }

        /// Create a default packed option representing `None`.
        /// Alias of `none()` matching Rust's `Default::default()`.
        pub static fn defaultValue(): Self {
            return Self.none();
        }

        /// Convert a non-reserved `T` into a packed `Some(val)`.
        /// Mirrors `From<T> for PackedOption<T>`.
        pub static fn some(val: T): Self {
            std.debug.assert(!val.isReservedValue());
            return Self { inner: val };
        }

        /// Convert an optional `T?` into its packed equivalent.
        /// Mirrors `From<Option<T>> for PackedOption<T>`.
        pub static fn fromOption(opt: T?): Self {
            if (v := opt) {
                return Self.some(v);
            }
            return Self.none();
        }

        /// Returns `true` if the packed option is a `None` value.
        pub fn isNone(): bool {
            return _.inner.isReservedValue();
        }

        /// Returns `true` if the packed option is a `Some` value.
        pub fn isSome(): bool {
            return !_.inner.isReservedValue();
        }

        /// Expand the packed option into a normal optional `T?`.
        pub fn expand(): T? {
            if (_.isNone()) {
                return null;
            }
            return _.inner;
        }

        /// Convert this packed option into a normal optional `T?`.
        /// Mirrors `From<PackedOption<T>> for Option<T>`.
        pub fn intoOption(): T? {
            return _.expand();
        }

        /// Map a `PackedOption(T)` to `U?` by applying `func` to the contained value if present.
        pub fn map(comptime U: type, func: *const fn (T) U): U? {
            if (v := _.expand()) {
                return func(v);
            }
            return null;
        }

        /// Unwrap a packed `Some` value or panic if `None`.
        pub fn unwrap(): T {
            if (v := _.expand()) {
                return v;
            }
            @panic("called `PackedOption.unwrap()` on a `None` value");
        }

        /// Unwrap a packed `Some` value or panic with `msg` if `None`.
        pub fn expect(msg: []const u8): T {
            if (v := _.expand()) {
                return v;
            }
            @panic(msg);
        }

        /// Return the contained `Some` value or a provided default `fallback`.
        pub fn unwrapOr(fallback: T): T {
            if (v := _.expand()) {
                return v;
            }
            return fallback;
        }

        /// Take the value out of the packed option, leaving `None` in its place.
        pub fn take(*_): T? {
            const prev = _.expand();
            _.inner = T.reservedValue();
            return prev;
        }

        /// Replace the value in the packed option with `val`, returning the previous value.
        pub fn replace(*_, val: T): T? {
            std.debug.assert(!val.isReservedValue());
            const prev = _.expand();
            _.inner = val;
            return prev;
        }

        /// Clone the packed option (mirrors `TryClone`).
        pub fn tryClone(): !Self {
            return Self { inner: _.inner };
        }

        /// Equality comparison between two `PackedOption(T)` values.
        pub fn eql(other: Self): bool {
            if (_.isNone() and other.isNone()) {
                return true;
            }
            if (_.isNone() or other.isNone()) {
                return false;
            }
            return _.inner.eql(other.inner);
        }

        /// Ordering comparison between two `PackedOption(T)` values.
        /// `None` compares according to the underlying `T.cmp` (matching Rust `#[derive(Ord)]`
        /// on the transparent wrapper).
        pub fn cmp(other: Self): std.math.Order {
            return _.inner.cmp(other.inner);
        }

        /// Format as `"None"` or `"Some(<inner>)"` into a caller-provided buffer.
        pub fn formatInto(buf: []u8): ![]const u8 {
            if (_.isNone()) {
                return std.fmt.bufPrint(buf, "None", .{});
            }
            let tmp: [64]u8 = undefined;
            const inner_str = try _.inner.formatInto(tmp[0..]);
            return std.fmt.bufPrint(buf, "Some({s})", .{ inner_str });
        }
    };
}
