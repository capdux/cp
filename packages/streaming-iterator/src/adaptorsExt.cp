// Streaming iterator adaptors (Part 2): `Map`, `MapDeref`, `MapDerefMut`, `MapRef`,
// `FlatMap`, `Flatten`, `Skip`, `SkipWhile`, `Take`, `TakeWhile`, `Rev`.
// 1:1 port of `streaming-iterator/src/lib.rs`.

import { SizeHint } from "./core.cp";

/// A streaming iterator that transforms each element of `inner` via `func`.
/// Mirrors `streaming_iterator::Map<I, B, F>`.
pub fn Map(comptime I: type, comptime B: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        func: F,
        item: B? = null,

        /// Constructs a `Map` over `inner` and transform `func`.
        pub static fn init(inner: I, func: F): Self {
            return Self {
                inner: inner,
                func: func,
                item: null,
            };
        }

        /// Advances `inner` and stores `func(v)` in `item`.
        pub fn advance(*_) {
            _.inner.advance();
            if (v := _.inner.get()) {
                _.item = _.func(v);
            } else {
                _.item = null;
            }
        }

        /// Advances `inner` from the back and stores `func(v)` in `item`.
        pub fn advanceBack(*_) {
            _.inner.advanceBack();
            if (v := _.inner.get()) {
                _.item = _.func(v);
            } else {
                _.item = null;
            }
        }

        /// Returns the current mapped value, or `null`.
        pub fn get(): B? {
            return _.item;
        }

        /// Returns a mutable pointer to the current mapped value, or `null`.
        pub fn getMut(*_): (*B)? {
            if (_.item != null) {
                return &_.item.?;
            }
            return null;
        }

        /// Advances from the front and returns the next mapped value.
        pub fn next(*_): B? {
            _.advance();
            return _.item;
        }

        /// Advances from the back and returns the next mapped value.
        pub fn nextBack(*_): B? {
            _.advanceBack();
            return _.item;
        }

        /// Delegates `sizeHint` to `inner`.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint();
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }

        /// Folds mapped elements from front to back.
        pub fn fold(*_, comptime Acc: type, init_val: Acc, comptime FoldF: type, fold_fn: FoldF): Acc {
            let acc = init_val;
            while (v := _.next()) {
                acc = fold_fn(acc, v);
            }
            return acc;
        }
    };
}

/// Creates a `Map` streaming iterator.
pub fn map(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): Map(I, B, F) {
    return Map(I, B, F).init(inner, func);
}

/// A streaming iterator that transforms and dereferences elements of `inner`.
/// Mirrors `streaming_iterator::MapDeref<I, F>`.
pub fn MapDeref(comptime I: type, comptime B: type, comptime F: type): type {
    return Map(I, B, F);
}

/// Creates a `MapDeref` streaming iterator.
pub fn mapDeref(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): MapDeref(I, B, F) {
    return MapDeref(I, B, F).init(inner, func);
}

/// A mutable streaming iterator that transforms and mutably dereferences elements.
/// Mirrors `streaming_iterator::MapDerefMut<I, F>`.
pub fn MapDerefMut(comptime I: type, comptime B: type, comptime F: type): type {
    return Map(I, B, F);
}

/// Creates a `MapDerefMut` streaming iterator.
pub fn mapDerefMut(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): MapDerefMut(I, B, F) {
    return MapDerefMut(I, B, F).init(inner, func);
}

/// A streaming iterator that maps elements by reference without storing an owned copy.
/// Mirrors `streaming_iterator::MapRef<I, F>`.
pub fn MapRef(comptime I: type, comptime B: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        func: F,

        /// Constructs a `MapRef` over `inner` and projection `func`.
        pub static fn init(inner: I, func: F): Self {
            return Self {
                inner: inner,
                func: func,
            };
        }

        /// Advances `inner`.
        pub fn advance(*_) {
            _.inner.advance();
        }

        /// Advances `inner` from the back.
        pub fn advanceBack(*_) {
            _.inner.advanceBack();
        }

        /// Projects the current element via `func`.
        pub fn get(): B? {
            if (v := _.inner.get()) {
                return _.func(v);
            }
            return null;
        }

        /// Advances from the front and returns the projected element.
        pub fn next(*_): B? {
            _.advance();
            return _.get();
        }

        /// Advances from the back and returns the projected element.
        pub fn nextBack(*_): B? {
            _.advanceBack();
            return _.get();
        }

        /// Delegates `sizeHint` to `inner`.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint();
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }
    };
}

/// Creates a `MapRef` streaming iterator.
pub fn mapRef(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): MapRef(I, B, F) {
    return MapRef(I, B, F).init(inner, func);
}

