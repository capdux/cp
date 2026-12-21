// Fixed-capacity doubly-linked list backed by an arena vector (mirrors `src/list.rs`).

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Sentinel index representing an absent node link (`usize::MAX`).
pub const SENTINEL: usize = std.math.maxInt(usize);

/// Size hint returned by iterators `(lower, upper)`.
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,
}

/// Pair of `(index, *const T)` yielded by `FixedSizeListIter`.
pub struct IdxDataRef<T> {
    pub idx: usize,
    pub data: *const T,
}

/// Pair of `(index, *T)` yielded by `FixedSizeListIterMut` and `pushFront`/`pushBack`.
pub struct IdxDataMut<T> {
    pub idx: usize,
    pub data: *T,
}

/// Internal doubly-linked list node stored in `FixedSizeList.nodes`.
pub struct FixedSizeListNode<T> {
    pub prev: usize,
    pub next: usize,
    pub data: T,
}

/// A fixed-capacity intrusive-index doubly-linked list with O(1) push, remove, and move-to-front.
pub struct FixedSizeList<T> {
    pub alloc: std.mem.Allocator,
    pub capacity_val: usize,
    pub nodes: std.ArrayList(FixedSizeListNode<T>?),
    /// Unordered stack of free indices in `nodes` for O(1) slot allocation.
    pub free: std.ArrayList(usize),
    pub front_val: usize,
    pub back_val: usize,

    /// Creates an empty `FixedSizeList` with the given maximum `cap`.
    pub static fn new(alloc: std.mem.Allocator, cap: usize): FixedSizeList<T> {
        return FixedSizeList<T> {
            alloc: alloc,
            capacity_val: cap,
            nodes: .empty,
            free: .empty,
            front_val: SENTINEL,
            back_val: SENTINEL,
        };
    }

    /// Creates an empty `FixedSizeList` with capacity `cap` and pre-allocated storage for `res` nodes.
    pub static fn withMemory(alloc: std.mem.Allocator, cap: usize, res: usize): FixedSizeList<T>! {
        const clamped = if (res > cap) cap else res;
        let nodes_list = ManagedVec<FixedSizeListNode<T>?>.init(alloc);
        if (clamped > 0) {
            try nodes_list.reserve(clamped);
        }
        return FixedSizeList<T> {
            alloc: alloc,
            capacity_val: cap,
            nodes: nodes_list,
            free: .empty,
            front_val: SENTINEL,
            back_val: SENTINEL,
        };
    }

    /// Releases all memory owned by this list.
    pub fn deinit(*_) {
        _.nodes.deinit(_.alloc);
        _.free.deinit(_.alloc);
    }

    /// Returns the maximum capacity of the list.
    pub fn capacity(): usize {
        return _.capacity_val;
    }

    /// Returns the number of live elements currently in the list.
    pub fn len(): usize {
        return _.nodes.items.len - _.free.items.len;
    }

    /// Returns true if the list contains no elements.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns true if the list has reached its maximum capacity.
    pub fn isFull(): bool {
        return _.len() == _.capacity_val;
    }

    /// Removes all elements from the list without deallocating backing buffers.
    pub fn clear(*_) {
        _.nodes.items.len = 0;
        _.free.items.len = 0;
        _.front_val = SENTINEL;
        _.back_val = SENTINEL;
    }

    /// Allocates the next available slot index, or returns `null` if the list is full.
    fn nextSlot(*_): (usize?)! {
        if (_.isFull()) {
            return null;
        }
        if (_.free.items.len == 0) {
            const idx = _.nodes.items.len;
            try _.nodes.append(_.alloc, null);
            return idx;
        }
        const last = _.free.items.len - 1;
        const idx = _.free.items[last];
        _.free.items.len = last;
        return idx;
    }

    /// Returns a const pointer to the node at `idx`, or `null` if out of bounds or vacant.
    fn nodeRef(idx: usize): (*const FixedSizeListNode<T>)? {
        if (idx >= _.nodes.items.len) {
            return null;
        }
        if (_.nodes.items[idx] != null) {
            return &_.nodes.items[idx].?;
        }
        return null;
    }

