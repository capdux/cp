// Source streaming iterators: `Convert`, `ConvertRef`, `ConvertMut`, `Empty`,
// `FromFn`, `Once`, `OnceWith`, `Repeat`, `RepeatWith`, `Successors`.
// 1:1 port of `streaming-iterator/src/sources.rs`.

const std = @import("std");
import { SizeHint } from "./core.cp";

/// A streaming iterator which yields elements from a slice (double-ended).
/// Mirrors `streaming_iterator::Convert<I>`.
pub fn Convert(comptime T: type): type {
    return struct {
        const Self = @This();

        slice: []const T,
        front: usize = 0,
        back: usize = 0,
        current: T? = null,

        /// Constructs a `Convert` streaming iterator over `slice`.
        pub static fn init(slice: []const T): Self {
            return Self {
                slice: slice,
                front: 0,
                back: slice.len,
                current: null,
            };
        }

        /// Advances from the front.
        pub fn advance(*_) {
            if (_.front < _.back) {
                _.current = _.slice[_.front];
                _.front += 1;
            } else {
                _.current = null;
            }
        }

        /// Advances from the back.
        pub fn advanceBack(*_) {
            if (_.front < _.back) {
                _.back -= 1;
                _.current = _.slice[_.back];
            } else {
                _.current = null;
            }
        }

        /// Returns the current element, or `null`.
        pub fn get(): T? {
            return _.current;
        }

        /// Returns a mutable pointer to the buffered current element.
        pub fn getMut(*_): (*T)? {
            if (_.current != null) {
                return &_.current.?;
            }
            return null;
        }

        /// Advances from the front and returns the next element.
        pub fn next(*_): T? {
            _.advance();
            return _.current;
        }

        /// Advances from the back and returns the next element.
        pub fn nextBack(*_): T? {
            _.advanceBack();
            return _.current;
        }

        /// Returns exact remaining length as `SizeHint`.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.back - _.front);
        }

        /// Returns `true` if no more elements remain.
        pub fn isDone(): bool {
            return _.front >= _.back;
        }

        /// Returns remaining element count.
        pub fn count(): usize {
            return _.back - _.front;
        }

        /// Folds remaining elements from front to back.
        pub fn fold(*_, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (v := _.next()) {
                acc = func(acc, v);
            }
            return acc;
        }

        /// Folds remaining elements from back to front.
        pub fn rfold(*_, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (v := _.nextBack()) {
                acc = func(acc, v);
            }
            return acc;
        }
    };
}

/// Turns a slice into a `Convert` streaming iterator.
/// Mirrors `streaming_iterator::convert`.
pub fn convert(comptime T: type, slice: []const T): Convert(T) {
    return Convert(T).init(slice);
}

/// A streaming iterator yielding read-only references (`*const T`) from a slice.
/// Mirrors `streaming_iterator::ConvertRef<'a, I, T>`.
pub fn ConvertRef(comptime T: type): type {
    return struct {
        const Self = @This();

        slice: []const T,
        front: usize = 0,
        back: usize = 0,
        current: (*const T)? = null,

        /// Constructs a `ConvertRef` over `slice`.
        pub static fn init(slice: []const T): Self {
            return Self {
                slice: slice,
                front: 0,
                back: slice.len,
                current: null,
            };
        }

        /// Advances from the front.
        pub fn advance(*_) {
            if (_.front < _.back) {
                _.current = &_.slice[_.front];
                _.front += 1;
            } else {
                _.current = null;
            }
        }

        /// Advances from the back.
        pub fn advanceBack(*_) {
            if (_.front < _.back) {
                _.back -= 1;
                _.current = &_.slice[_.back];
            } else {
                _.current = null;
            }
        }

        /// Returns the current reference, or `null`.
        pub fn get(): (*const T)? {
            return _.current;
        }

        /// Advances from the front and returns the next reference.
        pub fn next(*_): (*const T)? {
            _.advance();
            return _.current;
        }

        /// Advances from the back and returns the next reference.
        pub fn nextBack(*_): (*const T)? {
            _.advanceBack();
            return _.current;
        }

        /// Returns exact remaining `SizeHint`.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.back - _.front);
        }

        /// Returns `true` if exhausted.
        pub fn isDone(): bool {
            return _.front >= _.back;
        }

        /// Returns remaining element count.
        pub fn count(): usize {
            return _.back - _.front;
        }
    };
}

/// Turns a slice into a `ConvertRef` streaming iterator.
/// Mirrors `streaming_iterator::convert_ref`.
pub fn convertRef(comptime T: type, slice: []const T): ConvertRef(T) {
    return ConvertRef(T).init(slice);
}

