// packages/layout-base/src/collections.cp
// RandomSeed, UniqueIDGeneretor, Emitter, LinkedList, LayoutHashMap, LayoutHashSet, Quicksort
// Faithful port of util/RandomSeed.js, UniqueIDGeneretor.js, Emitter.js,
// LinkedList.js, LayoutHashMap.js, LayoutHashSet.js, Quicksort.js

const std = @import("std");
import { LayoutError } from "./constants.cp";

// =============================================================================
// RandomSeed (deterministic sin-based PRNG matching util/RandomSeed.js)
// =============================================================================

pub let g_random_seed: f64 = 1.0;
pub let g_random_x: f64 = 0.0;

pub struct RandomSeed {
    pub static fn nextDouble(): f64 {
        const s = g_random_seed;
        g_random_seed = s + 1.0;
        g_random_x = std.math.sin(s) * 10000.0;
        return g_random_x - @floor(g_random_x);
    }

    pub static fn reset(seed_val: f64) {
        g_random_seed = seed_val;
        g_random_x = 0.0;
    }

    pub static fn getSeed(): f64 {
        return g_random_seed;
    }

    pub static fn setSeed(seed_val: f64) {
        g_random_seed = seed_val;
    }
}

/// Instance-based deterministic PRNG with identical algorithm to RandomSeed
pub struct SeededRandom {
    pub seed: f64 = 1.0,
    pub x: f64 = 0.0,

    pub static fn init(seed_val: f64): SeededRandom {
        return SeededRandom{ seed: seed_val, x: 0.0 };
    }

    pub fn nextDouble(*_): f64 {
        const s = _.seed;
        _.seed = s + 1.0;
        _.x = std.math.sin(s) * 10000.0;
        return _.x - @floor(_.x);
    }

    pub fn nextRange(*_, min_val: f64, max_val: f64): f64 {
        return min_val + _.nextDouble() * (max_val - min_val);
    }

    pub fn reset(*_, seed_val: f64) {
        _.seed = seed_val;
        _.x = 0.0;
    }
}

// =============================================================================
// UniqueIDGeneretor (preserving upstream spelling + alias UniqueIDGenerator)
// =============================================================================

pub let g_unique_last_id: usize = 0;

pub struct UniqueIDGeneretor {
    pub static fn nextId(): usize {
        const id = g_unique_last_id;
        g_unique_last_id += 1;
        return id;
    }

    pub static fn getLastID(): usize {
        return g_unique_last_id;
    }

    pub static fn reset() {
        g_unique_last_id = 0;
    }

    pub static fn getString(alloc: std.mem.Allocator, id_opt: usize?): []u8! {
        const id = id_opt ?? g_unique_last_id;
        return std.fmt.allocPrint(alloc, "Object#{d}", .{ id });
    }

    pub static fn createID(alloc: std.mem.Allocator, existing_id: string?): []u8! {
        if (existing_id != null) {
            return unsafe { alloc.dupe(u8, existing_id.?) };
        }
        const id = g_unique_last_id;
        g_unique_last_id += 1;
        return std.fmt.allocPrint(alloc, "Object#{d}", .{ id });
    }
}

pub type UniqueIDGenerator = UniqueIDGeneretor;

// =============================================================================
// Emitter (event pub-sub matching util/Emitter.js)
// =============================================================================

pub type EventCallback = fn (usize, usize) void;

pub struct EventListener {
    pub event: string,
    pub callback: EventCallback,
    pub context: usize = 0,
}

pub struct Emitter {
    pub listeners: std.ArrayListUnmanaged(EventListener) = .empty,

