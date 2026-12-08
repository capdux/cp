// cap/test/testPkgIm.cp — Comprehensive tests for `im` 15.1.0 persistent immutable collections
const std = @import("std");
import { test, expect } from "cap:test";
import { RangeBounds } from "sized-chunks";
import {
    Vector,
    VectorOps,
    VectorHistory,
    ImHashMap,
    HashMapDiffKind,
    ImHashSet,
    HashSetDiffKind,
    OrdMap,
    OrdMapDiffKind,
    OrdSet,
    OrdSetDiffKind,
    KeyRange,
    RrbVerifier,
    HamtVerifier,
    BTreeVerifier,
    ByteWriter,
    ByteReader,
    VectorSer,
    SerError,
    UnfoldStep,
    unfold,
    ArcBox,
} from "im";

fn addI32(a: i32, b: i32): i32 {
    return a + b;
}

fn isEven(x: i32): bool {
    return @mod(x, 2) == 0;
}

fn alterDouble(cur: i32?): i32? {
    if (v := cur) {
        return v * 2;
    }
    return 99;
}

fn alterDelete(cur: i32?): i32? {
    * = cur;
    return null;
}

fn encodeI32(w: *ByteWriter, v: i32): SerError!void {
    try w.writeI64(@as(i64, v));
}

fn decodeI32(r: *ByteReader): SerError!i32 {
    const raw = try r.readI64();
    return @as(i32, @intCast(raw));
}

fn stepCounter(s: i32): UnfoldStep<i32, i32>? {
    if (s >= 5) return null;
    return UnfoldStep<i32, i32>.new(s * 10, s + 1);
}

test("im: Vector push/pop front/back, RRB-tree promotion, splitOff, append, slice, sort", () => {
    let v = Vector<i32>.new();
    defer v.deinit();
    expect(v.isEmpty()).toBe(true);
    expect(v.len()).toBe(0);

    // Push 200 elements to cross Inline (64) -> Full RRB-tree
    let i: i32 = 0;
    while (i < 200) {
        try v.pushBack(i);
        i += 1;
    }
    expect(v.len()).toBe(200);
    expect(try v.at(0)).toBe(0);
    expect(try v.at(63)).toBe(63);
    expect(try v.at(64)).toBe(64);
    expect(try v.at(199)).toBe(199);

    // Push front and pop front/back
    try v.pushFront(-1);
    try v.pushFront(-2);
    expect(v.len()).toBe(202);
    expect(try v.at(0)).toBe(-2);
    expect(try v.at(1)).toBe(-1);
    expect(try v.at(2)).toBe(0);

    const pf = (try v.popFront()) ?? 999;
    expect(pf).toBe(-2);
    const pb = (try v.popBack()) ?? 999;
    expect(pb).toBe(199);
    expect(v.len()).toBe(200);

    // Verify RRB-tree structural invariants
    if (mid := v.storage.middle_tree) {
        const verified = try RrbVerifier<i32>.verify(mid.get());
        expect(verified).toBe(mid.get().total_len);
    }

    // Structural sharing clone + copy-on-write immutability
    let snap = v.clone();
    defer snap.deinit();
    expect(v.ptrEq(&snap)).toBe(true);

    const old_val = try snap.set(100, 9999);
    expect(old_val).toBe(99);
    expect(try snap.at(100)).toBe(9999);
    expect(try v.at(100)).toBe(99);
    expect(v.ptrEq(&snap)).toBe(false);

    // splitOff and append
    let right = try snap.splitOff(100);
    defer right.deinit();
    expect(snap.len()).toBe(100);
    expect(right.len()).toBe(100);
    expect(try right.at(0)).toBe(9999);

    try snap.append(&right);
    expect(snap.len()).toBe(200);
    expect(right.isEmpty()).toBe(true);
    expect(try snap.at(100)).toBe(9999);

    // slice, skip, take
    let sub = try v.slice(RangeBounds.fromTo(10, 20));
    defer sub.deinit();
    expect(sub.len()).toBe(10);
    expect(try sub.at(0)).toBe(9);
    expect(try sub.at(9)).toBe(18);

    let taken = try sub.take(4);
    defer taken.deinit();
    expect(taken.len()).toBe(4);

    let skipped = try sub.skip(6);
    defer skipped.deinit();
    expect(skipped.len()).toBe(4);
    expect(try skipped.at(0)).toBe(15);

    // Insert, remove, sort
    let unsorted = Vector<i32>.new();
    defer unsorted.deinit();
    const raw: [8]i32 = [42, 7, 19, 3, 99, 7, 1, 55];
    let k: usize = 0;
    while (k < raw.len) {
        try unsorted.pushBack(raw[k]);
        k += 1;
    }
    try unsorted.insert(2, 12);
    expect(unsorted.len()).toBe(9);
    const rem = try unsorted.remove(2);
    expect(rem).toBe(12);
    try unsorted.sort();
    expect(unsorted.isSorted()).toBe(true);
    expect(try unsorted.at(0)).toBe(1);
    expect(try unsorted.at(7)).toBe(99);
    const bs = unsorted.binarySearch(19);
    expect(bs.found).toBe(true);
});