/// A mutable streaming iterator yielding mutable references (`*T`) from a mutable slice.
/// Mirrors `streaming_iterator::ConvertMut<'a, I, T>`.
pub fn ConvertMut(comptime T: type): type {
    return struct {
        const Self = @This();

        slice: []T,
        front: usize = 0,
        back: usize = 0,
        current: (*T)? = null,

        /// Constructs a `ConvertMut` over mutable `slice`.
        pub static fn init(slice: []T): Self {
            return Self {
                slice: slice,
                front: 0,
                back: slice.len,
                current: null,
            };
        }

        /// Advances from the front.
        pub fn advance(*_) {
            if (_.front < _.back) {
                _.current = &_.slice[_.front];
                _.front += 1;
            } else {
                _.current = null;
            }
        }

        /// Advances from the back.
        pub fn advanceBack(*_) {
            if (_.front < _.back) {
                _.back -= 1;
                _.current = &_.slice[_.back];
            } else {
                _.current = null;
            }
        }

        /// Returns the current value (read-only copy), or `null`.
        pub fn get(): T? {
            if (p := _.current) {
                return p.*;
            }
            return null;
        }

        /// Returns the current mutable pointer, or `null`.
        pub fn getMut(*_): (*T)? {
            return _.current;
        }

        /// Advances from the front and returns the next value.
        pub fn next(*_): T? {
            _.advance();
            return _.get();
        }

        /// Advances from the front and returns the next mutable pointer.
        pub fn nextMut(*_): (*T)? {
            _.advance();
            return _.current;
        }

        /// Advances from the back and returns the next value.
        pub fn nextBack(*_): T? {
            _.advanceBack();
            return _.get();
        }

        /// Advances from the back and returns the next mutable pointer.
        pub fn nextBackMut(*_): (*T)? {
            _.advanceBack();
            return _.current;
        }

        /// Returns exact remaining `SizeHint`.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.back - _.front);
        }

        /// Returns `true` if exhausted.
        pub fn isDone(): bool {
            return _.front >= _.back;
        }

        /// Returns remaining element count.
        pub fn count(): usize {
            return _.back - _.front;
        }
    };
}

/// Turns a mutable slice into a `ConvertMut` streaming iterator.
/// Mirrors `streaming_iterator::convert_mut`.
pub fn convertMut(comptime T: type, slice: []T): ConvertMut(T) {
    return ConvertMut(T).init(slice);
}

/// A streaming iterator that yields nothing.
/// Mirrors `streaming_iterator::Empty<T>`.
pub fn Empty(comptime T: type): type {
    return struct {
        const Self = @This();

        _marker: u8 = 0,

        /// Constructs an `Empty` streaming iterator.
        pub static fn init(): Self {
            return Self { _marker: 0 };
        }

        /// No-op advance.
        pub fn advance(*_) {
            * = _;
        }

        /// No-op back advance.
        pub fn advanceBack(*_) {
            * = _;
        }

        /// Always returns `null`.
        pub fn get(): T? {
            * = _;
            return null;
        }

        /// Always returns `null`.
        pub fn getMut(*_): (*T)? {
            * = _;
            return null;
        }

        /// Always returns `null`.
        pub fn next(*_): T? {
            * = _;
            return null;
        }

        /// Always returns `null`.
        pub fn nextBack(*_): T? {
            * = _;
            return null;
        }

        /// Always returns `(0, Some(0))`.
        pub fn sizeHint(): SizeHint {
            * = _;
            return SizeHint.exact(0);
        }

        /// Always returns `true`.
        pub fn isDone(): bool {
            * = _;
            return true;
        }

        /// Always returns `0`.
        pub fn count(): usize {
            * = _;
            return 0;
        }
    };
}

/// Creates an empty streaming iterator.
/// Mirrors `streaming_iterator::empty`.
pub fn empty(comptime T: type): Empty(T) {
    return Empty(T).init();
}

/// A streaming iterator that yields items produced by a generator function `gen_fn`.
/// Mirrors `streaming_iterator::FromFn<T, F>`.
pub fn FromFn(comptime T: type, comptime F: type): type {
    return struct {
        const Self = @This();

        gen_fn: F,
        item: T? = null,

        /// Constructs a `FromFn` streaming iterator.
        pub static fn init(gen_fn: F): Self {
            return Self {
                gen_fn: gen_fn,
                item: null,
            };
        }

        /// Advances by invoking `gen_fn()`.
        pub fn advance(*_) {
            _.item = _.gen_fn();
        }

        /// Returns the current item, or `null`.
        pub fn get(): T? {
            return _.item;
        }

        /// Returns a mutable pointer to the current item, or `null`.
        pub fn getMut(*_): (*T)? {
            if (_.item != null) {
                return &_.item.?;
            }
            return null;
        }

        /// Advances and returns the next item.
        pub fn next(*_): T? {
            _.advance();
            return _.item;
        }

        /// Returns `(0, None)`.
        pub fn sizeHint(): SizeHint {
            * = _;
            return SizeHint.unbounded(0);
        }

        /// Returns `false` (unknown length).
        pub fn isDone(): bool {
            * = _;
            return false;
        }
    };
}