/// A streaming iterator that maps each element to a sub-streaming-iterator `J`
/// and flattens the nested results into a single stream.
/// Mirrors `streaming_iterator::FlatMap<I, J, F>`.
pub fn FlatMap(comptime I: type, comptime J: type, comptime Item: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        func: F,
        front_iter: J? = null,
        back_iter: J? = null,
        active_back: bool = false,

        /// Constructs a `FlatMap` over `inner` and sub-iterator factory `func`.
        pub static fn init(inner: I, func: F): Self {
            return Self {
                inner: inner,
                func: func,
                front_iter: null,
                back_iter: null,
                active_back: false,
            };
        }

        /// Advances from the front across nested sub-iterators.
        pub fn advance(*_) {
            _.active_back = false;
            while (true) {
                if (_.front_iter != null) {
                    _.front_iter.?.advance();
                    if (_.front_iter.?.get() != null) {
                        return;
                    }
                    _.front_iter = null;
                }
                _.inner.advance();
                if (v := _.inner.get()) {
                    _.front_iter = _.func(v);
                } else {
                    if (_.back_iter != null) {
                        _.front_iter = _.back_iter;
                        _.back_iter = null;
                    } else {
                        return;
                    }
                }
            }
        }

        /// Advances from the back across nested sub-iterators.
        pub fn advanceBack(*_) {
            _.active_back = true;
            while (true) {
                if (_.back_iter != null) {
                    _.back_iter.?.advanceBack();
                    if (_.back_iter.?.get() != null) {
                        return;
                    }
                    _.back_iter = null;
                }
                _.inner.advanceBack();
                if (v := _.inner.get()) {
                    _.back_iter = _.func(v);
                } else {
                    if (_.front_iter != null) {
                        _.back_iter = _.front_iter;
                        _.front_iter = null;
                    } else {
                        return;
                    }
                }
            }
        }

        /// Returns the current item from the active sub-iterator.
        pub fn get(): Item? {
            if (_.active_back) {
                if (b := _.back_iter) {
                    return b.get();
                }
                return null;
            }
            if (f := _.front_iter) {
                return f.get();
            }
            return null;
        }

        /// Advances from the front and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Advances from the back and returns the next item.
        pub fn nextBack(*_): Item? {
            _.advanceBack();
            return _.get();
        }

        /// Returns lower bound from active sub-iterators and unbounded upper.
        pub fn sizeHint(): SizeHint {
            let low: usize = 0;
            if (f := _.front_iter) {
                low = low +| f.sizeHint().lower;
            }
            if (b := _.back_iter) {
                low = low +| b.sizeHint().lower;
            }
            return SizeHint.unbounded(low);
        }

        /// Returns `true` if outer and active sub-iterators are done.
        pub fn isDone(): bool {
            return _.inner.isDone() && _.front_iter == null && _.back_iter == null;
        }
    };
}

/// Creates a `FlatMap` streaming iterator.
pub fn flatMap(comptime I: type, comptime J: type, comptime Item: type, comptime F: type, inner: I, func: F): FlatMap(I, J, Item, F) {
    return FlatMap(I, J, Item, F).init(inner, func);
}

/// A streaming iterator that flattens a stream of streaming iterators `J`.
/// Mirrors `streaming_iterator::Flatten<I>`.
pub fn Flatten(comptime I: type, comptime J: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,
        front_iter: J? = null,
        back_iter: J? = null,
        active_back: bool = false,

        /// Constructs a `Flatten` over an outer streaming iterator yielding `J`.
        pub static fn init(inner: I): Self {
            return Self {
                inner: inner,
                front_iter: null,
                back_iter: null,
                active_back: false,
            };
        }

        /// Advances from the front across nested iterators.
        pub fn advance(*_) {
            _.active_back = false;
            while (true) {
                if (_.front_iter != null) {
                    _.front_iter.?.advance();
                    if (_.front_iter.?.get() != null) {
                        return;
                    }
                    _.front_iter = null;
                }
                _.inner.advance();
                if (sub := _.inner.get()) {
                    _.front_iter = sub;
                } else {
                    if (_.back_iter != null) {
                        _.front_iter = _.back_iter;
                        _.back_iter = null;
                    } else {
                        return;
                    }
                }
            }
        }

        /// Advances from the back across nested iterators.
        pub fn advanceBack(*_) {
            _.active_back = true;
            while (true) {
                if (_.back_iter != null) {
                    _.back_iter.?.advanceBack();
                    if (_.back_iter.?.get() != null) {
                        return;
                    }
                    _.back_iter = null;
                }
                _.inner.advanceBack();
                if (sub := _.inner.get()) {
                    _.back_iter = sub;
                } else {
                    if (_.front_iter != null) {
                        _.back_iter = _.front_iter;
                        _.front_iter = null;
                    } else {
                        return;
                    }
                }
            }
        }

        /// Returns the current item.
        pub fn get(): Item? {
            if (_.active_back) {
                if (b := _.back_iter) {
                    return b.get();
                }
                return null;
            }
            if (f := _.front_iter) {
                return f.get();
            }
            return null;
        }

        /// Advances from the front and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Advances from the back and returns the next item.
        pub fn nextBack(*_): Item? {
            _.advanceBack();
            return _.get();
        }

        /// Returns lower bound from active sub-iterators.
        pub fn sizeHint(): SizeHint {
            let low: usize = 0;
            if (f := _.front_iter) {
                low = low +| f.sizeHint().lower;
            }
            if (b := _.back_iter) {
                low = low +| b.sizeHint().lower;
            }
            return SizeHint.unbounded(low);
        }

        /// Returns `true` if exhausted.
        pub fn isDone(): bool {
            return _.inner.isDone() && _.front_iter == null && _.back_iter == null;
        }
    };
}

