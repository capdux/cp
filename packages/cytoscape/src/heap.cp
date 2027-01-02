// Binary Min-Heap, Max-Heap, and Indexed Priority Queue (decrease-key / update-key)
// Ported from cytoscape/src/heap.mjs (heap.js integration used by Dijkstra, A*, Prim, Karger-Stein)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub struct HeapItem {
    pub id: usize,
    pub priority: f64,
    pub tieBreaker: usize = 0,
}

/// Binary min-heap of HeapItem ordered by (priority, tieBreaker).
pub struct BinaryMinHeap {
    pub nodes: ManagedVec<HeapItem> = ManagedVec<HeapItem>.init(std.heap.page_allocator),
    hasAlloc: bool = false,

    pub static fn init(): BinaryMinHeap {
        return BinaryMinHeap{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodes.deinit();
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.nodes.items.len;
    }

    pub fn isEmpty(): bool {
        return _.nodes.items.len == 0;
    }

    pub fn peek(): HeapItem? {
        if (_.nodes.items.len == 0) return null;
        return _.nodes.items[0];
    }

    pub static fn lessThan(a: HeapItem, b: HeapItem): bool {
        if (a.priority < b.priority) return true;
        if (a.priority > b.priority) return false;
        return a.tieBreaker < b.tieBreaker;
    }

    pub fn push(*_, allocator: std.mem.Allocator, item: HeapItem): !void {
        if (!_.hasAlloc) {
            _.nodes.alloc = allocator;
            _.hasAlloc = true;
        }
        try _.nodes.push(item);
        _.siftDown(0, _.nodes.items.len - 1);
    }

    pub fn pop(*_): HeapItem? {
        if (_.nodes.items.len == 0) return null;
        const last = _.nodes.pop() orelse return null;
        if (_.nodes.items.len == 0) return last;
        const top = _.nodes.items[0];
        _.nodes.items[0] = last;
        _.siftUp(0);
        return top;
    }

    /// Replace the root item with a new item and return the previous root.
    pub fn replace(*_, item: HeapItem): HeapItem? {
        if (_.nodes.items.len == 0) return null;
        const top = _.nodes.items[0];
        _.nodes.items[0] = item;
        _.siftUp(0);
        return top;
    }

    /// Push then pop in one sift operation (returns the smallest item).
    pub fn pushPop(*_, item: HeapItem): HeapItem {
        if (_.nodes.items.len > 0 && BinaryMinHeap.lessThan(_.nodes.items[0], item)) {
            const top = _.nodes.items[0];
            _.nodes.items[0] = item;
            _.siftUp(0);
            return top;
        }
        return item;
    }

    /// Re-establish heap invariant from scratch (Floyd's O(n) heapify).
    pub fn heapify(*_) {
        const n = _.nodes.items.len;
        if (n <= 1) return;
        let i = n / 2;
        while (i > 0) {
            i -= 1;
            _.siftUp(i);
        }
    }

    /// Update the priority of an existing item by id and restore heap order.
    pub fn updatePriority(*_, id: usize, newPriority: f64): bool {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i].id == id) {
                _.nodes.items[i].priority = newPriority;
                _.siftDown(0, i);
                _.siftUp(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn siftDown(*_, startPos: usize, posIn: usize) {
        let pos = posIn;
        const newItem = _.nodes.items[pos];
        while (pos > startPos) {
            const parentPos = (pos - 1) >> 1;
            const parent = _.nodes.items[parentPos];
            if (BinaryMinHeap.lessThan(newItem, parent)) {
                _.nodes.items[pos] = parent;
                pos = parentPos;
            } else {
                break;
            }
        }
        _.nodes.items[pos] = newItem;
    }

    pub fn siftUp(*_, posIn: usize) {
        let pos = posIn;
        const endPos = _.nodes.items.len;
        const startPos = pos;
        const newItem = _.nodes.items[pos];
        let childPos = 2 * pos + 1;
        while (childPos < endPos) {
            const rightPos = childPos + 1;
            if (rightPos < endPos && !BinaryMinHeap.lessThan(_.nodes.items[childPos], _.nodes.items[rightPos])) {
                childPos = rightPos;
            }
            _.nodes.items[pos] = _.nodes.items[childPos];
            pos = childPos;
            childPos = 2 * pos + 1;
        }
        _.nodes.items[pos] = newItem;
        _.siftDown(startPos, pos);
    }
}

/// Binary max-heap of HeapItem ordered by highest priority first.
pub struct BinaryMaxHeap {
    pub nodes: ManagedVec<HeapItem> = ManagedVec<HeapItem>.init(std.heap.page_allocator),
    hasAlloc: bool = false,

    pub static fn init(): BinaryMaxHeap {
        return BinaryMaxHeap{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.nodes.deinit();
    }

    pub fn len(): usize {
        return _.nodes.items.len;
    }

    pub fn isEmpty(): bool {
        return _.nodes.items.len == 0;
    }

    pub fn peek(): HeapItem? {
        if (_.nodes.items.len == 0) return null;
        return _.nodes.items[0];
    }

    pub static fn greaterThan(a: HeapItem, b: HeapItem): bool {
        if (a.priority > b.priority) return true;
        if (a.priority < b.priority) return false;
        return a.tieBreaker < b.tieBreaker;
    }

    pub fn push(*_, allocator: std.mem.Allocator, item: HeapItem): !void {
        if (!_.hasAlloc) {
            _.nodes.alloc = allocator;
            _.hasAlloc = true;
        }
        try _.nodes.push(item);
        let pos = _.nodes.items.len - 1;
        while (pos > 0) {
            const parent = (pos - 1) >> 1;
            if (BinaryMaxHeap.greaterThan(_.nodes.items[pos], _.nodes.items[parent])) {
                const tmp = _.nodes.items[pos];
                _.nodes.items[pos] = _.nodes.items[parent];
                _.nodes.items[parent] = tmp;
                pos = parent;
            } else {
                break;
            }
        }
    }

    pub fn pop(*_): HeapItem? {
        if (_.nodes.items.len == 0) return null;
        const last = _.nodes.pop() orelse return null;
        if (_.nodes.items.len == 0) return last;
        const top = _.nodes.items[0];
        _.nodes.items[0] = last;
        let pos: usize = 0;
        const n = _.nodes.items.len;
        while (true) {
            const left = 2 * pos + 1;
            const right = left + 1;
            let best = pos;
            if (left < n && BinaryMaxHeap.greaterThan(_.nodes.items[left], _.nodes.items[best])) {
                best = left;
            }
            if (right < n && BinaryMaxHeap.greaterThan(_.nodes.items[right], _.nodes.items[best])) {
                best = right;
            }
            if (best == pos) break;
            const tmp = _.nodes.items[pos];
            _.nodes.items[pos] = _.nodes.items[best];
            _.nodes.items[best] = tmp;
            pos = best;
        }
        return top;
    }
}

/// O(log N) Indexed Min-Heap supporting O(1) membership check and O(log N) decreaseKey / updateKey.
/// Directly powers Dijkstra, A*, Prim MST, and Hierarchical Clustering.
pub const INVALID_HEAP_POS: usize = std.math.maxInt(usize);

pub struct IndexedMinHeap {
    pub heap: []usize,
    pub pos: []usize,
    pub keys: []f64,
    pub size: usize,
    pub capacity: usize,

    pub static fn init(allocator: std.mem.Allocator, capacity: usize): !IndexedMinHeap {
        const heap = try unsafe { allocator.alloc(usize, capacity) };
        errdefer { unsafe { allocator.free(heap); } }
        const pos = try unsafe { allocator.alloc(usize, capacity) };
        errdefer { unsafe { allocator.free(pos); } }
        const keys = try unsafe { allocator.alloc(f64, capacity) };
        @memset(pos, INVALID_HEAP_POS);
        @memset(keys, std.math.inf(f64));
        return IndexedMinHeap{
            heap: heap,
            pos: pos,
            keys: keys,
            size: 0,
            capacity: capacity,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.heap); }
        unsafe { allocator.free(_.pos); }
        unsafe { allocator.free(_.keys); }
    }

    pub fn isEmpty(): bool {
        return _.size == 0;
    }

    pub fn len(): usize {
        return _.size;
    }

    pub fn contains(id: usize): bool {
        if (id >= _.capacity) return false;
        return _.pos[id] != INVALID_HEAP_POS;
    }

    pub fn keyOf(id: usize): f64 {
        if (id >= _.capacity) return std.math.inf(f64);
        return _.keys[id];
    }

    pub fn peekId(): usize? {
        if (_.size == 0) return null;
        return _.heap[0];
    }

    pub fn swapAt(*_, i: usize, j: usize) {
        const idI = _.heap[i];
        const idJ = _.heap[j];
        _.heap[i] = idJ;
        _.heap[j] = idI;
        _.pos[idJ] = i;
        _.pos[idI] = j;
    }

    pub fn siftUp(*_, idxIn: usize) {
        let idx = idxIn;
        while (idx > 0) {
            const parent = (idx - 1) >> 1;
            if (_.keys[_.heap[idx]] < _.keys[_.heap[parent]]) {
                _.swapAt(idx, parent);
                idx = parent;
            } else {
                break;
            }
        }
    }

    pub fn siftDown(*_, idxIn: usize) {
        let idx = idxIn;
        while (true) {
            const left = 2 * idx + 1;
            const right = left + 1;
            let smallest = idx;
            if (left < _.size && _.keys[_.heap[left]] < _.keys[_.heap[smallest]]) {
                smallest = left;
            }
            if (right < _.size && _.keys[_.heap[right]] < _.keys[_.heap[smallest]]) {
                smallest = right;
            }
            if (smallest == idx) break;
            _.swapAt(idx, smallest);
            idx = smallest;
        }
    }

    pub fn pushOrUpdate(*_, id: usize, key: f64) {
        if (id >= _.capacity) return;
        if (_.pos[id] == INVALID_HEAP_POS) {
            const p = _.size;
            _.heap[p] = id;
            _.pos[id] = p;
            _.keys[id] = key;
            _.size += 1;
            _.siftUp(p);
        } else {
            const oldKey = _.keys[id];
            _.keys[id] = key;
            if (key < oldKey) {
                _.siftUp(_.pos[id]);
            } else if (key > oldKey) {
                _.siftDown(_.pos[id]);
            }
        }
    }

    pub fn decreaseKey(*_, id: usize, newKey: f64) {
        if (id >= _.capacity) return;
        if (_.pos[id] == INVALID_HEAP_POS) {
            _.pushOrUpdate(id, newKey);
            return;
        }
        if (newKey < _.keys[id]) {
            _.keys[id] = newKey;
            _.siftUp(_.pos[id]);
        }
    }

    pub fn pop(*_): HeapItem? {
        if (_.size == 0) return null;
        const minId = _.heap[0];
        const minKey = _.keys[minId];
        _.size -= 1;
        if (_.size > 0) {
            const lastId = _.heap[_.size];
            _.heap[0] = lastId;
            _.pos[lastId] = 0;
            _.pos[minId] = INVALID_HEAP_POS;
            _.siftDown(0);
        } else {
            _.pos[minId] = INVALID_HEAP_POS;
        }
        return HeapItem{ id: minId, priority: minKey };
    }

    pub fn remove(*_, id: usize): bool {
        if (id >= _.capacity) return false;
        const p = _.pos[id];
        if (p == INVALID_HEAP_POS) return false;
        _.size -= 1;
        if (p == _.size) {
            _.pos[id] = INVALID_HEAP_POS;
            return true;
        }
        const lastId = _.heap[_.size];
        _.heap[p] = lastId;
        _.pos[lastId] = p;
        _.pos[id] = INVALID_HEAP_POS;
        _.siftUp(p);
        _.siftDown(p);
        return true;
    }
}
