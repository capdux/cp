// Source: Absorbed from /data/dev/bun/src/collections/ | Synced: 2026-11-22T12:49:17Z
// ============================================================================
// lib/col/priority_queue.cp — 二叉最小堆优先队列 (Binary Min-Heap PriorityQueue<T>)
// 支持 O(log N) 入队 (add / push)、O(log N) 弹出最小元 (pop) 与 O(1) 窥视堆顶 (peek)
// ============================================================================

const std = @import("std");
import { ManagedVec } from "./raiiContainers.cp";

pub struct PriorityQueue<T> {
    items: ManagedVec<T>,

    pub static fn init(): PriorityQueue<T> {
        return PriorityQueue<T>{
            items: ManagedVec<T>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_) {
        _.items.deinit();
    }

    pub fn add(*_, item: T): !void {
        try _.items.push(item);
        let slice = _.items.asMutSlice();
        let i: usize = slice.len - 1;
        while (i > 0) {
            const p = (i - 1) / 2;
            if (slice[i] < slice[p]) {
                std.mem.swap(T, &slice[i], &slice[p]);
                i = p;
            } else {
                break;
            }
        }
    }

    pub fn push(*_, item: T) {
        _.items.push(item) catch unreachable;
        let slice = _.items.asMutSlice();
        let i: usize = slice.len - 1;
        while (i > 0) {
            const p = (i - 1) / 2;
            if (slice[i] < slice[p]) {
                std.mem.swap(T, &slice[i], &slice[p]);
                i = p;
            } else {
                break;
            }
        }
    }

    pub fn peek(*_): T? {
        if (_.items.isEmpty()) return null;
        return _.items.get(0);
    }

    pub fn pop(*_): T? {
        const n = _.items.length();
        if (n == 0) return null;
        const top = _.items.get(0) ?? return null;
        const last = _.items.pop() ?? return top;
        const m = _.items.length();
        if (m == 0) return top;
        let slice = _.items.asMutSlice();
        slice[0] = last;
        let i: usize = 0;
        while (true) {
            const l = 2 * i + 1;
            const r = l + 1;
            let s = i;
            if (l < m && slice[l] < slice[s]) s = l;
            if (r < m && slice[r] < slice[s]) s = r;
            if (s == i) break;
            std.mem.swap(T, &slice[i], &slice[s]);
            i = s;
        }
        return top;
    }

    pub fn len(*_): usize {
        return _.items.length();
    }

    pub fn count(*_): usize {
        return _.items.length();
    }

    pub fn isEmpty(*_): bool {
        return _.items.isEmpty();
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}
