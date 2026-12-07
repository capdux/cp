// cap/test/testPkgNodrop.cp — Tests for nodrop package
import { test, expect } from "cap:test";
import { NoDrop, NoDropUnion, FlagState, typeNeedsDrop } from "nodrop";

struct Counter {
    drops: *i32;

    pub fn deinit() {
        _.drops.* += 1;
    }
}

test("nodrop: Flagged NoDrop inhibits drop and supports deref/derefMut/intoInner", () => {
    let drop_count: i32 = 0;
    {
        let nd = NoDrop<Counter>.new(Counter { drops: &drop_count });
        expect(nd.isAlive()).toBe(true);
        expect(nd.deref().drops.* == 0).toBe(true);
        nd.drop();
        expect(nd.isAlive()).toBe(false);
    }
    expect(drop_count == 0).toBe(true);

    let mut_val = NoDrop<i32>.new(10);
    expect(mut_val.get() == 10).toBe(true);
    let p = mut_val.derefMut();
    p.* = 42;
    expect(mut_val.deref().* == 42).toBe(true);
    const prev = mut_val.replace(99);
    expect(prev == 42).toBe(true);
    const extracted = mut_val.intoInner();
    expect(extracted == 99).toBe(true);
    expect(mut_val.isAlive()).toBe(false);
});

test("nodrop: NoDropUnion zero-overhead variant and needsDrop", () => {
    let u = NoDropUnion<i64>.new(1234);
    expect(u.get() == 1234).toBe(true);
    let p = u.derefMut();
    p.* = 5678;
    expect(u.deref().* == 5678).toBe(true);
    const prev = u.replace(9999);
    expect(prev == 5678).toBe(true);
    expect(u.intoInner() == 9999).toBe(true);

    expect(NoDrop<Counter>.needsDrop()).toBe(true);
    expect(NoDrop<i32>.needsDrop()).toBe(false);
    expect(typeNeedsDrop(Counter)).toBe(true);
    expect(typeNeedsDrop(i32)).toBe(false);
    expect(FlagState.Alive != FlagState.Dropped).toBe(true);
});
