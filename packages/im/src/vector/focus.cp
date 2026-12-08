// packages/im/src/vector/focus.cp
// `VectorStorage<A>` backing representation and O(1) cached-chunk `Focus<A>` / `FocusMut<A>`
// views for `im::Vector<A>`.
// Ported from `im/src/vector/focus.rs`.
const std = @import("std");
import { Chunk, SizeHint } from "sized-chunks";
import { VECTOR_CHUNK_SIZE, ImError } from "../config.cp";
import { Side, RefBox, swapValues } from "../util.cp";
import { RrbNode, RrbNodeKind, RrbChunkLookup, RrbChunkLookupMut } from "../nodes/rrb.cp";

/// Representation tier of a persistent `Vector<A>`.
/// Mirrors `im::vector::VectorInner<A>`:
/// - `Inline`: up to 64 elements stored inline with zero heap allocation.
/// - `Single`: a single reference-counted heap `Chunk<A>`.
/// - `Full`: front `Chunk<A>` + middle `RrbNode<A>` + back `Chunk<A>`.
pub enum VectorReprKind {
    Inline,
    Single,
    Full,
}

/// Backing storage for `Vector<A>`, shared cleanly between `Vector<A>`, `Focus<A>`, and `FocusMut<A>`.
pub struct VectorStorage<A> {
    pub kind: VectorReprKind,
    pub total_len: usize,
    pub inline_chunk: Chunk<A>,
    pub front_chunk: RefBox<Chunk<A> >?,
    pub middle_tree: RefBox<RrbNode<A> >?,
    pub back_chunk: RefBox<Chunk<A> >?,
    pub allocator: std.mem.Allocator,

    /// Construct an empty inline `VectorStorage<A>`.
    pub static fn empty(allocator: std.mem.Allocator): VectorStorage<A> {
        return VectorStorage<A> {
            kind: VectorReprKind.Inline,
            total_len: 0,
            inline_chunk: Chunk<A>.new(),
            front_chunk: null,
            middle_tree: null,
            back_chunk: null,
            allocator: allocator,
        };
    }

    /// Clone this `VectorStorage<A>` in O(1) for `Single`/`Full` via structural sharing.
    pub fn cloneStorage(): VectorStorage<A> {
        switch (_.kind) {
            .Inline => {
                return VectorStorage<A> {
                    kind: VectorReprKind.Inline,
                    total_len: _.total_len,
                    inline_chunk: _.inline_chunk.clone(),
                    front_chunk: null,
                    middle_tree: null,
                    back_chunk: null,
                    allocator: _.allocator,
                };
            },
            .Single => {
                let f_opt: RefBox<Chunk<A> >? = null;
                if (f := _.front_chunk) {
                    f_opt = f.cloneRef();
                }
                return VectorStorage<A> {
                    kind: VectorReprKind.Single,
                    total_len: _.total_len,
                    inline_chunk: Chunk<A>.new(),
                    front_chunk: f_opt,
                    middle_tree: null,
                    back_chunk: null,
                    allocator: _.allocator,
                };
            },
            .Full => {
                let f_opt: RefBox<Chunk<A> >? = null;
                if (f := _.front_chunk) {
                    f_opt = f.cloneRef();
                }
                let m_opt: RefBox<RrbNode<A> >? = null;
                if (m := _.middle_tree) {
                    m_opt = m.cloneRef();
                }
                let b_opt: RefBox<Chunk<A> >? = null;
                if (b := _.back_chunk) {
                    b_opt = b.cloneRef();
                }
                return VectorStorage<A> {
                    kind: VectorReprKind.Full,
                    total_len: _.total_len,
                    inline_chunk: Chunk<A>.new(),
                    front_chunk: f_opt,
                    middle_tree: m_opt,
                    back_chunk: b_opt,
                    allocator: _.allocator,
                };
            },
        }
    }