    /// Returns a const pointer to the data at `idx`, or `null` if vacant.
    pub fn get(idx: usize): (*const T)? {
        if (node := _.nodeRef(idx)) {
            return &node.data;
        }
        return null;
    }

    /// Returns a mutable pointer to the node at `idx`, or `null` if out of bounds or vacant.
    fn nodeMut(*_, idx: usize): (*FixedSizeListNode<T>)? {
        if (idx >= _.nodes.items.len) {
            return null;
        }
        if (_.nodes.items[idx] != null) {
            return &_.nodes.items[idx].?;
        }
        return null;
    }

    /// Returns a mutable pointer to the data at `idx`, or `null` if vacant.
    pub fn getMut(*_, idx: usize): (*T)? {
        if (node := _.nodeMut(idx)) {
            return &node.data;
        }
        return null;
    }

    /// Returns a const pointer to the front (most recently used) element, or `null` if empty.
    pub fn front(): (*const T)? {
        return _.get(_.front_val);
    }

    /// Returns a mutable pointer to the front element, or `null` if empty.
    pub fn frontMut(*_): (*T)? {
        return _.getMut(_.front_val);
    }

    /// Returns the index of the front element, or `SENTINEL` if empty.
    pub fn frontIdx(): usize {
        return _.front_val;
    }

    /// Returns the index of the back element, or `SENTINEL` if empty.
    pub fn backIdx(): usize {
        return _.back_val;
    }

    /// Returns a const pointer to the back (least recently used) element, or `null` if empty.
    pub fn back(): (*const T)? {
        return _.get(_.back_val);
    }

    /// Returns a mutable pointer to the back element, or `null` if empty.
    pub fn backMut(*_): (*T)? {
        return _.getMut(_.back_val);
    }

    /// Inserts `data` at the front of the list, returning `(idx, *data)` or `null` if full.
    pub fn pushFront(*_, data: T): (IdxDataMut<T>?)! {
        const maybe_idx = try _.nextSlot();
        const idx = maybe_idx ?? return null;
        if (front_node := _.nodeMut(_.front_val)) {
            front_node.prev = idx;
        }
        if (_.nodeRef(_.back_val) == null) {
            _.back_val = idx;
        }
        _.nodes.items[idx] = FixedSizeListNode<T> {
            prev: SENTINEL,
            next: _.front_val,
            data: data,
        };
        _.front_val = idx;
        return IdxDataMut<T> {
            idx: idx,
            data: &_.nodes.items[idx].?.data,
        };
    }

    /// Inserts `data` at the back of the list, returning `(idx, *data)` or `null` if full.
    pub fn pushBack(*_, data: T): (IdxDataMut<T>?)! {
        const maybe_idx = try _.nextSlot();
        const idx = maybe_idx ?? return null;
        if (back_node := _.nodeMut(_.back_val)) {
            back_node.next = idx;
        }
        if (_.nodeRef(_.front_val) == null) {
            _.front_val = idx;
        }
        _.nodes.items[idx] = FixedSizeListNode<T> {
            prev: _.back_val,
            next: SENTINEL,
            data: data,
        };
        _.back_val = idx;
        return IdxDataMut<T> {
            idx: idx,
            data: &_.nodes.items[idx].?.data,
        };
    }

    /// Removes and returns the front element, or `null` if empty.
    pub fn popFront(*_): T? {
        return _.remove(_.front_val);
    }

    /// Removes and returns the back element, or `null` if empty.
    pub fn popBack(*_): T? {
        return _.remove(_.back_val);
    }

