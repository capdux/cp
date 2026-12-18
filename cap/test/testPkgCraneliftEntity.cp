// cap/test/testPkgCraneliftEntity.cp — Comprehensive tests for cranelift-entity package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ENTITY_RESERVED_BITS,
    GetDisjointMutError,
    EntityRange,
    iterEntityRange,
    EntityType,
    Entity32,
    PackedOption,
    Keys,
    PrimaryMap,
    SecondaryMap,
    EntitySet,
    SparseMap,
    SparseSet,
    ListPool,
    EntityList,
    sclassSize,
    sclassForLength,
    isSclassMinLength,
} from "cranelift-entity";

const Inst = EntityType("inst", 1);
const Block = EntityType("block", 2);

struct SparseItem {
    pub k: Inst,
    pub payload: i64,

    pub fn key(): Inst {
        return _.k;
    }
}

fn extractI64(v: *const i64): i64 {
    return v.*;
}

fn cmpI64(a: i64, b: i64): std.math.Order {
    return std.math.order(a, b);
}

test("cranelift-entity: EntityType, EntityRange, and IterEntityRange", () => {
    const e0 = Inst.new(0);
    const e5 = Inst.fromU32(5);
    expect(e0.index() == 0).toBe(true);
    expect(e5.asU32() == 5).toBe(true);
    expect(Inst.fromBits(e5.asBits()).eql(e5)).toBe(true);
    expect(Inst.reservedValue().isReservedValue()).toBe(true);
    expect(e5.isReservedValue()).toBe(false);

    const rng = EntityRange(Inst).init(Inst.new(2), Inst.new(5));
    expect(rng.len() == 3).toBe(true);
    expect(rng.contains(Inst.new(3))).toBe(true);
    expect(rng.contains(Inst.new(5))).toBe(false);

    let it = iterEntityRange(Inst, rng);
    expect(it.next().?.index() == 2).toBe(true);
    expect(it.nextBack().?.index() == 4).toBe(true);
    expect(it.next().?.index() == 3).toBe(true);
    expect(it.next() == null).toBe(true);
});

test("cranelift-entity: PackedOption", () => {
    const POpt = PackedOption(Inst);
    let none_opt = POpt.none();
    expect(none_opt.isNone()).toBe(true);
    expect(none_opt.isSome()).toBe(false);
    expect(none_opt.expand() == null).toBe(true);

    let some_opt = POpt.some(Inst.new(42));
    expect(some_opt.isSome()).toBe(true);
    expect(some_opt.unwrap().index() == 42).toBe(true);

    const taken = some_opt.take();
    expect(taken.?.index() == 42).toBe(true);
    expect(some_opt.isNone()).toBe(true);
});

test("cranelift-entity: PrimaryMap, BoxedSlice, and binary search", () => {
    const alloc = std.heap.page_allocator;
    let map = PrimaryMap(Block, i64).init(alloc);
    defer map.deinit();

    const b0 = map.push(10) catch unreachable;
    const b1 = map.push(20) catch unreachable;
    const b2 = map.push(30) catch unreachable;
    expect(b0.index() == 0 and b1.index() == 1 and b2.index() == 2).toBe(true);
    expect(map.len() == 3).toBe(true);
    expect(map.at(b1) == 20).toBe(true);

    const bs_hit = map.binarySearchValuesByKey(i64, 20, extractI64, cmpI64);
    expect(bs_hit.found and bs_hit.key.index() == 1).toBe(true);
    const bs_miss = map.binarySearchValuesByKey(i64, 25, extractI64, cmpI64);
    expect(!bs_miss.found and bs_miss.key.index() == 2).toBe(true);

    const pair1: [2]Block = [b0, b2];
    const dj = map.getDisjointMut(2, pair1);
    expect(dj.ok).toBe(true);
    dj.ptrs[0].* = 100;
    dj.ptrs[1].* = 300;
    expect(map.at(b0) == 100 and map.at(b2) == 300).toBe(true);

    const pair2: [2]Block = [b1, b1];
    const dj_dup = map.getDisjointMut(2, pair2);
    expect(!dj_dup.ok and dj_dup.err_kind == GetDisjointMutError.OverlappingIndices).toBe(true);

    let boxed = map.intoBoxedSlice() catch unreachable;
    defer boxed.deinit();
    expect(boxed.len() == 3).toBe(true);
    expect(boxed.at(b2) == 300).toBe(true);
});