    /// Release all heap-allocated chunks and RRB-tree nodes held by this storage.
    pub fn releaseStorage(*_) {
        if (f := _.front_chunk) {
            let mut_f = f;
            mut_f.release(_.allocator);
            _.front_chunk = null;
        }
        if (m := _.middle_tree) {
            let mut_m = m;
            RrbNode<A>.releaseNode(&mut_m, _.allocator);
            _.middle_tree = null;
        }
        if (b := _.back_chunk) {
            let mut_b = b;
            mut_b.release(_.allocator);
            _.back_chunk = null;
        }
        _.kind = VectorReprKind.Inline;
        _.inline_chunk.clear();
        _.total_len = 0;
    }

    /// Copy-on-write mutable access to `_.front_chunk`.
    pub fn makeFrontMut(*_): !*Chunk<A> {
        if (f := _.front_chunk) {
            let mut_f = f;
            if (mut_f.refCount() > 1) {
                const cloned = mut_f.get().clone();
                const fresh = try RefBox<Chunk<A> >.new(_.allocator, cloned);
                mut_f.release(_.allocator);
                _.front_chunk = fresh;
            }
            return &_.front_chunk.?.inner.value;
        }
        return ImError.InvalidTreeState;
    }

    /// Copy-on-write mutable access to `_.back_chunk`.
    pub fn makeBackMut(*_): !*Chunk<A> {
        if (b := _.back_chunk) {
            let mut_b = b;
            if (mut_b.refCount() > 1) {
                const cloned = mut_b.get().clone();
                const fresh = try RefBox<Chunk<A> >.new(_.allocator, cloned);
                mut_b.release(_.allocator);
                _.back_chunk = fresh;
            }
            return &_.back_chunk.?.inner.value;
        }
        return ImError.InvalidTreeState;
    }

    /// Lookup the read-only leaf chunk containing `index` and its global `[start, end)` span.
    pub static fn lookupChunkAt(storage: *const VectorStorage<A>, index: usize): !RrbChunkLookup<A> {
        if (index >= storage.total_len) return ImError.IndexOutOfBounds;
        switch (storage.kind) {
            .Inline => {
                return RrbChunkLookup<A> {
                    chunk: &storage.inline_chunk,
                    chunk_start: 0,
                    chunk_end: storage.total_len,
                    local_index: index,
                };
            },
            .Single => {
                const f = storage.front_chunk ?? return ImError.InvalidTreeState;
                return RrbChunkLookup<A> {
                    chunk: f.get(),
                    chunk_start: 0,
                    chunk_end: storage.total_len,
                    local_index: index,
                };
            },
            .Full => {
                const f = storage.front_chunk ?? return ImError.InvalidTreeState;
                const f_len = f.get().len();
                if (index < f_len) {
                    return RrbChunkLookup<A> {
                        chunk: f.get(),
                        chunk_start: 0,
                        chunk_end: f_len,
                        local_index: index,
                    };
                }
                const m = storage.middle_tree ?? return ImError.InvalidTreeState;
                const m_len = m.get().total_len;
                if (index < f_len + m_len) {
                    return RrbNode<A>.lookupChunkAt(m.get(), index - f_len, f_len);
                }
                const b = storage.back_chunk ?? return ImError.InvalidTreeState;
                const b_start = f_len + m_len;
                return RrbChunkLookup<A> {
                    chunk: b.get(),
                    chunk_start: b_start,
                    chunk_end: storage.total_len,
                    local_index: index - b_start,
                };
            },
        }
    }