    /// Removes and returns the element at `idx`, or `null` if `idx` is invalid or vacant.
    pub fn remove(*_, idx: usize): T? {
        if (idx >= _.nodes.items.len) {
            return null;
        }
        const maybe_node = _.nodes.items[idx];
        const node = maybe_node ?? return null;
        _.nodes.items[idx] = null;

        if (prev_node := _.nodeMut(node.prev)) {
            prev_node.next = node.next;
        } else {
            _.front_val = node.next;
        }
        if (next_node := _.nodeMut(node.next)) {
            next_node.prev = node.prev;
        } else {
            _.back_val = node.prev;
        }
        _.free.append(_.alloc, idx) catch {};
        return node.data;
    }

    /// Moves the live element at `idx` to the front of the list in O(1) time.
    pub fn moveFront(*_, idx: usize): (*T)? {
        if (idx >= _.nodes.items.len) {
            return null;
        }
        const maybe_node = _.nodes.items[idx];
        const node = maybe_node ?? return null;
        if (idx == _.front_val) {
            return &_.nodes.items[idx].?.data;
        }
        _.nodes.items[idx] = null;

        if (prev_node := _.nodeMut(node.prev)) {
            prev_node.next = node.next;
        } else {
            _.front_val = node.next;
        }
        if (next_node := _.nodeMut(node.next)) {
            next_node.prev = node.prev;
        } else {
            _.back_val = node.prev;
        }

        if (front_node := _.nodeMut(_.front_val)) {
            front_node.prev = idx;
        }
        if (_.nodeRef(_.back_val) == null) {
            _.back_val = idx;
        }

        _.nodes.items[idx] = FixedSizeListNode<T> {
            prev: SENTINEL,
            next: _.front_val,
            data: node.data,
        };
        _.front_val = idx;
        return &_.nodes.items[idx].?.data;
    }

    /// Compacts all live nodes into contiguous indices `0..len()` in front-to-back order.
    pub fn reorder(*_) {
        if (_.isEmpty()) {
            return;
        }

        const total_len = _.len();
        let current: usize = 0;
        while (current < total_len) {
            const front_i = _.front_val;
            const front_data = _.popFront().?;
            if (front_i != current) {
                if (current_node := _.nodes.items[current]) {
                    _.nodes.items[current] = null;
                    if (prev_node := _.nodeMut(current_node.prev)) {
                        prev_node.next = front_i;
                    } else {
                        _.front_val = front_i;
                    }
                    if (next_node := _.nodeMut(current_node.next)) {
                        next_node.prev = front_i;
                    } else {
                        _.back_val = front_i;
                    }
                    _.nodes.items[front_i] = current_node;
                }
            }
            _.nodes.items[current] = FixedSizeListNode<T> {
                prev: current -% 1,
                next: current + 1,
                data: front_data,
            };
            current += 1;
        }
        _.front_val = 0;
        _.nodes.items[total_len - 1].?.next = SENTINEL;
        _.back_val = total_len - 1;
        _.free.items.len = 0;
        let i = _.nodes.items.len;
        while (i > total_len) {
            i -= 1;
            _.free.append(_.alloc, i) catch {};
        }
    }

    /// Resizes the list capacity. Caller must ensure `len() <= new_cap` before shrinking.
    pub fn resize(*_, new_cap: usize) {
        const cur_len = _.len();
        const cur_cap = _.capacity_val;
        if (new_cap < cur_cap) {
            _.reorder();
            if (_.nodes.items.len > new_cap) {
                _.nodes.items.len = new_cap;
            }
            _.free.items.len = 0;
            let idx = cur_len;
            while (idx < _.nodes.items.len) {
                _.free.append(_.alloc, idx) catch {};
                idx += 1;
            }
            _.capacity_val = new_cap;
        } else if (new_cap > cur_cap) {
            _.capacity_val = new_cap;
        }
    }

    /// Retains only elements for which `pred(ctx, idx, &data)` returns `true`.
    pub fn retain(*_, comptime Ctx: type, ctx: Ctx, pred: fn (Ctx, usize, *const T): bool) {
        let cur = _.front_val;
        while (cur != SENTINEL) {
            const node = _.nodeRef(cur).?;
            const next_idx = node.next;
            if (!pred(ctx, cur, &node.data)) {
                * = _.remove(cur);
            }
            cur = next_idx;
        }
    }

