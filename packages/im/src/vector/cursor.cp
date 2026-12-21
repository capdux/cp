// packages/im/src/vector/cursor.cp
// Bidirectional navigable cursors (`VectorCursor<A>`, `VectorCursorMut<A>`) and
// batch/versioned helpers (`VectorBuilder<A>`, `VectorHistory<A>`) for `im::Vector<A>`.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { RangeBounds } from "sized-chunks";
import { ImError } from "../config.cp";
import { Vector } from "./mod.cp";
import { Focus, FocusMut } from "./focus.cp";

/// Bidirectional read-only cursor over a `Vector<A>` with O(1) cached-chunk access
/// via `Focus<A>`. Supports random seeking, forward/backward stepping, and peeking.
pub struct VectorCursor<A> {
    pub focus: Focus<A>,
    pub pos: usize,

    /// Create a cursor positioned at the start (`pos = 0`) of `vec`.
    pub static fn atStart(vec: *Vector<A>): VectorCursor<A> {
        return VectorCursor<A> {
            focus: vec.focus(),
            pos: 0,
        };
    }

    /// Create a cursor positioned at the last element (or 0 if empty).
    pub static fn atEnd(vec: *Vector<A>): VectorCursor<A> {
        const n = vec.len();
        return VectorCursor<A> {
            focus: vec.focus(),
            pos: if (n == 0) 0 else (n - 1),
        };
    }

    /// Create a cursor positioned at `index` (clamped to `vec.len()`).
    pub static fn atIndex(vec: *Vector<A>, index: usize): VectorCursor<A> {
        const n = vec.len();
        return VectorCursor<A> {
            focus: vec.focus(),
            pos: if (index > n) n else index,
        };
    }

    /// Return the current cursor index.
    pub fn position(): usize {
        return _.pos;
    }

    /// Return the total length of the underlying vector.
    pub fn len(): usize {
        return _.focus.len();
    }

    /// Return true if the cursor points to a valid element (`pos < len`).
    pub fn isValid(): bool {
        return _.pos < _.focus.len();
    }

    /// Return the number of elements strictly before `pos`.
    pub fn remainingBefore(): usize {
        return _.pos;
    }

    /// Return the number of elements at or after `pos`.
    pub fn remainingAfter(): usize {
        const n = _.focus.len();
        return if (_.pos >= n) 0 else (n - _.pos);
    }

    /// Peek at the element at the current cursor position, or `null` if at end.
    pub fn peek(*_): (*const A)? {
        if (_.pos >= _.focus.len()) return null;
        return _.focus.get(_.pos);
    }

    /// Peek at the element immediately before the current position, or `null` if at 0.
    pub fn peekPrev(*_): (*const A)? {
        if (_.pos == 0 || _.focus.len() == 0) return null;
        return _.focus.get(_.pos - 1);
    }

    /// Peek at the element immediately after the current position, or `null` if none.
    pub fn peekNext(*_): (*const A)? {
        if (_.pos + 1 >= _.focus.len()) return null;
        return _.focus.get(_.pos + 1);
    }

    /// Advance the cursor forward by 1 and return the element that was at `pos`.
    pub fn moveNext(*_): (*const A)? {
        if (_.pos >= _.focus.len()) return null;
        const ptr = _.focus.get(_.pos);
        _.pos += 1;
        return ptr;
    }

    /// Move the cursor backward by 1 and return the element at the new position.
    pub fn movePrev(*_): (*const A)? {
        if (_.pos == 0) return null;
        _.pos -= 1;
        return _.focus.get(_.pos);
    }

    /// Seek directly to `index` (returns `ImError.IndexOutOfBounds` if `index > len`).
    pub fn seekTo(*_, index: usize): !void {
        if (index > _.focus.len()) return ImError.IndexOutOfBounds;
        _.pos = index;
    }

    /// Advance forward by `delta`, clamped to `len`.
    pub fn advanceBy(*_, delta: usize) {
        const n = _.focus.len();
        if (_.pos + delta > n) {
            _.pos = n;
        } else {
            _.pos += delta;
        }
    }

    /// Rewind backward by `delta`, clamped to `0`.
    pub fn rewindBy(*_, delta: usize) {
        if (delta >= _.pos) {
            _.pos = 0;
        } else {
            _.pos -= delta;
        }
    }
}

/// Mutable bidirectional cursor over a `Vector<A>` supporting in-place insertion,
/// removal, replacement, and splitting at the cursor position.
pub struct VectorCursorMut<A> {
    pub vec: *Vector<A>,
    pub pos: usize,

    pub static fn atStart(vec: *Vector<A>): VectorCursorMut<A> {
        return VectorCursorMut<A> {
            vec: vec,
            pos: 0,
        };
    }

    pub static fn atEnd(vec: *Vector<A>): VectorCursorMut<A> {
        return VectorCursorMut<A> {
            vec: vec,
            pos: vec.len(),
        };
    }

    pub static fn atIndex(vec: *Vector<A>, index: usize): VectorCursorMut<A> {
        const n = vec.len();
        return VectorCursorMut<A> {
            vec: vec,
            pos: if (index > n) n else index,
        };
    }

    pub fn position(): usize {
        return _.pos;
    }

    pub fn len(): usize {
        return _.vec.len();
    }

    pub fn isValid(): bool {
        return _.pos < _.vec.len();
    }