    /// Lookup the mutable leaf chunk containing `index` (copy-on-write) and its global `[start, end)` span.
    pub fn lookupChunkMut(*_, index: usize): !RrbChunkLookupMut<A> {
        if (index >= _.total_len) return ImError.IndexOutOfBounds;
        switch (_.kind) {
            .Inline => {
                return RrbChunkLookupMut<A> {
                    chunk: &_.inline_chunk,
                    chunk_start: 0,
                    chunk_end: _.total_len,
                    local_index: index,
                };
            },
            .Single => {
                const f_ptr = try _.makeFrontMut();
                return RrbChunkLookupMut<A> {
                    chunk: f_ptr,
                    chunk_start: 0,
                    chunk_end: _.total_len,
                    local_index: index,
                };
            },
            .Full => {
                const f = _.front_chunk ?? return ImError.InvalidTreeState;
                const f_len = f.get().len();
                if (index < f_len) {
                    const f_ptr = try _.makeFrontMut();
                    return RrbChunkLookupMut<A> {
                        chunk: f_ptr,
                        chunk_start: 0,
                        chunk_end: f_len,
                        local_index: index,
                    };
                }
                const m = _.middle_tree ?? return ImError.InvalidTreeState;
                const m_len = m.get().total_len;
                if (index < f_len + m_len) {
                    return RrbNode<A>.lookupChunkMut(&_.middle_tree.?, _.allocator, index - f_len, f_len);
                }
                const b_start = f_len + m_len;
                const b_ptr = try _.makeBackMut();
                return RrbChunkLookupMut<A> {
                    chunk: b_ptr,
                    chunk_start: b_start,
                    chunk_end: _.total_len,
                    local_index: index - b_start,
                };
            },
        }
    }
}

/// Pair of read-only `Focus<A>` views returned by `Focus.splitAt`.
pub struct FocusSplitResult<A> {
    pub left: Focus<A>,
    pub right: Focus<A>,
}

/// Pair of mutable `FocusMut<A>` views returned by `FocusMut.splitAt`.
pub struct FocusMutSplitResult<A> {
    pub left: FocusMut<A>,
    pub right: FocusMut<A>,
}

/// Focused read-only view into a `Vector<A>` caching the most recently accessed
/// leaf chunk so sequential or localized accesses run in O(1) instead of O(log_64 n).
///
/// Mirrors `im::vector::Focus<'a, A>`.
pub struct Focus<A> {
    pub storage: *const VectorStorage<A>,
    pub view_start: usize,
    pub view_end: usize,
    pub cached_chunk: (*const Chunk<A>)?,
    pub cached_start: usize,
    pub cached_end: usize,

    /// Construct a `Focus<A>` covering the entire `VectorStorage<A>`.
    pub static fn new(storage: *const VectorStorage<A>): Focus<A> {
        return Focus<A> {
            storage: storage,
            view_start: 0,
            view_end: storage.total_len,
            cached_chunk: null,
            cached_start: 0,
            cached_end: 0,
        };
    }

    /// Construct a `Focus<A>` covering the sub-range `[start, end)`.
    pub static fn slice(storage: *const VectorStorage<A>, start: usize, end: usize): !Focus<A> {
        if (start > end || end > storage.total_len) return ImError.InvalidRange;
        return Focus<A> {
            storage: storage,
            view_start: start,
            view_end: end,
            cached_chunk: null,
            cached_start: 0,
            cached_end: 0,
        };
    }

    /// Return the number of elements in this focused view.
    pub fn len(): usize {
        return _.view_end - _.view_start;
    }

    /// Return true if this focused view is empty.
    pub fn isEmpty(): bool {
        return _.view_start == _.view_end;
    }

    /// Get a read-only pointer to the element at `idx` relative to this focus.
    /// Uses the cached leaf chunk in O(1) whenever `idx` hits the cached range.
    pub fn get(*_, idx: usize): (*const A)? {
        if (idx >= _.len()) return null;
        const abs_idx = _.view_start + idx;
        if (chunk_ptr := _.cached_chunk) {
            if (abs_idx >= _.cached_start && abs_idx < _.cached_end) {
                const sl = chunk_ptr.asSlice();
                return &sl[abs_idx - _.cached_start];
            }
        }
        const loc = VectorStorage<A>.lookupChunkAt(_.storage, abs_idx) catch return null;
        _.cached_chunk = loc.chunk;
        _.cached_start = loc.chunk_start;
        _.cached_end = loc.chunk_end;
        const sl = loc.chunk.asSlice();
        return &sl[loc.local_index];
    }

    /// Get the element value at `index` relative to this focus, returning an error if out of bounds.
    pub fn index(*_, idx: usize): !A {
        if (ptr := _.get(idx)) {
            return ptr.*;
        }
        return ImError.IndexOutOfBounds;
    }

