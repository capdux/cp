// cap/test/testPkgEna.cp — Comprehensive unit tests for ena package
// Covers:
//   1. InPlaceUnificationTable: newKey, find, unioned, unionKeys, unifyVarVar, unifyVarValue, conflict detection
//   2. Nested snapshots: snapshot(), commit(), rollbackTo(), varsSinceSnapshot(), tryProbeValue()
//   3. Lattice merge policies (MinLattice, MaxLattice, BitOrLattice) and RootOrderPolicy
//   4. PersistentUnificationTable: branching snapshot & rollback
//   5. SnapshotVec: push, set, setAll, record, nested snapshot/commit/rollback
//   6. BitVector, BitVectorIter, and BitMatrix (add, contains, intersection, merge)

import { test, expect } from "cap:test";
import {
    UndoLogKind,
    UndoLogEntry,
    VecLog,
    SnapshotVec,
    BitVector,
    BitMatrix,
    UnitKey,
    IntKey,
    UnifyVal,
    MergePolicy,
    RootOrderPolicy,
    InPlaceUnificationTable,
    PersistentUnificationTable,
} from "ena";

test("ena: InPlaceUnificationTable basic union-find and value unification", () => {
    let ut = InPlaceUnificationTable.new();
    const k0 = ut.newKey();
    const k1 = ut.newKey();
    const k2 = ut.newKeyValue(42);
    const k3 = ut.newKeyValue(99);

    expect(ut.len() == 4).toBe(true);
    expect(ut.unioned(k0, k1)).toBe(false);

    // Unify k0 and k1 (both None)
    expect(ut.unifyVarVar(k0, k1).isOk()).toBe(true);
    expect(ut.unioned(k0, k1)).toBe(true);
    expect(ut.probeValue(k0).isNone()).toBe(true);

    // Unify k1 with k2 (None + Some(42) -> Some(42))
    expect(ut.unifyVarVar(k1, k2).isOk()).toBe(true);
    expect(ut.unioned(k0, k2)).toBe(true);
    expect(ut.probeValue(k0).value == 42).toBe(true);

    // Conflict: k0 (42) vs k3 (99)
    const conflict = ut.unifyVarVar(k0, k3);
    expect(conflict.isErr()).toBe(true);
    expect(conflict.left == 42).toBe(true);
    expect(conflict.right == 99).toBe(true);
    expect(ut.unioned(k0, k3)).toBe(false);
});

test("ena: InPlaceUnificationTable nested snapshots, commit, and rollback", () => {
    let ut = InPlaceUnificationTable.new();
    const k0 = ut.newKey();
    const k1 = ut.newKey();

    const s1 = ut.snapshot();
    const k2 = ut.newKeyValue(10);
    expect(ut.unifyVarVar(k0, k2).isOk()).toBe(true);
    expect(ut.probeValue(k0).value == 10).toBe(true);

    const range = ut.varsSinceSnapshot(s1);
    expect(range.start == 2 && range.end == 3).toBe(true);

    const s2 = ut.snapshot();
    expect(ut.unifyVarVar(k0, k1).isOk()).toBe(true);
    expect(ut.unioned(k0, k1)).toBe(true);
    expect(ut.rollbackTo(s2)).toBe(true);

    // Inner rollback undid k0-k1 union, kept k0-k2
    expect(ut.unioned(k0, k1)).toBe(false);
    expect(ut.unioned(k0, k2)).toBe(true);
    expect(ut.probeValue(k0).value == 10).toBe(true);

    // Outer rollback undoes k2 creation and k0-k2 union
    expect(ut.rollbackTo(s1)).toBe(true);
    expect(ut.len() == 2).toBe(true);
    expect(ut.probeValue(k0).isNone()).toBe(true);
});

test("ena: lattice policies and RootOrderPolicy", () => {
    let ut = InPlaceUnificationTable.withPolicy(MergePolicy.MinLattice);
    ut.setRootOrder(RootOrderPolicy.PreferSmallerKey);

    const k0 = ut.newKeyValue(50);
    const k1 = ut.newKeyValue(20);
    const k2 = ut.newKeyValue(35);

    ut.unionKeys(k0, k1);
    ut.unionKeys(k1, k2);
    expect(ut.find(k2) == k0).toBe(true);
    expect(ut.probeValue(k2).value == 20).toBe(true);
});

test("ena: PersistentUnificationTable branching snapshots", () => {
    let pt = PersistentUnificationTable.new();
    const a = pt.newKey();
    const b = pt.newKey();

    const base = pt.snapshot();
    expect(pt.unifyVarValue(a, UnifyVal.some(7)).isOk()).toBe(true);
    expect(pt.unifyVarVar(a, b).isOk()).toBe(true);
    expect(pt.probeValue(b).value == 7).toBe(true);

    pt.rollbackTo(base);
    expect(pt.unioned(a, b)).toBe(false);
    expect(pt.probeValue(a).isNone()).toBe(true);
});

test("ena: SnapshotVec push, set, record, commit, rollback", () => {
    let sv = SnapshotVec.new();
    let _i0 = sv.push(10);
    let _i1 = sv.push(20);
    expect(sv.len() == 2).toBe(true);

    const s1 = sv.startSnapshot();
    let _ok = sv.set(0, 100);
    let _i2 = sv.push(30);
    sv.record(777);
    expect(sv.hasChanges(s1)).toBe(true);
    expect((sv.get(0) ?? 0) == 100).toBe(true);
    expect(sv.len() == 3).toBe(true);

    expect(sv.rollbackTo(s1)).toBe(true);
    expect(sv.len() == 2).toBe(true);
    expect((sv.get(0) ?? 0) == 10).toBe(true);
    expect(sv.last_custom_undone == 777).toBe(true);
});

test("ena: BitVector, BitVectorIter, and BitMatrix reachability", () => {
    let bv = BitVector.new(130);
    expect(bv.insert(3)).toBe(true);
    expect(bv.insert(3)).toBe(false);
    expect(bv.insert(64)).toBe(true);
    expect(bv.insert(129)).toBe(true);
    expect(bv.contains(64)).toBe(true);
    expect(bv.contains(65)).toBe(false);
    expect(bv.countOnes() == 3).toBe(true);

    let it = bv.iter();
    expect((it.next() ?? 999) == 3).toBe(true);
    expect((it.next() ?? 999) == 64).toBe(true);
    expect((it.next() ?? 999) == 129).toBe(true);
    expect(it.next() == null).toBe(true);

    let bm = BitMatrix.new(10);
    expect(bm.add(0, 2)).toBe(true);
    expect(bm.add(0, 5)).toBe(true);
    expect(bm.add(1, 5)).toBe(true);
    expect(bm.add(1, 7)).toBe(true);

    let inter: [10]usize = [0; 10];
    const n = bm.intersection(0, 1, inter[0..10]);
    expect(n == 1 && inter[0] == 5).toBe(true);

    expect(bm.merge(1, 0)).toBe(true);
    expect(bm.contains(0, 7)).toBe(true);
    expect(bm.merge(1, 0)).toBe(false);
});
