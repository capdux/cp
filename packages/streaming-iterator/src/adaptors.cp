// Streaming iterator adaptors (Part 1): `Chain`, `Cloned`, `Copied`, `Owned`,
// `Filter`, `FilterMap`, `FilterMapDeref`, `Fuse`, `Inspect`.
// 1:1 port of `streaming-iterator/src/lib.rs`.

import { SizeHint } from "./core.cp";

/// State machine for `Chain` tracking which sub-iterator owns the current element.
pub enum ChainState {
    Init,
    First,
    Second,
    Done,
}

/// A streaming iterator that links two streaming iterators together in a chain.
/// Mirrors `streaming_iterator::Chain<A, B>`.
pub fn Chain(comptime A: type, comptime B: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        a: A,
        b: B,
        a_done: bool = false,
        b_done: bool = false,
        state: ChainState = ChainState.Init,

        /// Constructs a `Chain` over `a` followed by `b`.
        pub static fn init(a: A, b: B): Self {
            return Self {
                a: a,
                b: b,
                a_done: false,
                b_done: false,
                state: ChainState.Init,
            };
        }

        /// Advances from the front: drains `a` completely, then drains `b`.
        pub fn advance(*_) {
            if (!_.a_done) {
                _.a.advance();
                if (_.a.get() != null) {
                    _.state = ChainState.First;
                    return;
                }
                _.a_done = true;
            }
            if (!_.b_done) {
                _.b.advance();
                if (_.b.get() != null) {
                    _.state = ChainState.Second;
                    return;
                }
                _.b_done = true;
            }
            _.state = ChainState.Done;
        }

        /// Advances from the back: drains `b` from the back, then `a` from the back.
        pub fn advanceBack(*_) {
            if (!_.b_done) {
                _.b.advanceBack();
                if (_.b.get() != null) {
                    _.state = ChainState.Second;
                    return;
                }
                _.b_done = true;
            }
            if (!_.a_done) {
                _.a.advanceBack();
                if (_.a.get() != null) {
                    _.state = ChainState.First;
                    return;
                }
                _.a_done = true;
            }
            _.state = ChainState.Done;
        }

        /// Returns the current element from whichever iterator is active.
        pub fn get(): Item? {
            return switch (_.state) {
                ChainState.Init => null,
                ChainState.First => _.a.get(),
                ChainState.Second => _.b.get(),
                ChainState.Done => null,
            };
        }

        /// Returns a mutable pointer to the current element.
        pub fn getMut(*_): (*Item)? {
            return switch (_.state) {
                ChainState.Init => null,
                ChainState.First => _.a.getMut(),
                ChainState.Second => _.b.getMut(),
                ChainState.Done => null,
            };
        }

        /// Advances from the front and returns the next element.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Advances from the back and returns the next element.
        pub fn nextBack(*_): Item? {
            _.advanceBack();
            return _.get();
        }

        /// Advances from the front and returns a mutable pointer.
        pub fn nextMut(*_): (*Item)? {
            _.advance();
            return _.getMut();
        }

        /// Advances from the back and returns a mutable pointer.
        pub fn nextBackMut(*_): (*Item)? {
            _.advanceBack();
            return _.getMut();
        }

        /// Combines size hints of `a` and `b`.
        pub fn sizeHint(): SizeHint {
            const ha = if (_.a_done) SizeHint.exact(0) else _.a.sizeHint();
            const hb = if (_.b_done) SizeHint.exact(0) else _.b.sizeHint();
            return ha.add(hb);
        }

        /// Returns `true` if both `a` and `b` are done.
        pub fn isDone(): bool {
            return (_.a_done || _.a.isDone()) && (_.b_done || _.b.isDone());
        }

        /// Counts total remaining elements across `a` and `b`.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (_.next() != null) {
                n += 1;
            }
            return n;
        }

        /// Folds all remaining elements from front to back.
        pub fn fold(*_, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (v := _.next()) {
                acc = func(acc, v);
            }
            return acc;
        }

        /// Folds all remaining elements from back to front.
        pub fn rfold(*_, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (v := _.nextBack()) {
                acc = func(acc, v);
            }
            return acc;
        }
    };
}

