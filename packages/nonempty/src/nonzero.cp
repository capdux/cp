// nonempty/src/nonzero.cp — Experimental NonZeroNonEmpty<T> wrapper with NonZeroUsize lengths.
// Ported 1:1 from crates.io/nonempty@0.12.0 (src/nonzero.rs).

const std = @import("std");
import { NonEmpty, NonZeroUsize, Ordering } from "./core.cp";

/// A non-empty list which statically guarantees certain operations
/// cannot return zero, using `NonZeroUsize`.
///
/// *Experimental* — 1:1 port of `nonempty::nonzero::NonEmpty<T>`.
export struct NonZeroNonEmpty<T> {
    pub inner: NonEmpty<T>,

    /// Wrap a `NonEmpty<T>` into a `NonZeroNonEmpty<T>` (`From<super::NonEmpty<T>>`).
    pub static fn fromNonEmpty(other: NonEmpty<T>): NonZeroNonEmpty<T> {
        return NonZeroNonEmpty<T> { inner: other };
    }

    /// Create a singleton `NonZeroNonEmpty<T>`.
    pub static fn new(alloc: std.mem.Allocator, e: T): NonZeroNonEmpty<T> {
        return NonZeroNonEmpty<T> { inner: NonEmpty<T>.new(alloc, e) };
    }

    /// Create from a head element and tail slice.
    pub static fn fromHeadAndSlice(alloc: std.mem.Allocator, head_val: T, tail_items: []const T): NonZeroNonEmpty<T> {
        return NonZeroNonEmpty<T> {
            inner: NonEmpty<T>.fromHeadAndSlice(alloc, head_val, tail_items),
        };
    }

    /// Get the length of the list as a `NonZeroUsize`.
    pub fn len(): NonZeroUsize {
        return NonZeroUsize.newUnchecked(_.inner.tail.items.len + 1);
    }

    /// Get the capacity of the list as a `NonZeroUsize`.
    pub fn capacity(): NonZeroUsize {
        return NonZeroUsize.newUnchecked(_.inner.tail.capacity + 1);
    }

    /// Truncate the list to a `NonZeroUsize` length.
    pub fn truncate(*_, new_len: NonZeroUsize) {
        const tail_len = new_len.get() - 1;
        if (tail_len < _.inner.tail.items.len) {
            _.inner.tail.shrinkRetainingCapacity(tail_len);
        }
    }

    /// Immutable deref to the underlying `NonEmpty<T>` (`Deref`).
    pub fn deref(*_): *const NonEmpty<T> {
        return &_.inner;
    }

    /// Mutable deref to the underlying `NonEmpty<T>` (`DerefMut`).
    pub fn derefMut(*_): *NonEmpty<T> {
        return &_.inner;
    }

    /// Clone this `NonZeroNonEmpty<T>`.
    pub fn clone(): NonZeroNonEmpty<T> {
        return NonZeroNonEmpty<T> { inner: _.inner.clone() };
    }

    /// Element-wise equality comparison.
    pub fn eql(other: NonZeroNonEmpty<T>): bool {
        return _.inner.eql(other.inner);
    }

    /// Lexicographical ordering comparison.
    pub fn cmp(other: NonZeroNonEmpty<T>): Ordering {
        return _.inner.cmp(other.inner);
    }

    /// Release memory owned by the underlying `NonEmpty<T>`.
    pub fn deinit(*_) {
        _.inner.deinit();
    }
}