    /// Retains only elements for which `pred(ctx, idx, &mut data)` returns `true`.
    pub fn retainMut(*_, comptime Ctx: type, ctx: Ctx, pred: fn (Ctx, usize, *T): bool) {
        let cur = _.front_val;
        while (cur != SENTINEL) {
            const node = _.nodeMut(cur).?;
            const next_idx = node.next;
            if (!pred(ctx, cur, &node.data)) {
                * = _.remove(cur);
            }
            cur = next_idx;
        }
    }

    /// Returns a double-ended iterator over `(idx, *const T)` from front to back.
    pub fn iter(*_): FixedSizeListIter<T> {
        return FixedSizeListIter<T> {
            list: _,
            front_cur: _.front_val,
            back_cur: _.back_val,
            remaining: _.len(),
        };
    }

    /// Returns a mutable double-ended iterator over `(idx, *T)` from front to back.
    pub fn iterMut(*_): FixedSizeListIterMut<T> {
        return FixedSizeListIterMut<T> {
            list: _,
            front_cur: _.front_val,
            back_cur: _.back_val,
            remaining: _.len(),
        };
    }
}

/// Immutable double-ended iterator over `FixedSizeList<T>`.
pub struct FixedSizeListIter<T> {
    pub list: *const FixedSizeList<T>,
    pub front_cur: usize,
    pub back_cur: usize,
    pub remaining: usize,

    /// Advances from the front and returns the next `(idx, *const T)` or `null`.
    pub fn next(*_): IdxDataRef<T>? {
        if (_.remaining == 0) {
            return null;
        }
        const cur = _.front_cur;
        const node = _.list.nodeRef(cur).?;
        _.front_cur = node.next;
        _.remaining -= 1;
        return IdxDataRef<T> { idx: cur, data: &node.data };
    }

    /// Advances from the back and returns the next `(idx, *const T)` or `null`.
    pub fn nextBack(*_): IdxDataRef<T>? {
        if (_.remaining == 0) {
            return null;
        }
        const cur = _.back_cur;
        const node = _.list.nodeRef(cur).?;
        _.back_cur = node.prev;
        _.remaining -= 1;
        return IdxDataRef<T> { idx: cur, data: &node.data };
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        return _.remaining;
    }

    /// Returns the `(lower, upper)` size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint { lower: _.remaining, upper: _.remaining };
    }

    /// Clones this iterator at its current position.
    pub fn clone(): FixedSizeListIter<T> {
        return FixedSizeListIter<T> {
            list: _.list,
            front_cur: _.front_cur,
            back_cur: _.back_cur,
            remaining: _.remaining,
        };
    }
}

/// Mutable double-ended iterator over `FixedSizeList<T>`.
pub struct FixedSizeListIterMut<T> {
    pub list: *FixedSizeList<T>,
    pub front_cur: usize,
    pub back_cur: usize,
    pub remaining: usize,

    /// Advances from the front and returns the next `(idx, *T)` or `null`.
    pub fn next(*_): IdxDataMut<T>? {
        if (_.remaining == 0) {
            return null;
        }
        const cur = _.front_cur;
        const node = _.list.nodeMut(cur).?;
        _.front_cur = node.next;
        _.remaining -= 1;
        return IdxDataMut<T> { idx: cur, data: &node.data };
    }

    /// Advances from the back and returns the next `(idx, *T)` or `null`.
    pub fn nextBack(*_): IdxDataMut<T>? {
        if (_.remaining == 0) {
            return null;
        }
        const cur = _.back_cur;
        const node = _.list.nodeMut(cur).?;
        _.back_cur = node.prev;
        _.remaining -= 1;
        return IdxDataMut<T> { idx: cur, data: &node.data };
    }

    /// Returns the exact remaining length.
    pub fn len(): usize {
        return _.remaining;
    }

    /// Returns the `(lower, upper)` size hint.
    pub fn sizeHint(): SizeHint {
        return SizeHint { lower: _.remaining, upper: _.remaining };
    }
}