/// Chains two streaming iterators `a` and `b`.
pub fn chain(comptime A: type, comptime B: type, comptime Item: type, a: A, b: B): Chain(A, B, Item) {
    return Chain(A, B, Item).init(a, b);
}

/// A standard-style iterator which clones the elements of a streaming iterator.
/// Mirrors `streaming_iterator::Cloned<I>`.
pub fn Cloned(comptime I: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,

        /// Wraps `inner` in a `Cloned` iterator.
        pub static fn init(inner: I): Self {
            return Self { inner: inner };
        }

        /// Advances `inner` and returns the cloned element.
        pub fn next(*_): Item? {
            _.inner.advance();
            if (v := _.inner.get()) {
                return v.clone();
            }
            return null;
        }

        /// Advances `inner` from the back and returns the cloned element.
        pub fn nextBack(*_): Item? {
            _.inner.advanceBack();
            if (v := _.inner.get()) {
                return v.clone();
            }
            return null;
        }

        /// Delegates `sizeHint` to `inner`.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint();
        }

        /// Counts remaining elements.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (true) {
                _.inner.advance();
                if (_.inner.get() == null) break;
                n += 1;
            }
            return n;
        }
    };
}

/// Creates a `Cloned` iterator from a streaming iterator `inner`.
pub fn cloned(comptime I: type, comptime Item: type, inner: I): Cloned(I, Item) {
    return Cloned(I, Item).init(inner);
}

/// A standard-style iterator which copies the elements of a streaming iterator.
/// Mirrors `streaming_iterator::Copied<I>`.
pub fn Copied(comptime I: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,

        /// Wraps `inner` in a `Copied` iterator.
        pub static fn init(inner: I): Self {
            return Self { inner: inner };
        }

        /// Advances `inner` and returns a copy of the element.
        pub fn next(*_): Item? {
            _.inner.advance();
            return _.inner.get();
        }

        /// Advances `inner` from the back and returns a copy of the element.
        pub fn nextBack(*_): Item? {
            _.inner.advanceBack();
            return _.inner.get();
        }

        /// Delegates `sizeHint` to `inner`.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint();
        }

        /// Counts remaining elements.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (_.next() != null) {
                n += 1;
            }
            return n;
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

/// Creates a `Copied` iterator from a streaming iterator `inner`.
pub fn copied(comptime I: type, comptime Item: type, inner: I): Copied(I, Item) {
    return Copied(I, Item).init(inner);
}

/// A standard-style iterator which converts borrowed items into owned items via `toOwned()`.
/// Mirrors `streaming_iterator::Owned<I>`.
pub fn Owned(comptime I: type, comptime OwnedItem: type): type {
    return struct {
        const Self = @This();

        inner: I,

        /// Wraps `inner` in an `Owned` iterator.
        pub static fn init(inner: I): Self {
            return Self { inner: inner };
        }

        /// Advances `inner` and converts the yielded item via `.toOwned()`.
        pub fn next(*_): OwnedItem? {
            _.inner.advance();
            if (v := _.inner.get()) {
                return v.toOwned();
            }
            return null;
        }

        /// Advances `inner` from the back and converts the yielded item via `.toOwned()`.
        pub fn nextBack(*_): OwnedItem? {
            _.inner.advanceBack();
            if (v := _.inner.get()) {
                return v.toOwned();
            }
            return null;
        }

        /// Delegates `sizeHint` to `inner`.
        pub fn sizeHint(): SizeHint {
            return _.inner.sizeHint();
        }
    };
}

/// Creates an `Owned` iterator from a streaming iterator `inner`.
pub fn owned(comptime I: type, comptime OwnedItem: type, inner: I): Owned(I, OwnedItem) {
    return Owned(I, OwnedItem).init(inner);
}