    pub static fn init(): Emitter {
        return Emitter{ listeners: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.listeners.deinit(alloc);
    }

    pub fn addListener(*_, alloc: std.mem.Allocator, event: string, callback: EventCallback, context: usize): void! {
        try _.listeners.append(alloc, EventListener{
            event: event,
            callback: callback,
            context: context,
        });
    }

    pub fn removeListener(*_, event: string, callback: EventCallback) {
        let i: usize = _.listeners.items.len;
        while (i > 0) {
            i -= 1;
            const l = _.listeners.items[i];
            if (std.mem.eql(u8, l.event, event) && l.callback == callback) {
                * = _.listeners.orderedRemove(i);
            }
        }
    }

    pub fn emit(event: string, data: usize) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            const l = _.listeners.items[i];
            if (std.mem.eql(u8, event, l.event)) {
                l.callback(l.context, data);
            }
            i += 1;
        }
    }

    pub fn listenerCount(event: string): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (std.mem.eql(u8, _.listeners.items[i].event, event)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn clear(*_) {
        _.listeners.clearRetainingCapacity();
    }
}

// =============================================================================
// LinkedList (doubly-linked list matching util/LinkedList.js)
// Arena-indexed for safe memory ownership and O(1) insert/remove by handle.
// =============================================================================

pub const LL_NONE: usize = std.math.maxInt(usize);

pub struct LLNode {
    pub value: usize = 0,
    pub prev: usize = LL_NONE,
    pub next: usize = LL_NONE,
    pub active: bool = false,
}

pub struct LinkedList {
    pub nodes: std.ArrayListUnmanaged(LLNode) = .empty,
    pub free_list: std.ArrayListUnmanaged(usize) = .empty,
    pub head: usize = LL_NONE,
    pub tail: usize = LL_NONE,
    pub length: usize = 0,

    pub static fn init(): LinkedList {
        return LinkedList{};
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, vals: []const usize): LinkedList! {
        let list = LinkedList.init();
        errdefer list.deinit(alloc);
        let i: usize = 0;
        while (i < vals.len) {
            * = try list.push(alloc, vals[i]);
            i += 1;
        }
        return list;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nodes.deinit(alloc);
        _.free_list.deinit(alloc);
        _.head = LL_NONE;
        _.tail = LL_NONE;
        _.length = 0;
    }

    pub fn size(): usize {
        return _.length;
    }

    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    fn allocNode(*_, alloc: std.mem.Allocator, val: usize): usize! {
        if (_.free_list.items.len > 0) {
            const idx = _.free_list.pop().?;
            _.nodes.items[idx] = LLNode{
                value: val,
                prev: LL_NONE,
                next: LL_NONE,
                active: true,
            };
            return idx;
        }
        const idx = _.nodes.items.len;
        try _.nodes.append(alloc, LLNode{
            value: val,
            prev: LL_NONE,
            next: LL_NONE,
            active: true,
        });
        return idx;
    }

    fn linkBetween(*_, prev_id: usize, node_id: usize, next_id: usize): usize {
        if (prev_id != LL_NONE) {
            _.nodes.items[prev_id].next = node_id;
        } else {
            _.head = node_id;
        }

        if (next_id != LL_NONE) {
            _.nodes.items[next_id].prev = node_id;
        } else {
            _.tail = node_id;
        }

        _.nodes.items[node_id].prev = prev_id;
        _.nodes.items[node_id].next = next_id;
        _.nodes.items[node_id].active = true;
        _.length += 1;
        return node_id;
    }

    pub fn insertBefore(*_, alloc: std.mem.Allocator, val: usize, other_node: usize): usize! {
        const node_id = try _.allocNode(alloc, val);
        const prev_id = _.nodes.items[other_node].prev;
        return _.linkBetween(prev_id, node_id, other_node);
    }

    pub fn insertAfter(*_, alloc: std.mem.Allocator, val: usize, other_node: usize): usize! {
        const node_id = try _.allocNode(alloc, val);
        const next_id = _.nodes.items[other_node].next;
        return _.linkBetween(other_node, node_id, next_id);
    }

    pub fn push(*_, alloc: std.mem.Allocator, val: usize): usize! {
        const node_id = try _.allocNode(alloc, val);
        return _.linkBetween(_.tail, node_id, LL_NONE);
    }

    pub fn unshift(*_, alloc: std.mem.Allocator, val: usize): usize! {
        const node_id = try _.allocNode(alloc, val);
        return _.linkBetween(LL_NONE, node_id, _.head);
    }