/// Creates a `Flatten` streaming iterator.
pub fn flatten(comptime I: type, comptime J: type, comptime Item: type, inner: I): Flatten(I, J, Item) {
    return Flatten(I, J, Item).init(inner);
}

/// A streaming iterator that skips the first `n` elements of `inner`.
/// Mirrors `streaming_iterator::Skip<I>`.
pub fn Skip(comptime I: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,
        n: usize,

        /// Constructs a `Skip` skipping the first `n` elements of `inner`.
        pub static fn init(inner: I, n: usize): Self {
            return Self {
                inner: inner,
                n: n,
            };
        }

        /// Skips remaining `n` items on first call, then advances normally.
        pub fn advance(*_) {
            while (_.n > 0) {
                _.inner.advance();
                if (_.inner.get() == null) {
                    _.n = 0;
                    return;
                }
                _.n -= 1;
            }
            _.inner.advance();
        }

        /// Returns the current item.
        pub fn get(): Item? {
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item.
        pub fn getMut(*_): (*Item)? {
            return _.inner.getMut();
        }

        /// Advances and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Returns `inner.sizeHint()` reduced by `n` with saturation.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint().saturatingSub(_.n);
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }
    };
}

/// Creates a `Skip` streaming iterator.
pub fn skip(comptime I: type, comptime Item: type, inner: I, n: usize): Skip(I, Item) {
    return Skip(I, Item).init(inner, n);
}

/// A streaming iterator that skips elements while `pred` returns `true`,
/// then yields all remaining elements.
/// Mirrors `streaming_iterator::SkipWhile<I, F>`.
pub fn SkipWhile(comptime I: type, comptime Item: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        pred: F,
        skipping: bool = true,

        /// Constructs a `SkipWhile` over `inner` and predicate `pred`.
        pub static fn init(inner: I, pred: F): Self {
            return Self {
                inner: inner,
                pred: pred,
                skipping: true,
            };
        }

        /// Advances, skipping elements while `pred(v)` is `true`.
        pub fn advance(*_) {
            if (!_.skipping) {
                _.inner.advance();
                return;
            }
            while (true) {
                _.inner.advance();
                if (v := _.inner.get()) {
                    if (!_.pred(v)) {
                        _.skipping = false;
                        return;
                    }
                } else {
                    _.skipping = false;
                    return;
                }
            }
        }

        /// Returns the current item.
        pub fn get(): Item? {
            if (_.skipping) return null;
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item.
        pub fn getMut(*_): (*Item)? {
            if (_.skipping) return null;
            return _.inner.getMut();
        }

        /// Advances and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Returns `(0, inner.sizeHint().upper)` while skipping, else `inner.sizeHint()`.
        pub fn sizeHint(): SizeHint {
            const h = _.inner.sizeHint();
            if (_.skipping) {
                return SizeHint.new(0, h.upper);
            }
            return h;
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }
    };
}

/// Creates a `SkipWhile` streaming iterator.
pub fn skipWhile(comptime I: type, comptime Item: type, comptime F: type, inner: I, pred: F): SkipWhile(I, Item, F) {
    return SkipWhile(I, Item, F).init(inner, pred);
}