/// A streaming iterator that filters the elements of `inner` with a predicate `pred`.
/// Mirrors `streaming_iterator::Filter<I, F>`.
pub fn Filter(comptime I: type, comptime Item: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        pred: F,

        /// Constructs a `Filter` over `inner` with predicate `pred`.
        pub static fn init(inner: I, pred: F): Self {
            return Self {
                inner: inner,
                pred: pred,
            };
        }

        /// Advances `inner` until an element satisfies `pred` or `inner` is exhausted.
        pub fn advance(*_) {
            while (true) {
                _.inner.advance();
                if (v := _.inner.get()) {
                    if (_.pred(v)) {
                        return;
                    }
                } else {
                    return;
                }
            }
        }

        /// Advances `inner` from the back until an element satisfies `pred`.
        pub fn advanceBack(*_) {
            while (true) {
                _.inner.advanceBack();
                if (v := _.inner.get()) {
                    if (_.pred(v)) {
                        return;
                    }
                } else {
                    return;
                }
            }
        }

        /// Returns the current matching element, or `null`.
        pub fn get(): Item? {
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current matching element, or `null`.
        pub fn getMut(*_): (*Item)? {
            return _.inner.getMut();
        }

        /// Advances from the front and returns the next matching element.
        pub fn next(*_): Item? {
            _.advance();
            return _.get();
        }

        /// Advances from the back and returns the next matching element.
        pub fn nextBack(*_): Item? {
            _.advanceBack();
            return _.get();
        }

        /// Returns `(0, inner.sizeHint().upper)` since all items might be filtered out.
        pub fn sizeHint(): SizeHint {
            const h = _.inner.sizeHint();
            return SizeHint.new(0, h.upper);
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }

        /// Counts remaining matching elements.
        pub fn count(*_): usize {
            let n: usize = 0;
            while (_.next() != null) {
                n += 1;
            }
            return n;
        }

        /// Folds remaining matching elements from front to back.
        pub fn fold(*_, comptime Acc: type, init_val: Acc, comptime FoldF: type, func: FoldF): Acc {
            let acc = init_val;
            while (v := _.next()) {
                acc = func(acc, v);
            }
            return acc;
        }
    };
}

/// Creates a `Filter` streaming iterator.
pub fn filter(comptime I: type, comptime Item: type, comptime F: type, inner: I, pred: F): Filter(I, Item, F) {
    return Filter(I, Item, F).init(inner, pred);
}