test("im: Vector Focus, FocusMut, VectorOps, and VectorHistory", () => {
    let v = Vector<i32>.new();
    defer v.deinit();
    let i: i32 = 0;
    while (i < 150) {
        try v.pushBack(i);
        i += 1;
    }

    let foc = v.focus();
    expect(foc.len()).toBe(150);
    expect(try foc.index(0)).toBe(0);
    expect(try foc.index(75)).toBe(75);
    expect(try foc.index(149)).toBe(149);

    let sp = try foc.splitAt(50);
    expect(sp.left.len()).toBe(50);
    expect(sp.right.len()).toBe(100);
    expect(try sp.right.index(0)).toBe(50);

    let clone_v = v.clone();
    defer clone_v.deinit();
    let fmut = clone_v.focusMut();
    * = try fmut.set(75, 777);
    expect(try clone_v.at(75)).toBe(777);
    expect(try v.at(75)).toBe(75);

    // VectorOps filter & rotate
    let evens = try VectorOps<i32>.filter(&v, isEven);
    defer evens.deinit();
    expect(evens.len()).toBe(75);

    // VectorHistory undo/redo
    let hist = try VectorHistory<i32>.new(std.heap.page_allocator, v.clone());
    defer hist.deinit();
    let v2 = v.clone();
    try v2.pushBack(150);
    try hist.commit(v2);
    expect(hist.current().len()).toBe(151);
    expect(hist.undo()).toBe(true);
    expect(hist.current().len()).toBe(150);
    expect(hist.redo()).toBe(true);
    expect(hist.current().len()).toBe(151);
});

test("im: ImHashMap CRUD, Entry, alter, set algebra, diff, and structural sharing", () => {
    let m1 = ImHashMap<i32, i32>.new();
    defer m1.deinit();
    expect(m1.isEmpty()).toBe(true);

    let i: i32 = 0;
    while (i < 120) {
        const prev = try m1.insert(i, i * 10);
        expect(prev == null).toBe(true);
        i += 1;
    }
    expect(m1.len()).toBe(120);
    expect(m1.containsKey(42)).toBe(true);
    expect((m1.get(42) ?? return error.TestFailed).*).toBe(420);

    if (r := m1.root) {
        const verified = try HamtVerifier<i32, i32>.verify(r.get());
        expect(verified).toBe(120);
    }

    // Structural sharing clone + CoW isolation
    let m2 = m1.clone();
    defer m2.deinit();
    expect(m1.ptrEq(&m2)).toBe(true);

    const replaced = try m2.insert(42, 9999);
    expect(replaced ?? 0).toBe(420);
    expect((m2.get(42) ?? return error.TestFailed).*).toBe(9999);
    expect((m1.get(42) ?? return error.TestFailed).*).toBe(420);
    expect(m1.ptrEq(&m2)).toBe(false);

    // Remove & alter & entry
    const removed = try m2.remove(10);
    expect(removed ?? 0).toBe(100);
    expect(m2.containsKey(10)).toBe(false);
    expect(m1.containsKey(10)).toBe(true);

    try m2.alter(5, alterDouble);
    expect((m2.get(5) ?? return error.TestFailed).*).toBe(100);
    try m2.alter(6, alterDelete);
    expect(m2.containsKey(6)).toBe(false);

    let ent = m2.entry(500);
    expect(ent.isVacant()).toBe(true);
    const val_ptr = try ent.orInsert(5000);
    expect(val_ptr.*).toBe(5000);
    expect(m2.containsKey(500)).toBe(true);

    // Set algebra: unionMap, unionWith, intersection, difference, symmetricDifference, diff
    let a = ImHashMap<i32, i32>.new();
    defer a.deinit();
    * = try a.insert(1, 10);
    * = try a.insert(2, 20);
    * = try a.insert(3, 30);

    let b = ImHashMap<i32, i32>.new();
    defer b.deinit();
    * = try b.insert(2, 200);
    * = try b.insert(3, 300);
    * = try b.insert(4, 400);

    let u = try a.unionWith(&b, addI32);
    defer u.deinit();
    expect(u.len()).toBe(4);
    expect((u.get(2) ?? return error.TestFailed).*).toBe(220);
    expect((u.get(4) ?? return error.TestFailed).*).toBe(400);

    let inter = try a.intersection(&b);
    defer inter.deinit();
    expect(inter.len()).toBe(2);
    expect(inter.containsKey(2)).toBe(true);
    expect(inter.containsKey(3)).toBe(true);

    let diff_ab = try a.difference(&b);
    defer diff_ab.deinit();
    expect(diff_ab.len()).toBe(1);
    expect(diff_ab.containsKey(1)).toBe(true);

    let sym = try a.symmetricDifference(&b);
    defer sym.deinit();
    expect(sym.len()).toBe(2);
    expect(sym.containsKey(1)).toBe(true);
    expect(sym.containsKey(4)).toBe(true);

    let d_it = try a.diff(&b);
    defer d_it.deinit();
    let inserts: usize = 0;
    let updates: usize = 0;
    let removes: usize = 0;
    while (item := d_it.next()) {
        switch (item.kind) {
            .Insert => inserts += 1,
            .Update => updates += 1,
            .Remove => removes += 1,
        }
    }
    expect(inserts).toBe(1);
    expect(updates).toBe(2);
    expect(removes).toBe(1);
});