    pub fn peek(*_): (*const A)? {
        return _.vec.get(_.pos);
    }

    pub fn peekMut(*_): !(*A)? {
        return _.vec.getMut(_.pos);
    }

    /// Replace the element at the current position, returning the old value.
    pub fn replaceCurrent(*_, value: A): !A {
        if (_.pos >= _.vec.len()) return ImError.IndexOutOfBounds;
        return _.vec.set(_.pos, value);
    }

    /// Insert `value` immediately before the cursor and advance `pos` by 1 so the
    /// cursor continues pointing to the same element.
    pub fn insertBefore(*_, value: A): !void {
        try _.vec.insert(_.pos, value);
        _.pos += 1;
    }

    /// Insert `value` at the cursor position, keeping `pos` at the newly inserted item.
    pub fn insertHere(*_, value: A): !void {
        try _.vec.insert(_.pos, value);
    }

    /// Remove and return the element at the current cursor position.
    pub fn removeCurrent(*_): !A {
        if (_.pos >= _.vec.len()) return ImError.IndexOutOfBounds;
        return _.vec.remove(_.pos);
    }

    /// Split the underlying vector at the current cursor position, returning `[pos, len)`.
    pub fn splitHere(*_): !Vector<A> {
        return _.vec.splitOff(_.pos);
    }

    /// Advance the cursor by 1 (clamped to `len`).
    pub fn stepForward(*_): bool {
        if (_.pos >= _.vec.len()) return false;
        _.pos += 1;
        return true;
    }

    /// Move the cursor back by 1 (clamped to `0`).
    pub fn stepBackward(*_): bool {
        if (_.pos == 0) return false;
        _.pos -= 1;
        return true;
    }
}

/// Fluent batch builder for constructing a `Vector<A>`.
pub struct VectorBuilder<A> {
    pub vec: Vector<A>,

    pub static fn new(): VectorBuilder<A> {
        return VectorBuilder<A> {
            vec: Vector<A>.new(),
        };
    }

    pub static fn withAllocator(allocator: std.mem.Allocator): VectorBuilder<A> {
        return VectorBuilder<A> {
            vec: Vector<A>.withAllocator(allocator),
        };
    }

    pub fn len(): usize {
        return _.vec.len();
    }

    pub fn isEmpty(): bool {
        return _.vec.isEmpty();
    }

    pub fn push(*_, value: A): !void {
        try _.vec.pushBack(value);
    }

    pub fn pushFront(*_, value: A): !void {
        try _.vec.pushFront(value);
    }

    pub fn pushSlice(*_, items: []const A): !void {
        let i: usize = 0;
        while (i < items.len) {
            try _.vec.pushBack(items[i]);
            i += 1;
        }
    }

    pub fn pushRepeat(*_, value: A, count: usize): !void {
        let i: usize = 0;
        while (i < count) {
            try _.vec.pushBack(value);
            i += 1;
        }
    }

    /// Finalize and return the built `Vector<A>`, resetting the builder to empty.
    pub fn build(*_): Vector<A> {
        const out = _.vec;
        _.vec = Vector<A>.withAllocator(out.storage.allocator);
        return out;
    }

    pub fn deinit(*_) {
        _.vec.deinit();
    }
}

/// O(1) persistent version history (undo/redo stack) over `Vector<A>` snapshots.
/// Exploits structural sharing so each committed snapshot costs O(1) memory overhead.
pub struct VectorHistory<A> {
    pub versions: std.ArrayListUnmanaged(Vector<A>),
    pub cursor: usize,
    pub allocator: std.mem.Allocator,

    /// Initialize history with an initial `Vector<A>` snapshot (version 0).
    pub static fn new(allocator: std.mem.Allocator, initial: Vector<A>): !VectorHistory<A> {
        let list = ManagedVec<Vector<A>>.init(allocator);
        list.push(initial) catch return ImError.OutOfMemory;
        return VectorHistory<A> {
            versions: list,
            cursor: 0,
            allocator: allocator,
        };
    }

    /// Return the current snapshot pointer.
    pub fn current(*_): *Vector<A> {
        return &_.versions.items[_.cursor];
    }

    /// Return the current version index (0-based).
    pub fn version(): usize {
        return _.cursor;
    }

    /// Return the total number of retained versions.
    pub fn versionCount(): usize {
        return _.versions.items.len;
    }

    /// Commit a new `Vector<A>` snapshot, discarding any redo branch after `cursor`.
    pub fn commit(*_, snapshot: Vector<A>): !void {
        while (_.versions.items.len > _.cursor + 1) {
            if (popped := _.versions.pop()) {
                let mut_v = popped;
                mut_v.deinit();
            }
        }
        _.versions.append(_.allocator, snapshot) catch return ImError.OutOfMemory;
        _.cursor = _.versions.items.len - 1;
    }

    /// Step backward one version (undo). Returns true if undo succeeded.
    pub fn undo(*_): bool {
        if (_.cursor == 0) return false;
        _.cursor -= 1;
        return true;
    }

    /// Step forward one version (redo). Returns true if redo succeeded.
    pub fn redo(*_): bool {
        if (_.cursor + 1 >= _.versions.items.len) return false;
        _.cursor += 1;
        return true;
    }

    /// Release all retained snapshots.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.versions.items.len) {
            _.versions.items[i].deinit();
            i += 1;
        }
        _.versions.deinit(_.allocator);
    }
}