/// A streaming iterator that both filters and maps elements with `func: fn(Item) -> B?`.
/// Mirrors `streaming_iterator::FilterMap<I, B, F>`.
pub fn FilterMap(comptime I: type, comptime B: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        func: F,
        item: B? = null,

        /// Constructs a `FilterMap` over `inner` and transform `func`.
        pub static fn init(inner: I, func: F): Self {
            return Self {
                inner: inner,
                func: func,
                item: null,
            };
        }

        /// Advances `inner` until `func(elem)` returns a non-null `B`.
        pub fn advance(*_) {
            while (true) {
                _.inner.advance();
                if (v := _.inner.get()) {
                    const mapped = _.func(v);
                    if (mapped != null) {
                        _.item = mapped;
                        return;
                    }
                } else {
                    _.item = null;
                    return;
                }
            }
        }

        /// Advances `inner` from the back until `func(elem)` returns a non-null `B`.
        pub fn advanceBack(*_) {
            while (true) {
                _.inner.advanceBack();
                if (v := _.inner.get()) {
                    const mapped = _.func(v);
                    if (mapped != null) {
                        _.item = mapped;
                        return;
                    }
                } else {
                    _.item = null;
                    return;
                }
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

        /// Returns `(0, inner.sizeHint().upper)`.
        pub fn sizeHint(): SizeHint {
            const h = _.inner.sizeHint();
            return SizeHint.new(0, h.upper);
        }

        /// Delegates `isDone` to `inner`.
        pub fn isDone(): bool {
            return _.inner.isDone();
        }
    };
}

/// Creates a `FilterMap` streaming iterator.
pub fn filterMap(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): FilterMap(I, B, F) {
    return FilterMap(I, B, F).init(inner, func);
}

/// A streaming iterator that filters, maps, and dereferences elements.
/// Mirrors `streaming_iterator::FilterMapDeref<I, F>`.
pub fn FilterMapDeref(comptime I: type, comptime B: type, comptime F: type): type {
    return FilterMap(I, B, F);
}

/// Creates a `FilterMapDeref` streaming iterator.
pub fn filterMapDeref(comptime I: type, comptime B: type, comptime F: type, inner: I, func: F): FilterMapDeref(I, B, F) {
    return FilterMapDeref(I, B, F).init(inner, func);
}

/// A streaming iterator that yields `null` forever after the underlying iterator
/// first yields `null`.
/// Mirrors `streaming_iterator::Fuse<I>`.
pub fn Fuse(comptime I: type, comptime Item: type): type {
    return struct {
        const Self = @This();

        inner: I,
        done: bool = false,

        /// Constructs a `Fuse` wrapping `inner`.
        pub static fn init(inner: I): Self {
            return Self {
                inner: inner,
                done: false,
            };
        }

        /// Advances `inner` unless already fused-done.
        pub fn advance(*_) {
            if (_.done) return;
            _.inner.advance();
            if (_.inner.get() == null) {
                _.done = true;
            }
        }

        /// Advances `inner` from the back unless already fused-done.
        pub fn advanceBack(*_) {
            if (_.done) return;
            _.inner.advanceBack();
            if (_.inner.get() == null) {
                _.done = true;
            }
        }

        /// Returns the current item, or `null` if fused-done.
        pub fn get(): Item? {
            if (_.done) return null;
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item, or `null` if fused-done.
        pub fn getMut(*_): (*Item)? {
            if (_.done) return null;
            return _.inner.getMut();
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

        /// Returns `(0, Some(0))` if fused-done, otherwise delegates to `inner`.
        pub fn sizeHint(): SizeHint {
            if (_.done) return SizeHint.exact(0);
            return _.inner.sizeHint();
        }

        /// Returns `true` if fused-done or `inner.isDone()`.
        pub fn isDone(): bool {
            return _.done || _.inner.isDone();
        }
    };
}

/// Creates a `Fuse` streaming iterator.
pub fn fuse(comptime I: type, comptime Item: type, inner: I): Fuse(I, Item) {
    return Fuse(I, Item).init(inner);
}

/// A streaming iterator that calls a closure `func` on each element before yielding it.
/// Mirrors `streaming_iterator::Inspect<I, F>`.
pub fn Inspect(comptime I: type, comptime Item: type, comptime F: type): type {
    return struct {
        const Self = @This();

        inner: I,
        func: F,

        /// Constructs an `Inspect` wrapping `inner` with callback `func`.
        pub static fn init(inner: I, func: F): Self {
            return Self {
                inner: inner,
                func: func,
            };
        }

        /// Advances `inner` and invokes `func` on the yielded item if present.
        pub fn advance(*_) {
            _.inner.advance();
            if (v := _.inner.get()) {
                _.func(v);
            }
        }

        /// Advances `inner` from the back and invokes `func` on the yielded item.
        pub fn advanceBack(*_) {
            _.inner.advanceBack();
            if (v := _.inner.get()) {
                _.func(v);
            }
        }

        /// Returns the current item.
        pub fn get(): Item? {
            return _.inner.get();
        }

        /// Returns a mutable pointer to the current item.
        pub fn getMut(*_): (*Item)? {
            return _.inner.getMut();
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

/// Creates an `Inspect` streaming iterator.
pub fn inspect(comptime I: type, comptime Item: type, comptime F: type, inner: I, func: F): Inspect(I, Item, F) {
    return Inspect(I, Item, F).init(inner, func);
}