/// Creates a `FromFn` streaming iterator from a generator function.
/// Mirrors `streaming_iterator::from_fn`.
pub fn fromFn(comptime T: type, comptime F: type, gen_fn: F): FromFn(T, F) {
    return FromFn(T, F).init(gen_fn);
}

/// A streaming iterator that yields a single element exactly once.
/// Mirrors `streaming_iterator::Once<T>`.
pub fn Once(comptime T: type): type {
    return struct {
        const Self = @This();

        first: bool = true,
        item: T? = null,

        /// Constructs a `Once` streaming iterator yielding `item`.
        pub static fn init(item: T): Self {
            return Self {
                first: true,
                item: item,
            };
        }

        /// Advances the iterator (first call exposes `item`, subsequent calls clear it).
        pub fn advance(*_) {
            if (_.first) {
                _.first = false;
            } else {
                _.item = null;
            }
        }

        /// Double-ended advance from the back (identical to `advance` for 1 element).
        pub fn advanceBack(*_) {
            _.advance();
        }

        /// Returns the item after the first advance, or `null`.
        pub fn get(): T? {
            if (_.first) return null;
            return _.item;
        }

        /// Returns a mutable pointer to the item after the first advance, or `null`.
        pub fn getMut(*_): (*T)? {
            if (_.first) return null;
            if (_.item != null) {
                return &_.item.?;
            }
            return null;
        }

        /// Advances and returns the item.
        pub fn next(*_): T? {
            _.advance();
            return _.get();
        }

        /// Advances from the back and returns the item.
        pub fn nextBack(*_): T? {
            _.advanceBack();
            return _.get();
        }

        /// Returns `(1, Some(1))` before first advance, `(0, Some(0))` after.
        pub fn sizeHint(): SizeHint {
            const len: usize = if (_.first) 1 else 0;
            return SizeHint.exact(len);
        }

        /// Returns `true` after the item has been yielded.
        pub fn isDone(): bool {
            return !_.first;
        }

        /// Returns `1` if not yet yielded, `0` otherwise.
        pub fn count(): usize {
            return if (_.first) 1 else 0;
        }
    };
}

/// Creates a streaming iterator yielding `item` exactly once.
/// Mirrors `streaming_iterator::once`.
pub fn once(comptime T: type, item: T): Once(T) {
    return Once(T).init(item);
}

/// A streaming iterator that lazily produces a single item via a generator function.
/// Mirrors `streaming_iterator::OnceWith<T, F>`.
pub fn OnceWith(comptime T: type, comptime F: type): type {
    return struct {
        const Self = @This();

        gen_fn: F?,
        item: T? = null,

        /// Constructs a `OnceWith` streaming iterator.
        pub static fn init(gen_fn: F): Self {
            return Self {
                gen_fn: gen_fn,
                item: null,
            };
        }

        /// Advances: invokes `gen_fn()` once and clears `gen_fn`.
        pub fn advance(*_) {
            if (g := _.gen_fn) {
                _.item = g();
                _.gen_fn = null;
            } else {
                _.item = null;
            }
        }

        /// Double-ended advance from the back.
        pub fn advanceBack(*_) {
            _.advance();
        }

        /// Returns the produced item, or `null`.
        pub fn get(): T? {
            return _.item;
        }

        /// Returns a mutable pointer to the produced item, or `null`.
        pub fn getMut(*_): (*T)? {
            if (_.item != null) {
                return &_.item.?;
            }
            return null;
        }

        /// Advances and returns the item.
        pub fn next(*_): T? {
            _.advance();
            return _.item;
        }

        /// Advances from the back and returns the item.
        pub fn nextBack(*_): T? {
            _.advanceBack();
            return _.item;
        }

        /// Returns `(1, Some(1))` before generation, `(0, Some(0))` after.
        pub fn sizeHint(): SizeHint {
            const len: usize = if (_.gen_fn != null) 1 else 0;
            return SizeHint.exact(len);
        }

        /// Returns `true` once `gen_fn` has been consumed.
        pub fn isDone(): bool {
            return _.gen_fn == null;
        }

        /// Returns `1` if not yet generated, `0` otherwise.
        pub fn count(): usize {
            return if (_.gen_fn != null) 1 else 0;
        }
    };
}

/// Creates a `OnceWith` streaming iterator.
/// Mirrors `streaming_iterator::once_with`.
pub fn onceWith(comptime T: type, comptime F: type, gen_fn: F): OnceWith(T, F) {
    return OnceWith(T, F).init(gen_fn);
}