test("cranelift-entity: SecondaryMap and EntitySet", () => {
    const alloc = std.heap.page_allocator;
    let sm = SecondaryMap(Inst, i32).withDefault(-1, alloc);
    defer sm.deinit();

    expect(sm.at(Inst.new(10)) == -1).toBe(true);
    sm.set(Inst.new(3), 99) catch unreachable;
    expect(sm.at(Inst.new(3)) == 99).toBe(true);
    expect(sm.at(Inst.new(2)) == -1).toBe(true);
    expect(sm.remove(Inst.new(3)).? == 99).toBe(true);
    expect(sm.at(Inst.new(3)) == -1).toBe(true);

    let set = EntitySet(Inst).init(alloc);
    defer set.deinit();
    expect(set.isEmpty()).toBe(true);
    expect(set.insert(Inst.new(2)) catch unreachable).toBe(true);
    expect(set.insert(Inst.new(2)) catch unreachable).toBe(false);
    expect(set.insert(Inst.new(70)) catch unreachable).toBe(true);
    expect(set.contains(Inst.new(70))).toBe(true);
    expect(set.pop().?.index() == 70).toBe(true);
    expect(set.pop().?.index() == 2).toBe(true);
    expect(set.isEmpty()).toBe(true);
});

test("cranelift-entity: SparseMap, SparseSet, ListPool, and EntityList", () => {
    const alloc = std.heap.page_allocator;
    let sp = SparseMap(Inst, SparseItem).init(alloc);
    defer sp.deinit();

    * = sp.insert(SparseItem { k: Inst.new(5), payload: 500 }) catch unreachable;
    * = sp.insert(SparseItem { k: Inst.new(12), payload: 1200 }) catch unreachable;
    expect(sp.len() == 2).toBe(true);
    expect(sp.getVal(Inst.new(5)).?.payload == 500).toBe(true);
    expect(sp.remove(Inst.new(5)).?.payload == 500).toBe(true);
    expect(!sp.containsKey(Inst.new(5))).toBe(true);
    expect(sp.containsKey(Inst.new(12))).toBe(true);

    let ss = SparseSet(Entity32).init(alloc);
    defer ss.deinit();
    * = ss.insert(Entity32.new(7)) catch unreachable;
    expect(ss.contains(Entity32.new(7))).toBe(true);

    let pool = ListPool(Inst).init(alloc);
    defer pool.deinit();
    let list = EntityList(Inst).new();
    expect(list.isEmpty()).toBe(true);
    * = list.push(Inst.new(1), &pool) catch unreachable;
    * = list.push(Inst.new(2), &pool) catch unreachable;
    * = list.push(Inst.new(3), &pool) catch unreachable;
    * = list.push(Inst.new(4), &pool) catch unreachable;
    expect(list.len(&pool) == 4).toBe(true);
    expect(list.get(2, &pool).?.index() == 3).toBe(true);
    list.swapRemove(1, &pool) catch unreachable;
    expect(list.len(&pool) == 3).toBe(true);
    list.truncate(2, &pool) catch unreachable;
    expect(list.len(&pool) == 2).toBe(true);
    list.clear(&pool) catch unreachable;
    expect(list.isEmpty()).toBe(true);

    expect(sclassSize(0) == 4).toBe(true);
    expect(sclassForLength(3) == 0).toBe(true);
    expect(sclassForLength(4) == 1).toBe(true);
    expect(isSclassMinLength(4)).toBe(true);
});
