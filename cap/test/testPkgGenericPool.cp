// cap/test/testPkgGenericPool.cp — Comprehensive tests for generic-pool package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Pool,
    createPool,
    Deque,
    PriorityQueue,
    PoolOptions,
    Factory,
    PoolError,
} from "generic-pool";

struct TestFactoryState {
    next_id: u32 = 1,
    created: u32 = 0,
    destroyed: u32 = 0,
    reject_id: u32 = 0,
}

fn factoryCreate(ctx: *anyopaque): PoolError!u32 {
    let st: *TestFactoryState = unsafe { @ptrCast(@alignCast(ctx)) };
    const id = st.next_id;
    st.next_id += 1;
    st.created += 1;
    return id;
}

fn factoryDestroy(ctx: *anyopaque, res: u32) {
    let st: *TestFactoryState = unsafe { @ptrCast(@alignCast(ctx)) };
    * = res;
    st.destroyed += 1;
}

fn factoryValidate(ctx: *anyopaque, res: u32): bool {
    let st: *TestFactoryState = unsafe { @ptrCast(@alignCast(ctx)) };
    return res != st.reject_id;
}

test("generic-pool: Deque and PriorityQueue operations", () => {
    const alloc = std.testing.allocator;
    let dq = Deque<u32>.init(alloc);
    defer dq.deinit();

    dq.push(20) catch unreachable;
    dq.push(30) catch unreachable;
    dq.unshift(10) catch unreachable;
    expect(dq.len() == 3).toBe(true);
    expect(dq.head().? == 10 && dq.tail().? == 30).toBe(true);

    let it = dq.reverseIterator();
    expect(it.next().? == 30).toBe(true);
    expect(it.next().? == 20).toBe(true);
    expect(it.next().? == 10).toBe(true);
    expect(it.next() == null).toBe(true);

    expect(dq.shift().? == 10).toBe(true);
    expect(dq.pop().? == 30).toBe(true);
    expect(dq.shift().? == 20).toBe(true);
    expect(dq.isEmpty()).toBe(true);

    let pq = PriorityQueue<u32>.init(alloc, 3) catch unreachable;
    defer pq.deinit();
    pq.enqueue(100, 2) catch unreachable;
    pq.enqueue(200, 0) catch unreachable;
    pq.enqueue(300, 1) catch unreachable;
    pq.enqueue(400, 0) catch unreachable;
    expect(pq.len() == 4).toBe(true);
    expect(pq.dequeue().? == 200).toBe(true);
    expect(pq.dequeue().? == 400).toBe(true);
    expect(pq.dequeue().? == 300).toBe(true);
    expect(pq.dequeue().? == 100).toBe(true);
    expect(pq.isEmpty()).toBe(true);
});

test("generic-pool: min/max capacity, FIFO/LIFO, priority queue, and timeout", () => {
    const alloc = std.testing.allocator;
    let state = TestFactoryState{};
    const factory = Factory<u32>{
        ctx: unsafe { @ptrCast(&state) },
        create_fn: factoryCreate,
        destroy_fn: factoryDestroy,
        validate_fn: factoryValidate,
    };

    let pool = createPool(u32, alloc, factory, PoolOptions{
        min: 1,
        max: 2,
        priority_range: 3,
        max_waiting_clients: 2,
        acquire_timeout_ms: 500,
        fifo: true,
        autostart: true,
    }) catch unreachable;
    defer pool.deinit();

    // Autostart created min=1 idle resource
    expect(pool.size() == 1 && pool.available() == 1 && pool.borrowed() == 0).toBe(true);
    expect(pool.spareResourceCapacity() == 1).toBe(true);

    const r1 = pool.acquireAt(0, 1000) catch unreachable;
    const r2 = pool.acquireAt(0, 1000) catch unreachable;
    expect(r1 == 1 && r2 == 2).toBe(true);
    expect(pool.size() == 2 && pool.borrowed() == 2 && pool.available() == 0).toBe(true);
    expect(pool.isBorrowedResource(r1)).toBe(true);

    // At max capacity: enqueue low-priority then high-priority waiting clients
    const q_low = pool.acquireOrEnqueue(2, 1000) catch unreachable;
    const q_high = pool.acquireOrEnqueue(0, 1000) catch unreachable;
    expect(q_low.isQueued() && q_high.isQueued()).toBe(true);
    expect(pool.pending() == 2).toBe(true);

    // 3rd waiting client exceeds max_waiting_clients=2
    let hit_max_wait = false;
    * = pool.acquireOrEnqueue(1, 1000) catch |e| {
        if (e == PoolError.MaxWaitingClientsExceeded) hit_max_wait = true;
        return;
    };
    expect(hit_max_wait).toBe(true);

    // Release r1 at t=1100 -> high-priority waiter gets r1 first!
    pool.releaseAt(r1, 1100) catch unreachable;
    const high_res = pool.pollRequest(q_high.request_id.?) catch unreachable;
    expect(high_res == r1).toBe(true);
    expect(pool.pending() == 1).toBe(true);

    // Advance time past acquire_timeout_ms (500ms) -> low-priority waiter expires
    const expired = pool.expireWaitingRequests(1600);
    expect(expired == 1).toBe(true);
    expect(pool.pending() == 0).toBe(true);

    pool.releaseAt(high_res, 1600) catch unreachable;
    pool.releaseAt(r2, 1600) catch unreachable;
    expect(pool.borrowed() == 0 && pool.available() == 2).toBe(true);
});

test("generic-pool: validation, idle eviction, destroy, drain, and clear", () => {
    const alloc = std.testing.allocator;
    let state = TestFactoryState{};
    const factory = Factory<u32>{
        ctx: unsafe { @ptrCast(&state) },
        create_fn: factoryCreate,
        destroy_fn: factoryDestroy,
        validate_fn: factoryValidate,
    };

    let pool = Pool<u32>.init(alloc, factory, PoolOptions{
        min: 1,
        max: 3,
        test_on_borrow: true,
        test_on_return: true,
        soft_idle_timeout_ms: 1000,
        idle_timeout_ms: 5000,
        num_tests_per_eviction_run: 3,
        autostart: true,
    }) catch unreachable;
    defer pool.deinit();

    const a = pool.acquireAt(0, 1000) catch unreachable;
    const b = pool.acquireAt(0, 1000) catch unreachable;
    const c = pool.acquireAt(0, 1000) catch unreachable;
    expect(pool.size() == 3).toBe(true);

    // Mark resource `b` invalid before returning -> test_on_return destroys it
    state.reject_id = b;
    pool.releaseAt(b, 1050) catch unreachable;
    expect(pool.stats().validation_failed == 1).toBe(true);
    expect(pool.size() == 2).toBe(true);

    // Release a and c at t=1100
    state.reject_id = 0;
    pool.releaseAt(a, 1100) catch unreachable;
    pool.releaseAt(c, 1100) catch unreachable;
    expect(pool.available() == 2).toBe(true);

    // Soft eviction at t=2500 (idle=1400 > soft=1000, < hard=5000): evicts down to min=1
    const evicted = pool.evict(2500);
    expect(evicted == 1).toBe(true);
    expect(pool.available() == 1 && pool.size() == 1).toBe(true);

    // Drain & clear
    expect(pool.drain()).toBe(true);
    expect(pool.isDraining()).toBe(true);
    expect(pool.ready()).toBe(false);
    const cleared = pool.clear();
    expect(cleared == 1 && pool.size() == 0).toBe(true);
});