    pub fn removeNode(*_, alloc: std.mem.Allocator, node_id: usize): usize! {
        if (node_id >= _.nodes.items.len || !_.nodes.items[node_id].active) {
            return LayoutError.InvalidIndex;
        }
        const prev_id = _.nodes.items[node_id].prev;
        const next_id = _.nodes.items[node_id].next;
        const val = _.nodes.items[node_id].value;

        if (prev_id != LL_NONE) {
            _.nodes.items[prev_id].next = next_id;
        } else {
            _.head = next_id;
        }

        if (next_id != LL_NONE) {
            _.nodes.items[next_id].prev = prev_id;
        } else {
            _.tail = prev_id;
        }

        _.nodes.items[node_id].prev = LL_NONE;
        _.nodes.items[node_id].next = LL_NONE;
        _.nodes.items[node_id].active = false;
        _.length -= 1;
        try _.free_list.append(alloc, node_id);
        return val;
    }

    pub fn pop(*_, alloc: std.mem.Allocator): usize! {
        if (_.tail == LL_NONE) return LayoutError.EmptyList;
        return _.removeNode(alloc, _.tail);
    }

    pub fn shift(*_, alloc: std.mem.Allocator): usize! {
        if (_.head == LL_NONE) return LayoutError.EmptyList;
        return _.removeNode(alloc, _.head);
    }

    pub fn getObjectAt(index: usize): usize! {
        if (index >= _.length) return LayoutError.InvalidIndex;
        let i: usize = 0;
        let cur = _.head;
        while (i < index && cur != LL_NONE) {
            cur = _.nodes.items[cur].next;
            i += 1;
        }
        if (cur == LL_NONE) return LayoutError.InvalidIndex;
        return _.nodes.items[cur].value;
    }

    pub fn setObjectAt(*_, index: usize, value: usize): void! {
        if (index >= _.length) return LayoutError.InvalidIndex;
        let i: usize = 0;
        let cur = _.head;
        while (i < index && cur != LL_NONE) {
            cur = _.nodes.items[cur].next;
            i += 1;
        }
        if (cur == LL_NONE) return LayoutError.InvalidIndex;
        _.nodes.items[cur].value = value;
    }

    pub fn toArray(alloc: std.mem.Allocator): []usize! {
        let out = try unsafe { alloc.alloc(usize, _.length) };
        let i: usize = 0;
        let cur = _.head;
        while (cur != LL_NONE && i < _.length) {
            out[i] = _.nodes.items[cur].value;
            cur = _.nodes.items[cur].next;
            i += 1;
        }
        return out;
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.free_list.clearRetainingCapacity();
        _.head = LL_NONE;
        _.tail = LL_NONE;
        _.length = 0;
    }
}

// =============================================================================
// LinkedListF64 (doubly-linked list for f64 values)
// =============================================================================

pub struct LLNodeF64 {
    pub value: f64 = 0.0,
    pub prev: usize = LL_NONE,
    pub next: usize = LL_NONE,
    pub active: bool = false,
}

pub struct LinkedListF64 {
    pub nodes: std.ArrayListUnmanaged(LLNodeF64) = .empty,
    pub head: usize = LL_NONE,
    pub tail: usize = LL_NONE,
    pub length: usize = 0,

    pub static fn init(): LinkedListF64 {
        return LinkedListF64{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nodes.deinit(alloc);
        _.head = LL_NONE;
        _.tail = LL_NONE;
        _.length = 0;
    }

    pub fn size(): usize {
        return _.length;
    }

    pub fn push(*_, alloc: std.mem.Allocator, val: f64): usize! {
        const node_id = _.nodes.items.len;
        try _.nodes.append(alloc, LLNodeF64{
            value: val,
            prev: _.tail,
            next: LL_NONE,
            active: true,
        });
        if (_.tail != LL_NONE) {
            _.nodes.items[_.tail].next = node_id;
        } else {
            _.head = node_id;
        }
        _.tail = node_id;
        _.length += 1;
        return node_id;
    }

    pub fn getObjectAt(index: usize): f64! {
        if (index >= _.length) return LayoutError.InvalidIndex;
        let i: usize = 0;
        let cur = _.head;
        while (i < index && cur != LL_NONE) {
            cur = _.nodes.items[cur].next;
            i += 1;
        }
        if (cur == LL_NONE) return LayoutError.InvalidIndex;
        return _.nodes.items[cur].value;
    }

    pub fn setObjectAt(*_, index: usize, value: f64): void! {
        if (index >= _.length) return LayoutError.InvalidIndex;
        let i: usize = 0;
        let cur = _.head;
        while (i < index && cur != LL_NONE) {
            cur = _.nodes.items[cur].next;
            i += 1;
        }
        if (cur == LL_NONE) return LayoutError.InvalidIndex;
        _.nodes.items[cur].value = value;
    }
}

// =============================================================================
// LayoutHashMap (matching util/LayoutHashMap.js with ordered keySet)
// =============================================================================

pub struct LayoutHashMap {
    pub map: std.AutoHashMapUnmanaged(usize, usize) = .{},
    pub keys: std.ArrayListUnmanaged(usize) = .empty,

