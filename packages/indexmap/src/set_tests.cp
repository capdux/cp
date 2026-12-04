// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Comprehensive `IndexSet` parity test & invariant verification suite
// ported 1:1 from Rust `indexmap-2.14.2/src/set/tests.rs`.

import { Vec } from "cap:collections";
import {
    Bucket,
    CmpOrdering,
    RandomState,
    RangeSpec,
    cmpU64,
    eqString,
    eqU64,
} from "./util.cp";
import { randomHashString, randomHashU64 } from "./map.cp";
import { IndexSet, indexSetWithCapacity, newIndexSet } from "./set.cp";
import { setMutateValueAt, setRetain2 } from "./set_mutable.cp";
import {
    Unstructured,
    arbitraryIndexSetU64,
    borshDeserializeSetU64,
    borshSerializeSetU64,
    serdeDeserializeSetU64,
    serdeSerializeSetU64,
} from "./serde_ext.cp";
import {
    ParDifference,
    ParIntersection,
    ParSymmetricDifference,
    ParUnion,
    setParEq,
    setParIter,
    setParSortBy,
} from "./rayon_ext.cp";
import { indexsetStr, indexsetU64, indexsetWithDefaultU64 } from "./macros.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;

/// Summary of `IndexSet` parity self-test execution.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SetTestReport {
    /// Total number of test cases executed.
    pub total: usize,
    /// Number of test cases that passed.
    pub passed: usize,
    /// Number of test cases that failed.
    pub failed: usize,

    /// Construct a fresh report.
    pub static fn new(): SetTestReport {
        return SetTestReport{ total: 0, passed: 0, failed: 0 };
    }

    /// Record a test case outcome.
    pub fn record(*_, ok: bool) {
        _.total += 1;
        if (ok) {
            _.passed += 1;
        } else {
            _.failed += 1;
        }
    }

    /// Return `true` if every recorded test passed.
    pub fn allPassed(): bool {
        return _.failed == 0 && _.total > 0;
    }
}

fn cmpSetBucketU64(a: Bucket<u64, u8>, b: Bucket<u64, u8>): CmpOrdering {
    return cmpU64(a.key, b.key);
}

fn keepOddU64(v: u64): bool {
    return (v & 1) == 1;
}

fn keepLessThan50(v: u64): bool {
    return v < 50;
}

fn predLessThan30(v: u64): bool {
    return v < 30;
}

fn extractU64AsI64(v: u64): i64 {
    return v as i64;
}

fn keepMultipleOf10Mut(v: *u64): bool {
    return (v.* % 10) == 0;
}

/// Test 1: Basic `IndexSet` insertion order, deduplication, `first`, `last`, `getIndex`.
@cfg(FEATURE_STD)
pub fn testSetBasicOrder(): bool {
    let s = IndexSet<u64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    if (!s.isEmpty() || s.len() != 0) {
        return false;
    }
    if (!s.insert(30) || !s.insert(10) || !s.insert(20)) {
        return false;
    }
    if (s.insert(10)) {
        return false;
    }
    if (s.len() != 3) {
        return false;
    }
    if ((s.first() ?? 0) != 30 || (s.last() ?? 0) != 20) {
        return false;
    }
    if ((s.getIndexOf(10) ?? 99) != 1 || !s.contains(20) || s.contains(99)) {
        return false;
    }
    let rf = s.replaceFull(10);
    if (rf.index != 1 || (rf.previous ?? 0) != 10) {
        return false;
    }
    return true;
}