/// A streaming iterator that endlessly yields the same `item`.
/// Mirrors `streaming_iterator::Repeat<T>`.
pub fn Repeat(comptime T: type): type {
    return struct {
        const Self = @This();

        item: T,

        /// Constructs a `Repeat` streaming iterator.
        pub static fn init(item: T): Self {
            return Self { item: item };
        }

        /// No-op advance (infinite stream).
        pub fn advance(*_) {
            * = _;
        }

        /// No-op back advance.
        pub fn advanceBack(*_) {
            * = _;
        }

        /// Always returns `item`.
        pub fn get(): T? {
            return _.item;
        }

        /// Always returns `item`.
        pub fn next(*_): T? {
            return _.item;
        }

        /// Always returns `item`.
        pub fn nextBack(*_): T? {
            return _.item;
        }

        /// Returns `(usize::MAX, None)`.
        pub fn sizeHint(): SizeHint {
            * = _;
            return SizeHint.unbounded(std.math.maxInt(usize));
        }

        /// Always returns `false`.
        pub fn isDone(): bool {
            * = _;
            return false;
        }
    };
}

/// Creates an endless `Repeat` streaming iterator.
/// Mirrors `streaming_iterator::repeat`.
pub fn repeat(comptime T: type, item: T): Repeat(T) {
    return Repeat(T).init(item);
}

/// A streaming iterator that endlessly generates items by calling `gen_fn`.
/// Mirrors `streaming_iterator::RepeatWith<T, F>`.
pub fn RepeatWith(comptime T: type, comptime F: type): type {
    return struct {
        const Self = @This();

        gen_fn: F,
        item: T? = null,

        /// Constructs a `RepeatWith` streaming iterator.
        pub static fn init(gen_fn: F): Self {
            return Self {
                gen_fn: gen_fn,
                item: null,
            };
        }

        /// Advances by generating the next item from `gen_fn()`.
        pub fn advance(*_) {
            _.item = _.gen_fn();
        }

        /// Returns the most recently generated item, or `null` before first advance.
        pub fn get(): T? {
            return _.item;
        }

        /// Returns a mutable pointer to the current item, or `null`.
        pub fn getMut(*_): (*T)? {
            if (_.item != null) {
                return &_.item.?;
            }
            return null;
        }

        /// Advances and returns the newly generated item.
        pub fn next(*_): T? {
            _.advance();
            return _.item;
        }

        /// Returns `(usize::MAX, None)`.
        pub fn sizeHint(): SizeHint {
            * = _;
            return SizeHint.unbounded(std.math.maxInt(usize));
        }

        /// Always returns `false`.
        pub fn isDone(): bool {
            * = _;
            return false;
        }
    };
}

/// Creates a `RepeatWith` streaming iterator.
/// Mirrors `streaming_iterator::repeat_with`.
pub fn repeatWith(comptime T: type, comptime F: type, gen_fn: F): RepeatWith(T, F) {
    return RepeatWith(T, F).init(gen_fn);
}

/// A streaming iterator where each successive item is computed from the preceding one.
/// Mirrors `streaming_iterator::Successors<T, F>`.
pub fn Successors(comptime T: type, comptime F: type): type {
    return struct {
        const Self = @This();

        first: bool = true,
        item: T? = null,
        succ_fn: F,

        /// Constructs a `Successors` iterator starting from `first_item`.
        pub static fn init(first_item: T?, succ_fn: F): Self {
            return Self {
                first: true,
                item: first_item,
                succ_fn: succ_fn,
            };
        }

        /// Advances to the first item or computes `succ_fn(prev)`.
        pub fn advance(*_) {
            if (_.first) {
                _.first = false;
            } else if (cur := _.item) {
                _.item = _.succ_fn(cur);
            }
        }

        /// Returns the current item, or `null` before first advance or when exhausted.
        pub fn get(): T? {
            if (_.first) return null;
            return _.item;
        }

        /// Returns a mutable pointer to the current item.
        pub fn getMut(*_): (*T)? {
            if (_.first) return null;
            if (_.item != null) {
                return &_.item.?;
            }
            return null;
        }

        /// Advances and returns the next item.
        pub fn next(*_): T? {
            _.advance();
            return _.get();
        }

        /// Returns `(1, None)` if first item is present, `(0, Some(0))` if exhausted,
        /// or `(0, None)` while generating.
        pub fn sizeHint(): SizeHint {
            if (_.item == null) {
                return SizeHint.exact(0);
            }
            if (_.first) {
                return SizeHint.unbounded(1);
            }
            return SizeHint.unbounded(0);
        }

        /// Returns `true` if exhausted.
        pub fn isDone(): bool {
            return _.item == null;
        }
    };
}

/// Creates a `Successors` streaming iterator.
/// Mirrors `streaming_iterator::successors`.
pub fn successors(comptime T: type, comptime F: type, first_item: T?, succ_fn: F): Successors(T, F) {
    return Successors(T, F).init(first_item, succ_fn);
}