    /// Get the cached leaf chunk containing `index` along with its local offset.
    pub fn chunkAt(*_, idx: usize): !RrbChunkLookup<A> {
        if (idx >= _.len()) return ImError.IndexOutOfBounds;
        const abs_idx = _.view_start + idx;
        if (chunk_ptr := _.cached_chunk) {
            if (abs_idx >= _.cached_start && abs_idx < _.cached_end) {
                return RrbChunkLookup<A> {
                    chunk: chunk_ptr,
                    chunk_start: _.cached_start,
                    chunk_end: _.cached_end,
                    local_index: abs_idx - _.cached_start,
                };
            }
        }
        const loc = try VectorStorage<A>.lookupChunkAt(_.storage, abs_idx);
        _.cached_chunk = loc.chunk;
        _.cached_start = loc.chunk_start;
        _.cached_end = loc.chunk_end;
        return loc;
    }

    /// Narrow this focus in-place to the sub-range `[start, end)` relative to the current view.
    pub fn narrow(*_, start: usize, end: usize): !void {
        if (start > end || end > _.len()) return ImError.InvalidRange;
        const new_start = _.view_start + start;
        const new_end = _.view_start + end;
        _.view_start = new_start;
        _.view_end = new_end;
    }

    /// Split this focus at `mid` into `(left, right)` views covering `[0, mid)` and `[mid, len)`.
    pub fn splitAt(mid: usize): !FocusSplitResult<A> {
        if (mid > _.len()) return ImError.IndexOutOfBounds;
        const split_abs = _.view_start + mid;
        return FocusSplitResult<A> {
            left: Focus<A> {
                storage: _.storage,
                view_start: _.view_start,
                view_end: split_abs,
                cached_chunk: _.cached_chunk,
                cached_start: _.cached_start,
                cached_end: _.cached_end,
            },
            right: Focus<A> {
                storage: _.storage,
                view_start: split_abs,
                view_end: _.view_end,
                cached_chunk: _.cached_chunk,
                cached_start: _.cached_start,
                cached_end: _.cached_end,
            },
        };
    }

    /// Return a double-ended iterator over elements in this focus.
    pub fn iter(): FocusIter<A> {
        return FocusIter<A> {
            focus: _,
            front: 0,
            back: _.len(),
        };
    }
}

/// Double-ended iterator over a `Focus<A>`.
pub struct FocusIter<A> {
    pub focus: Focus<A>,
    pub front: usize,
    pub back: usize,

    /// Return the next element pointer from the front.
    pub fn next(*_): (*const A)? {
        if (_.front >= _.back) return null;
        const ptr = _.focus.get(_.front);
        _.front += 1;
        return ptr;
    }

    /// Return the next element pointer from the back.
    pub fn nextBack(*_): (*const A)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return _.focus.get(_.back);
    }

    /// Return the remaining number of elements.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Return exact size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint.exact(_.len());
    }
}

/// Focused mutable view into a `Vector<A>` with O(1) cached-chunk access, copy-on-write
/// chunk resolution, in-place element update, swapping, and non-overlapping splitting
/// (used by `quicksort`).
///
/// Mirrors `im::vector::FocusMut<'a, A>`.
pub struct FocusMut<A> {
    pub storage: *VectorStorage<A>,
    pub view_start: usize,
    pub view_end: usize,
    pub cached_chunk: (*Chunk<A>)?,
    pub cached_start: usize,
    pub cached_end: usize,

    /// Construct a `FocusMut<A>` covering the entire `VectorStorage<A>`.
    pub static fn new(storage: *VectorStorage<A>): FocusMut<A> {
        return FocusMut<A> {
            storage: storage,
            view_start: 0,
            view_end: storage.total_len,
            cached_chunk: null,
            cached_start: 0,
            cached_end: 0,
        };
    }

    /// Construct a `FocusMut<A>` covering the sub-range `[start, end)`.
    pub static fn slice(storage: *VectorStorage<A>, start: usize, end: usize): !FocusMut<A> {
        if (start > end || end > storage.total_len) return ImError.InvalidRange;
        return FocusMut<A> {
            storage: storage,
            view_start: start,
            view_end: end,
            cached_chunk: null,
            cached_start: 0,
            cached_end: 0,
        };
    }