/// Test 2: `swap_remove`, `swap_take`, `shift_remove`, `shift_take`, `pop`, `replace_index`.
@cfg(FEATURE_STD)
pub fn testSetRemovalsAndReplace(): bool {
    let s = IndexSet<u64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    let vals: [5]u64 = [10, 20, 30, 40, 50];
    s.extendSlice(vals[0..5]);
    if (s.len() != 5) {
        return false;
    }
    // swap_take(20) swaps 50 into index 1 -> [10, 50, 30, 40]
    if ((s.swapTake(20) ?? 0) != 20 || (s.getIndexOf(50) ?? 99) != 1) {
        return false;
    }
    // shift_take(30) preserves order -> [10, 50, 40]
    if ((s.shiftTake(30) ?? 0) != 30 || (s.getIndexOf(40) ?? 99) != 2) {
        return false;
    }
    // pop() -> 40 -> [10, 50]
    if ((s.pop() ?? 0) != 40 || s.len() != 2) {
        return false;
    }
    // replace_index(1, 99) -> [10, 99]
    if ((s.replaceIndex(1, 99) ?? 0) != 50) {
        return false;
    }
    return s.contains(99) && !s.contains(50);
}

/// Test 3: Set algebra (`difference`, `intersection`, `symmetricDifference`, `unionWith`,
/// `isDisjoint`, `isSubset`, `isSuperset`, `bitOr`, `bitAnd`, `bitXor`, `subSet`).
@cfg(FEATURE_STD)
pub fn testSetAlgebraAndPredicates(): bool {
    let a_vals: [4]u64 = [1, 2, 3, 4];
    let b_vals: [4]u64 = [3, 4, 5, 6];
    let a = indexsetU64(a_vals[0..4]);
    let b = indexsetU64(b_vals[0..4]);

    if (a.isDisjoint(b) || a.isSubset(b) || a.isSuperset(b)) {
        return false;
    }
    let diff = a.difference(b).collectVec();
    if (diff.len != 2 || diff.get(0) != 1 || diff.get(1) != 2) {
        return false;
    }
    let inter = a.intersection(b).collectVec();
    if (inter.len != 2 || inter.get(0) != 3 || inter.get(1) != 4) {
        return false;
    }
    let sym = a.symmetricDifference(b).collectVec();
    if (sym.len != 4) {
        return false;
    }
    let uni = a.unionWith(b).collectVec();
    if (uni.len != 6) {
        return false;
    }
    let u_set = a.bitOr(b);
    let i_set = a.bitAnd(b);
    let x_set = a.bitXor(b);
    let d_set = a.subSet(b);
    if (u_set.len() != 6 || i_set.len() != 2 || x_set.len() != 4 || d_set.len() != 2) {
        return false;
    }
    if (!i_set.isSubset(a) || !a.isSuperset(i_set) || !d_set.isDisjoint(b)) {
        return false;
    }
    return true;
}

/// Test 4: Sorting, binary search, partition point, `insertSorted`, `moveIndex`, `reverse`, `SetSlice`.
@cfg(FEATURE_STD)
pub fn testSetSortBinarySearchAndSlice(): bool {
    let s = IndexSet<u64, RandomState>.withCapacityAndHasher(8, RandomState.new(), randomHashU64, eqU64);
    let vals: [4]u64 = [40, 10, 30, 20];
    s.extendSlice(vals[0..4]);

    s.sortBy(cmpSetBucketU64);
    let bs = s.binarySearch(30, cmpU64);
    if (!bs.found || bs.index != 2) {
        return false;
    }
    let bsk = s.binarySearchByKey(20, extractU64AsI64);
    if (!bsk.found || bsk.index != 1) {
        return false;
    }
    let pp = s.partitionPoint(predLessThan30);
    if (pp != 2) {
        return false;
    }
    let isr = s.insertSorted(25, cmpU64);
    if (!isr.inserted || isr.index != 2) {
        return false;
    }
    let sl = s.asSlice();
    if (sl.len() != 5 || (sl.indexUsize(2) ?? 0) != 25) {
        return false;
    }
    let sub = sl.indexRange(1, 4);
    if (sub == null) {
        return false;
    }
    s.reverse();
    return (s.first() ?? 0) == 40 && (s.last() ?? 0) == 10;
}