    pub static fn init(): LayoutHashMap {
        return LayoutHashMap{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.map.deinit(alloc);
        _.keys.deinit(alloc);
    }

    pub fn put(*_, alloc: std.mem.Allocator, key: usize, value: usize): void! {
        if (!_.contains(key)) {
            try _.map.put(alloc, key, value);
            try _.keys.append(alloc, key);
        }
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: usize, value: usize): void! {
        if (!_.contains(key)) {
            try _.keys.append(alloc, key);
        }
        try _.map.put(alloc, key, value);
    }

    pub fn contains(key: usize): bool {
        return _.map.contains(key);
    }

    pub fn get(key: usize): usize? {
        return _.map.get(key);
    }

    pub fn keySet(): []const usize {
        return _.keys.items;
    }

    pub fn size(): usize {
        return _.keys.items.len;
    }

    pub fn clear(*_) {
        _.map.clearRetainingCapacity();
        _.keys.clearRetainingCapacity();
    }
}

// =============================================================================
// LayoutHashSet (matching util/LayoutHashSet.js)
// =============================================================================

pub struct LayoutHashSet {
    pub set: std.AutoHashMapUnmanaged(usize, u8) = .{},
    pub order: std.ArrayListUnmanaged(usize) = .empty,

    pub static fn init(): LayoutHashSet {
        return LayoutHashSet{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.set.deinit(alloc);
        _.order.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, obj: usize): void! {
        if (!_.contains(obj)) {
            try _.set.put(alloc, obj, 1);
            try _.order.append(alloc, obj);
        }
    }

    pub fn remove(*_, obj: usize) {
        if (_.set.remove(obj)) {
            let i: usize = 0;
            while (i < _.order.items.len) {
                if (_.order.items[i] == obj) {
                    * = _.order.orderedRemove(i);
                    break;
                }
                i += 1;
            }
        }
    }

    pub fn clear(*_) {
        _.set.clearRetainingCapacity();
        _.order.clearRetainingCapacity();
    }

    pub fn contains(obj: usize): bool {
        return _.set.contains(obj);
    }

    pub fn isEmpty(): bool {
        return _.order.items.len == 0;
    }

    pub fn size(): usize {
        return _.order.items.len;
    }

    pub fn addAllTo(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(usize)): void! {
        let i: usize = 0;
        while (i < _.order.items.len) {
            try list.append(alloc, _.order.items[i]);
            i += 1;
        }
    }

    pub fn addAll(*_, alloc: std.mem.Allocator, list: []const usize): void! {
        let i: usize = 0;
        while (i < list.len) {
            try _.add(alloc, list[i]);
            i += 1;
        }
    }

    pub fn items(): []const usize {
        return _.order.items;
    }
}

// =============================================================================
// Quicksort (Hoare's partition matching util/Quicksort.js)
// Supports both slices ([]f64, []usize) and LinkedList / LinkedListF64.
// =============================================================================

pub type CompareF64 = fn (f64, f64) bool;
pub type CompareUsize = fn (usize, usize) bool;

pub struct Quicksort {
    pub static fn defaultCompareF64(a: f64, b: f64): bool {
        return b > a;
    }