/// A streaming iterator that yields at most `n` elements from `inner`.
/// Mirrors `streaming_iterator::Take<I>`.
pub fn Take(comptime I: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,
        remaining: usize,
        exhausted: bool = false,

        /// Constructs a `Take` yielding at most `n` elements from `inner`.
        pub static fn init(inner: I, n: usize): Self {
            return Self {
                inner: inner,
                remaining: n,
                exhausted: false,
            };
        }

        /// Advances `inner` if `remaining > 0`, otherwise marks exhausted.
        pub fn advance(*_) {
            if (_.remaining == 0) {
                _.exhausted = true;
                return;
            }
            _.remaining -= 1;
            _.inner.advance();
            if (_.inner.get() == null) {
                _.exhausted = true;
            }
        }

        /// Returns the current item, or `null` if exhausted.
        pub fn get(): Item? {
            if (_.exhausted) return null;
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item, or `null` if exhausted.
        pub fn getMut(*_): (*Item)? {
            if (_.exhausted) return null;
            return _.inner.getMut();
        }

        /// Advances and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Clamps `inner.sizeHint()` to `remaining`.
        pub fn sizeHint(): SizeHint {
            if (_.exhausted) return SizeHint.exact(0);
            return _.inner.sizeHint().clampMax(_.remaining);
        }

        /// Returns `true` if `remaining == 0` or `inner.isDone()`.
        pub fn isDone(): bool {
            return _.exhausted || _.remaining == 0 || _.inner.isDone();
        }
    };
}

/// Creates a `Take` streaming iterator.
pub fn take(comptime I: type, comptime Item: type, inner: I, n: usize): Take(I, Item) {
    return Take(I, Item).init(inner, n);
}

/// A streaming iterator that yields elements while `pred` returns `true`,
/// stopping permanently on the first `false`.
/// Mirrors `streaming_iterator::TakeWhile<I, F>`.
pub fn TakeWhile(comptime I: type, comptime Item: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        pred: F,
        done: bool = false,

        /// Constructs a `TakeWhile` over `inner` and predicate `pred`.
        pub static fn init(inner: I, pred: F): Self {
            return Self {
                inner: inner,
                pred: pred,
                done: false,
            };
        }

        /// Advances `inner` and tests `pred`; permanently finishes on first `false`.
        pub fn advance(*_) {
            if (_.done) return;
            _.inner.advance();
            if (v := _.inner.get()) {
                if (!_.pred(v)) {
                    _.done = true;
                }
            } else {
                _.done = true;
            }
        }

        /// Returns the current item, or `null` once `done`.
        pub fn get(): Item? {
            if (_.done) return null;
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item, or `null` once `done`.
        pub fn getMut(*_): (*Item)? {
            if (_.done) return null;
            return _.inner.getMut();
        }

        /// Advances and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Returns `(0, Some(0))` if `done`, otherwise `(0, inner.sizeHint().upper)`.
        pub fn sizeHint(): SizeHint {
            if (_.done) return SizeHint.exact(0);
            const h = _.inner.sizeHint();
            return SizeHint.new(0, h.upper);
        }

        /// Returns `true` if `done` or `inner.isDone()`.
        pub fn isDone(): bool {
            return _.done || _.inner.isDone();
        }
    };
}

/// Creates a `TakeWhile` streaming iterator.
pub fn takeWhile(comptime I: type, comptime Item: type, comptime F: type, inner: I, pred: F): TakeWhile(I, Item, F) {
    return TakeWhile(I, Item, F).init(inner, pred);
}

/// A double-ended streaming iterator with the direction inverted.
/// Mirrors `streaming_iterator::Rev<I>`.
pub fn Rev(comptime I: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,

        /// Constructs a `Rev` inverting `inner`.
        pub static fn init(inner: I): Self {
            return Self { inner: inner };
        }

        /// Advances from the back of `inner`.
        pub fn advance(*_) {
            _.inner.advanceBack();
        }

        /// Advances from the front of `inner`.
        pub fn advanceBack(*_) {
            _.inner.advance();
        }

        /// Returns the current item.
        pub fn get(): Item? {
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item.
        pub fn getMut(*_): (*Item)? {
            return _.inner.getMut();
        }

        /// Advances (from the back of `inner`) and returns the next item.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Advances back (from the front of `inner`) and returns the next item.
        pub fn nextBack(*_): Item? {
            _.advanceBack();
            return _.get();
        }

        /// Advances and returns a mutable pointer.
        pub fn nextMut(*_): (*Item)? {
            _.advance();
            return _.getMut();
        }

        /// Advances back and returns a mutable pointer.
        pub fn nextBackMut(*_): (*Item)? {
            _.advanceBack();
            return _.getMut();
        }

        /// Delegates `sizeHint` to `inner`.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint();
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }

        /// Counts remaining elements.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (_.next() != null) {
                n += 1;
            }
            return n;
        }
    };
}

/// Creates a `Rev` streaming iterator inverting `inner`.
pub fn rev(comptime I: type, comptime Item: type, inner: I): Rev(I, Item) {
    return Rev(I, Item).init(inner);
}