    /// Return the number of elements in this mutable focus.
    pub fn len(): usize {
        return _.view_end - _.view_start;
    }

    /// Return true if this mutable focus is empty.
    pub fn isEmpty(): bool {
        return _.view_start == _.view_end;
    }

    /// Get a read-only pointer to the element at `index` relative to this focus.
    pub fn get(*_, idx: usize): (*const A)? {
        if (idx >= _.len()) return null;
        const abs_idx = _.view_start + idx;
        if (chunk_ptr := _.cached_chunk) {
            if (abs_idx >= _.cached_start && abs_idx < _.cached_end) {
                const sl = chunk_ptr.asSlice();
                return &sl[abs_idx - _.cached_start];
            }
        }
        const loc = _.storage.lookupChunkMut(abs_idx) catch return null;
        _.cached_chunk = loc.chunk;
        _.cached_start = loc.chunk_start;
        _.cached_end = loc.chunk_end;
        const sl = loc.chunk.asSlice();
        return &sl[loc.local_index];
    }

    /// Get a mutable pointer to the element at `index` relative to this focus (copy-on-write).
    pub fn getMut(*_, idx: usize): !(*A)? {
        if (idx >= _.len()) return null;
        const abs_idx = _.view_start + idx;
        if (chunk_ptr := _.cached_chunk) {
            if (abs_idx >= _.cached_start && abs_idx < _.cached_end) {
                let sl = chunk_ptr.asMutSlice();
                return &sl[abs_idx - _.cached_start];
            }
        }
        const loc = try _.storage.lookupChunkMut(abs_idx);
        _.cached_chunk = loc.chunk;
        _.cached_start = loc.chunk_start;
        _.cached_end = loc.chunk_end;
        let sl = loc.chunk.asMutSlice();
        return &sl[loc.local_index];
    }

    /// Read the element value at `idx` relative to this focus.
    pub fn index(*_, idx: usize): !A {
        if (ptr := _.get(idx)) {
            return ptr.*;
        }
        return ImError.IndexOutOfBounds;
    }

    /// Replace the element at `idx` with `value`, returning the previous value.
    pub fn set(*_, idx: usize, value: A): !A {
        const ptr = (try _.getMut(idx)) ?? return ImError.IndexOutOfBounds;
        const prev = ptr.*;
        ptr.* = value;
        return prev;
    }

    /// Swap two elements at indices `a` and `b` relative to this focus.
    pub fn swap(*_, a: usize, b: usize): !void {
        if (a >= _.len() || b >= _.len()) return ImError.IndexOutOfBounds;
        if (a == b) return;
        const val_a = try _.index(a);
        const val_b = try _.index(b);
        * = try _.set(a, val_b);
        * = try _.set(b, val_a);
    }

    /// Narrow this mutable focus in-place to `[start, end)`.
    pub fn narrow(*_, start: usize, end: usize): !void {
        if (start > end || end > _.len()) return ImError.InvalidRange;
        _.view_end = _.view_start + end;
        _.view_start = _.view_start + start;
        _.cached_chunk = null;
    }

    /// Split this mutable focus at `mid` into `(left, right)` disjoint sub-views.
    pub fn splitAt(*_, mid: usize): !FocusMutSplitResult<A> {
        if (mid > _.len()) return ImError.IndexOutOfBounds;
        const split_abs = _.view_start + mid;
        return FocusMutSplitResult<A> {
            left: FocusMut<A> {
                storage: _.storage,
                view_start: _.view_start,
                view_end: split_abs,
                cached_chunk: null,
                cached_start: 0,
                cached_end: 0,
            },
            right: FocusMut<A> {
                storage: _.storage,
                view_start: split_abs,
                view_end: _.view_end,
                cached_chunk: null,
                cached_start: 0,
                cached_end: 0,
            },
        };
    }

    /// Convert this mutable focus into a read-only `Focus<A>`.
    pub fn unmut(): Focus<A> {
        return Focus<A> {
            storage: _.storage,
            view_start: _.view_start,
            view_end: _.view_end,
            cached_chunk: null,
            cached_start: 0,
            cached_end: 0,
        };
    }
}