test("im: ImHashSet set algebra, subset, disjoint, diff, and structural sharing", () => {
    const arr_a: [4]i32 = [1, 2, 3, 4];
    const arr_b: [4]i32 = [3, 4, 5, 6];
    let s1 = try ImHashSet<i32>.fromSlice(&arr_a);
    defer s1.deinit();
    let s2 = try ImHashSet<i32>.fromSlice(&arr_b);
    defer s2.deinit();

    let s1_copy = s1.clone();
    defer s1_copy.deinit();
    expect(s1.ptrEq(&s1_copy)).toBe(true);
    * = try s1_copy.insert(99);
    expect(s1.contains(99)).toBe(false);
    expect(s1_copy.contains(99)).toBe(true);

    let u = try s1.unionSet(&s2);
    defer u.deinit();
    expect(u.len()).toBe(6);

    let inter = try s1.intersection(&s2);
    defer inter.deinit();
    expect(inter.len()).toBe(2);
    expect(inter.isSubset(&s1)).toBe(true);
    expect(inter.isProperSubset(&s1)).toBe(true);

    let d = try s1.difference(&s2);
    defer d.deinit();
    expect(d.len()).toBe(2);
    expect(d.isDisjoint(&s2)).toBe(true);

    let diff_it = try s1.diff(&s2);
    defer diff_it.deinit();
    let ins: usize = 0;
    let rem: usize = 0;
    while (item := diff_it.next()) {
        switch (item.kind) {
            .Insert => ins += 1,
            .Remove => rem += 1,
        }
    }
    expect(ins).toBe(2);
    expect(rem).toBe(2);
});

