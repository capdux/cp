// Tests for to-fast-properties (npm/to-fast-properties@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { INLINE_CACHE_CUTOFF, FastObjectState, toFastProperties, toFastMap } from "to-fast-properties";

struct SampleObj {
    a: i32,
    b: i32,
}

test("to-fast-properties: preserves value and primes fast state", () => {
    expect(INLINE_CACHE_CUTOFF).toBe(10);
    const st = FastObjectState.init();
    expect(st.isFast).toBe(true);
    expect(st.primedCount).toBe(11);

    const obj = SampleObj{ a: 1, b: 2 };
    const fast = toFastProperties(SampleObj, obj);
    expect(fast.a).toBe(1);
    expect(fast.b).toBe(2);
});

test("to-fast-properties: normalizes StringArrayHashMap", () => {
    const alloc = std.testing.allocator;
    let m = std.array_hash_map.String(i32).empty;
    defer m.deinit(alloc);
    try m.put(alloc, "x", 10);
    try m.put(alloc, "y", 20);
    * = m.orderedRemove("x");
    try toFastMap(i32, &m, alloc);
    expect(m.count()).toBe(1);
    expect(m.get("y").?).toBe(20);
});
