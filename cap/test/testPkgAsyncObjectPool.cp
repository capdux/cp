// cap/test/testPkgAsyncObjectPool.cp — Tests for async-object-pool package
const std = @import("std");
import { test, expect } from "cap:test";
import { Pool } from "async-object-pool";

let next_id: u32 = 100;
fn makeItem(): u32 {
    next_id += 1;
    return next_id;
}

test("async-object-pool: takeOrCreate, put, FIFO reuse, tryTake, and len", () => {
    next_id = 100;
    let pool = Pool(u32).init(std.heap.page_allocator, 2);
    defer pool.deinit();

    expect(pool.len() == 0).toBe(true);
    expect(pool.createdCount() == 0).toBe(true);
    expect(pool.tryTake() == null).toBe(true);

    // Creates up to create_max = 2 items
    const a = pool.takeOrCreate(&makeItem);
    const b = pool.takeOrCreate(&makeItem);
    expect(a == 101).toBe(true);
    expect(b == 102).toBe(true);
    expect(pool.createdCount() == 2).toBe(true);
    expect(pool.len() == 0).toBe(true);

    // Return items and verify FIFO reuse
    pool.put(a);
    pool.put(b);
    expect(pool.len() == 2).toBe(true);

    const reused1 = pool.takeOrCreate(&makeItem);
    expect(reused1 == 101).toBe(true);
    expect(pool.createdCount() == 2).toBe(true);

    const reused2 = pool.take();
    expect(reused2 == 102).toBe(true);
    expect(pool.len() == 0).toBe(true);

    pool.put(999);
    const t = pool.tryTake();
    expect((t ?? 0) == 999).toBe(true);
});