/// Test 5: `retain`, `drain`, `extractIf`, `splice`, `splitOff`, `MutableValues`.
@cfg(FEATURE_STD)
pub fn testSetRetainDrainSpliceAndMutable(): bool {
    let s = IndexSet<u64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    let i: u64 = 1;
    while (i <= 10) {
        * = s.insert(i);
        i += 1;
    }
    s.retain(keepOddU64);
    // [1, 3, 5, 7, 9]
    if (s.len() != 5) {
        return false;
    }
    let right = s.splitOff(3);
    // s: [1, 3, 5], right: [7, 9]
    if (s.len() != 3 || right.len() != 2) {
        return false;
    }
    let dr = s.drain(RangeSpec.range(0, 1)).collectVec();
    if (dr.len != 1 || dr.get(0) != 1 || s.len() != 2) {
        return false;
    }
    let repl: [2]u64 = [20, 30];
    let sp = s.splice(RangeSpec.range(1, 2), repl[0..2]).collectVec();
    if (sp.len != 1 || sp.get(0) != 5 || s.len() != 3) {
        return false;
    }
    setRetain2(*s, keepMultipleOf10Mut);
    // [20, 30]
    if (s.len() != 2) {
        return false;
    }
    let ex = s.extractIf(RangeSpec.full());
    let ev = ex.collectVec(*s.map.core, keepLessThan50);
    return ev.len == 2 && s.isEmpty();
}

/// Test 6: `serde`, `borsh`, `arbitrary`, `rayon`, and `indexset!` / `indexset_with_default!`.
@cfg(FEATURE_STD)
pub fn testSetSerdeBorshRayonAndMacros(): bool {
    let vals: [3]u64 = [30, 10, 20];
    let s = indexsetU64(vals[0..3]);
    let s_def = indexsetWithDefaultU64(vals[0..3]);
    if (s.len() != 3 || s_def.len() != 3) {
        return false;
    }
    // Serde round-trip
    let evs = serdeSerializeSetU64(s);
    let decoded = serdeDeserializeSetU64(evs.asSlice());
    if (!decoded.isOk()) {
        return false;
    }
    // Borsh round-trip
    let bytes = borshSerializeSetU64(s);
    let bdec = borshDeserializeSetU64(bytes.asSlice());
    if (!bdec.isOk()) {
        return false;
    }
    // Rayon par_iter + set ops
    let pit = setParIter(s);
    if (pit.len() != 3) {
        return false;
    }
    let b_vals: [2]u64 = [20, 40];
    let b = indexsetU64(b_vals[0..2]);
    let p_diff = ParDifference<u64, RandomState, RandomState>.new(s.cloneSet(), b.cloneSet()).collectVec();
    let p_inter = ParIntersection<u64, RandomState, RandomState>.new(s.cloneSet(), b.cloneSet()).collectVec();
    let p_sym = ParSymmetricDifference<u64, RandomState, RandomState>.new(s.cloneSet(), b.cloneSet()).collectVec();
    let p_uni = ParUnion<u64, RandomState, RandomState>.new(s.cloneSet(), b.cloneSet()).collectVec();
    if (p_diff.len != 2 || p_inter.len != 1 || p_sym.len != 3 || p_uni.len != 4) {
        return false;
    }
    setParSortBy(*s, cmpSetBucketU64);
    if ((s.first() ?? 0) != 10) {
        return false;
    }
    // Arbitrary generator
    let seed: [16]u8 = [1; 16];
    let u = Unstructured.new(seed[0..16]);
    let aset = arbitraryIndexSetU64(*u);
    return aset.len() == 1;
}

/// Run the full `IndexSet` parity test suite and return a `SetTestReport`.
@cfg(FEATURE_STD)
pub fn runSetParityTests(): SetTestReport {
    let rep = SetTestReport.new();
    rep.record(testSetBasicOrder());
    rep.record(testSetRemovalsAndReplace());
    rep.record(testSetAlgebraAndPredicates());
    rep.record(testSetSortBinarySearchAndSlice());
    rep.record(testSetRetainDrainSpliceAndMutable());
    rep.record(testSetSerdeBorshRayonAndMacros());
    return rep;
}
