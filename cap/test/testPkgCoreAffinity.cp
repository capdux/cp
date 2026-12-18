// Tests for core-affinity (crates.io/core_affinity@0.8.3)
const std = @import("std");
import { test, expect, expectEqual } from "cap:test";
import {
    CPU_SETSIZE,
    CoreId,
    CpuSet,
    AffinityGuard,
    activeBackend,
    getCoreIds,
    setForCurrent,
    getAffinityMask,
    setMaskForCurrent,
    getNumCpus,
    parseCpuList,
    formatCpuList,
} from "core-affinity";

test("core-affinity: getCoreIds & getAffinityMask on Linux", () => {
    const alloc = std.testing.allocator;
    expect(activeBackend() == .linux).toBe(true);

    const mask_opt = getAffinityMask();
    expect(mask_opt != null).toBe(true);
    const mask = mask_opt.?;
    expect(mask.count() > 0).toBe(true);

    const ids_opt = getCoreIds(alloc);
    expect(ids_opt != null).toBe(true);
    const ids = ids_opt.?;
    defer alloc.free(ids);

    expectEqual(ids.len, mask.count());
    expect(getNumCpus() >= 1).toBe(true);
    expect(mask.isSet(ids[0].id)).toBe(true);
});

test("core-affinity: setForCurrent pins thread and AffinityGuard restores mask", () => {
    const alloc = std.testing.allocator;
    let guard = AffinityGuard.capture();
    defer {
        * = guard.restore();
    }

    const ids = getCoreIds(alloc).?;
    defer alloc.free(ids);
    expect(ids.len > 0).toBe(true);

    const target = ids[0];
    const ok = setForCurrent(target);
    expect(ok).toBe(true);

    const pinned_mask = getAffinityMask().?;
    expectEqual(pinned_mask.count(), @as(usize, 1));
    expect(pinned_mask.isSet(target.id)).toBe(true);

    const restored_ok = guard.restore();
    expect(restored_ok).toBe(true);
    const after_mask = getAffinityMask().?;
    expect(after_mask.eql(guard.saved_mask.?)).toBe(true);
});

test("core-affinity: CpuSet bit operations & parseCpuList/formatCpuList roundtrip", () => {
    const alloc = std.testing.allocator;
    let s1 = CpuSet.empty();
    expect(s1.isEmpty()).toBe(true);
    s1.set(0);
    s1.set(1);
    s1.set(2);
    s1.set(5);
    s1.set(7);
    s1.set(8);
    expectEqual(s1.count(), @as(usize, 6));
    expectEqual(s1.first().?.id, @as(usize, 0));
    expectEqual(s1.last().?.id, @as(usize, 8));

    const formatted = try formatCpuList(alloc, s1);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "0-2,5,7-8")).toBe(true);

    const parsed = parseCpuList("0-2, 5, 7-8").?;
    expect(parsed.eql(s1)).toBe(true);

    const bad = parseCpuList("5-2");
    expect(bad == null).toBe(true);
    expect(CPU_SETSIZE == 1024).toBe(true);

    const a = CoreId.new(3);
    const b = CoreId.new(7);
    expect(a.lessThan(b)).toBe(true);
    expect(!a.eql(b)).toBe(true);
    expect(setMaskForCurrent(getAffinityMask().?)).toBe(true);
});