test("im: OrdMap B-Tree splits, min/max, prev/next, split, range, diff, and structural sharing", () => {
    let om = OrdMap<i32, i32>.new();
    defer om.deinit();

    // Insert 150 keys in reverse order to exercise B-Tree splits thoroughly
    let i: i32 = 150;
    while (i > 0) {
        * = try om.insert(i, i * 2);
        i -= 1;
    }
    expect(om.len()).toBe(150);

    if (r := om.root) {
        const verified = try BTreeVerifier<i32, i32>.verify(r.get());
        expect(verified).toBe(150);
    }

    // Min, max, prev, next
    expect((om.getMin() ?? return error.TestFailed).key).toBe(1);
    expect((om.getMax() ?? return error.TestFailed).key).toBe(150);
    expect((om.getPrev(50) ?? return error.TestFailed).key).toBe(50);
    expect((om.getNext(50) ?? return error.TestFailed).key).toBe(50);

    // Structural sharing clone + CoW removal & rebalancing
    let om_clone = om.clone();
    defer om_clone.deinit();
    expect(om.ptrEq(&om_clone)).toBe(true);

    let r_i: i32 = 1;
    while (r_i <= 80) {
        const rv = try om_clone.remove(r_i);
        expect(rv ?? 0).toBe(r_i * 2);
        r_i += 1;
    }
    expect(om_clone.len()).toBe(70);
    expect(om.len()).toBe(150);
    expect((om_clone.getMin() ?? return error.TestFailed).key).toBe(81);

    if (r2 := om_clone.root) {
        const v2 = try BTreeVerifier<i32, i32>.verify(r2.get());
        expect(v2).toBe(70);
    }

    // removeMin & removeMax
    const min_v = try om_clone.removeMin();
    expect(min_v ?? 0).toBe(162);
    const max_v = try om_clone.removeMax();
    expect(max_v ?? 0).toBe(300);
    expect(om_clone.len()).toBe(68);

    // Ordered range iteration [20..=25]
    let rit = om.range(KeyRange<i32>.inclusive(20, 25));
    let expected_k: i32 = 20;
    while (kv := rit.next()) {
        expect(kv.key).toBe(expected_k);
        expected_k += 1;
    }
    expect(expected_k).toBe(26);

    // split & splitLookup
    let sp = try om.split(50);
    defer sp.left.deinit();
    defer sp.right.deinit();
    expect(sp.left.len()).toBe(49);
    expect(sp.right.len()).toBe(101);
    expect((sp.left.getMax() ?? return error.TestFailed).key).toBe(49);
    expect((sp.right.getMin() ?? return error.TestFailed).key).toBe(50);

    // Sorted diff
    let d_it = try sp.left.diff(&om);
    defer d_it.deinit();
    expect(d_it.len()).toBe(101);
});

test("im: OrdSet min/max, split, range, set algebra, diff, serialization, unfold, ArcBox", () => {
    const vals: [6]i32 = [30, 10, 50, 20, 40, 60];
    let os = try OrdSet<i32>.fromSlice(&vals);
    defer os.deinit();
    expect(os.len()).toBe(6);
    expect((os.getMin() ?? return error.TestFailed).*).toBe(10);
    expect((os.getMax() ?? return error.TestFailed).*).toBe(60);

    // Verify ascending iteration order
    let it = os.iter();
    const first = (it.next() ?? return error.TestFailed).*;
    const last = (it.nextBack() ?? return error.TestFailed).*;
    expect(first).toBe(10);
    expect(last).toBe(60);

    // Range & split
    let sp = try os.split(35);
    defer sp.left.deinit();
    defer sp.right.deinit();
    expect(sp.left.len()).toBe(3);
    expect(sp.right.len()).toBe(3);

    let reunited = try sp.left.unionSet(&sp.right);
    defer reunited.deinit();
    expect(reunited.eql(&os)).toBe(true);

    // Serialization round-trip
    let sv = Vector<i32>.new();
    defer sv.deinit();
    try sv.pushBack(11);
    try sv.pushBack(22);
    try sv.pushBack(33);

    let writer = ByteWriter.new(std.heap.page_allocator);
    defer writer.deinit();
    try VectorSer<i32>.serialize(&sv, &writer, encodeI32);

    let reader = ByteReader.new(writer.asSlice());
    let decoded = try VectorSer<i32>.deserialize(std.heap.page_allocator, &reader, decodeI32);
    defer decoded.deinit();
    expect(decoded.eql(&sv)).toBe(true);

    // unfold iterator
    let uf = unfold(i32, i32, 0, stepCounter);
    expect(uf.next() ?? -1).toBe(0);
    expect(uf.next() ?? -1).toBe(10);
    expect(uf.next() ?? -1).toBe(20);

    // ArcBox CoW
    let arc1 = try ArcBox<i32>.new(std.heap.page_allocator, 7);
    let arc2 = arc1.cloneRef();
    expect(arc1.refCount()).toBe(2);
    const mut_p = try arc2.makeMutShallow(std.heap.page_allocator);
    mut_p.* = 99;
    expect(arc1.get().*).toBe(7);
    expect(arc2.get().*).toBe(99);
    arc1.release(std.heap.page_allocator);
    arc2.release(std.heap.page_allocator);
});