    pub static fn defaultCompareUsize(a: usize, b: usize): bool {
        return b > a;
    }

    /// Sort a slice of f64 in-place using Hoare's partition scheme.
    pub static fn sortF64(arr: []f64, cmp_opt: CompareF64?) {
        if (arr.len <= 1) return;
        const cmp = cmp_opt ?? Quicksort.defaultCompareF64;
        Quicksort.quicksortF64(arr, 0, arr.len - 1, cmp);
    }

    static fn quicksortF64(arr: []f64, p: usize, r: usize, cmp: CompareF64) {
        if (p < r) {
            const q = Quicksort.partitionF64(arr, p, r, cmp);
            Quicksort.quicksortF64(arr, p, q, cmp);
            Quicksort.quicksortF64(arr, q + 1, r, cmp);
        }
    }

    static fn partitionF64(arr: []f64, p: usize, r: usize, cmp: CompareF64): usize {
        const pivot = arr[p];
        let i: usize = p;
        let j: usize = r;
        while (true) {
            while (cmp(pivot, arr[j])) {
                j -= 1;
            }
            while (cmp(arr[i], pivot)) {
                i += 1;
            }
            if (i < j) {
                const tmp = arr[i];
                arr[i] = arr[j];
                arr[j] = tmp;
                i += 1;
                j -= 1;
            } else {
                return j;
            }
        }
    }

    /// Sort a slice of usize in-place using Hoare's partition scheme.
    pub static fn sortUsize(arr: []usize, cmp_opt: CompareUsize?) {
        if (arr.len <= 1) return;
        const cmp = cmp_opt ?? Quicksort.defaultCompareUsize;
        Quicksort.quicksortUsize(arr, 0, arr.len - 1, cmp);
    }

    static fn quicksortUsize(arr: []usize, p: usize, r: usize, cmp: CompareUsize) {
        if (p < r) {
            const q = Quicksort.partitionUsize(arr, p, r, cmp);
            Quicksort.quicksortUsize(arr, p, q, cmp);
            Quicksort.quicksortUsize(arr, q + 1, r, cmp);
        }
    }

    static fn partitionUsize(arr: []usize, p: usize, r: usize, cmp: CompareUsize): usize {
        const pivot = arr[p];
        let i: usize = p;
        let j: usize = r;
        while (true) {
            while (cmp(pivot, arr[j])) {
                j -= 1;
            }
            while (cmp(arr[i], pivot)) {
                i += 1;
            }
            if (i < j) {
                const tmp = arr[i];
                arr[i] = arr[j];
                arr[j] = tmp;
                i += 1;
                j -= 1;
            } else {
                return j;
            }
        }
    }

    /// Sort a LinkedList of usize in-place using Hoare's partition scheme.
    pub static fn sortLinkedList(list: *LinkedList, cmp_opt: CompareUsize?): void! {
        const n = list.size();
        if (n <= 1) return;
        const cmp = cmp_opt ?? Quicksort.defaultCompareUsize;
        try Quicksort.quicksortLL(list, 0, n - 1, cmp);
    }

    static fn quicksortLL(list: *LinkedList, p: usize, r: usize, cmp: CompareUsize): void! {
        if (p < r) {
            const q = try Quicksort.partitionLL(list, p, r, cmp);
            try Quicksort.quicksortLL(list, p, q, cmp);
            try Quicksort.quicksortLL(list, q + 1, r, cmp);
        }
    }

    static fn partitionLL(list: *LinkedList, p: usize, r: usize, cmp: CompareUsize): usize! {
        const pivot = try list.getObjectAt(p);
        let i: usize = p;
        let j: usize = r;
        while (true) {
            while (cmp(pivot, try list.getObjectAt(j))) {
                j -= 1;
            }
            while (cmp(try list.getObjectAt(i), pivot)) {
                i += 1;
            }
            if (i < j) {
                const vi = try list.getObjectAt(i);
                const vj = try list.getObjectAt(j);
                try list.setObjectAt(i, vj);
                try list.setObjectAt(j, vi);
                i += 1;
                j -= 1;
            } else {
                return j;
            }
        }
    }
}

pub type QuickSort = Quicksort;
