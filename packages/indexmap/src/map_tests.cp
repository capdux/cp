// Source: crates.io/indexmap (https://github.com/indexmap-rs/indexmap)
// Comprehensive `IndexMap` parity test & invariant verification suite
// ported 1:1 from Rust `indexmap-2.14.2/src/map/tests.rs`.

import { Vec } from "cap:collections";
import {
    Bucket,
    BuildHasherDefault,
    CmpOrdering,
    GetDisjointMutError,
    KeyValuePair,
    RandomState,
    RangeSpec,
    cmpI64,
    cmpString,
    cmpU64,
    eqI64,
    eqString,
    eqU64,
} from "./util.cp";
import {
    IndexMap,
    fnvHashU64,
    indexMapWithCapacity,
    newIndexMap,
    randomHashString,
    randomHashU64,
} from "./map.cp";
import { mapApplyDisjointIndicesMut, mapMutateKeyAt, mapRetain2 } from "./map_mutable.cp";
import { mapRawEntryMutV1, mapRawEntryV1 } from "./map_raw_entry.cp";
import {
    Unstructured,
    arbitraryIndexMapU64,
    borshDeserializeMapU64,
    borshSerializeMapU64,
    serdeDeserializeMapU64,
    serdeSeqDeserializeMapU64,
    serdeSeqSerializeMapU64,
    serdeSerializeMapU64,
} from "./serde_ext.cp";
import { mapParEq, mapParIter, mapParKeys, mapParSortBy, mapParValues } from "./rayon_ext.cp";
import {
    indexmapEmpty,
    indexmapStr,
    indexmapU64,
    indexmapWithDefaultU64,
    moveIndexOobCheck,
} from "./macros.cp";

/// Compile-time feature gate mirroring Cargo `std` feature.
const FEATURE_STD: bool = true;
/// Compile-time feature gate mirroring Cargo `serde` feature.
const FEATURE_SERDE: bool = true;
/// Compile-time feature gate mirroring Cargo `borsh` feature.
const FEATURE_BORSH: bool = true;
/// Compile-time feature gate mirroring Cargo `rayon` feature.
const FEATURE_RAYON: bool = true;
/// Compile-time feature gate mirroring Cargo `arbitrary` feature.
const FEATURE_ARBITRARY: bool = true;

/// Summary of `IndexMap` parity self-test execution.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MapTestReport {
    /// Total number of test cases executed.
    pub total: usize,
    /// Number of test cases that passed all assertions.
    pub passed: usize,
    /// Number of test cases that failed.
    pub failed: usize,

    /// Construct a fresh report.
    pub static fn new(): MapTestReport {
        return MapTestReport{ total: 0, passed: 0, failed: 0 };
    }

    /// Record a test case result.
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

fn cmpBucketKeyU64(a: Bucket<u64, i64>, b: Bucket<u64, i64>): CmpOrdering {
    return cmpU64(a.key, b.key);
}

fn cmpBucketValI64(a: Bucket<u64, i64>, b: Bucket<u64, i64>): CmpOrdering {
    return cmpI64(a.value, b.value);
}

fn keepEvenKeyU64(k: u64, v: i64): bool {
    * = v;
    return (k & 1) == 0;
}

fn keepPositiveVal(k: u64, v: i64): bool {
    * = k;
    return v > 0;
}

fn addTenToVal(v: *i64) {
    v.* = v.* + 10;
}

fn doubleValWithKey(k: u64, v: *i64) {
    * = k;
    v.* = v.* * 2;
}

fn predKeyIs20(k: u64): bool {
    return k == 20;
}

fn extractValI64(k: u64, v: i64): i64 {
    * = k;
    return v;
}

fn predKeyLessThan30(k: u64, v: i64): bool {
    * = v;
    return k < 30;
}

fn retainEvenMut2(k: *u64, v: *i64): bool {
    v.* = v.* + 1;
    return (k.* & 1) == 0;
}

fn addIdxToVal(idx: usize, v: *i64) {
    v.* = v.* + (idx as i64);
}

/// Test 1: Basic `new`, `insert`, `insert_full`, overwrite preserves insertion order.
@cfg(FEATURE_STD)
pub fn testMapBasicInsertOrder(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    if (!m.isEmpty() || m.len() != 0) {
        return false;
    }
    let r1 = m.insertFull(30, 300);
    let r2 = m.insertFull(10, 100);
    let r3 = m.insertFull(20, 200);
    if (r1.index != 0 || r1.previous != null) {
        return false;
    }
    if (r2.index != 1 || r2.previous != null) {
        return false;
    }
    if (r3.index != 2 || r3.previous != null) {
        return false;
    }
    let r_upd = m.insertFull(10, 111);
    if (r_upd.index != 1 || (r_upd.previous ?? -1) != 100) {
        return false;
    }
    if (m.len() != 3) {
        return false;
    }
    if ((m.get(10) ?? -1) != 111) {
        return false;
    }
    if ((m.getIndexOf(20) ?? 99) != 2) {
        return false;
    }
    if (m.containsKey(999)) {
        return false;
    }
    let first = m.first();
    let last = m.last();
    if (first == null || last == null) {
        return false;
    }
    if ((first ?? KeyValuePair<u64, i64>.new(0, 0)).key != 30) {
        return false;
    }
    if ((last ?? KeyValuePair<u64, i64>.new(0, 0)).key != 20) {
        return false;
    }
    return true;
}

/// Test 2: Growth, rehashing, `reserve`, `try_reserve`, `shrink_to`, `clear`, `truncate`.
@cfg(FEATURE_STD)
pub fn testMapGrowthAndCapacity(): bool {
    let m = IndexMap<u64, i64, RandomState>.withCapacityAndHasher(4, RandomState.new(), randomHashU64, eqU64);
    if (m.capacity() < 4) {
        return false;
    }
    let i: u64 = 0;
    while (i < 128) {
        * = m.insert(i * 3, (i as i64) * 10);
        i += 1;
    }
    if (m.len() != 128) {
        return false;
    }
    let j: u64 = 0;
    while (j < 128) {
        if ((m.get(j * 3) ?? -1) != (j as i64) * 10) {
            return false;
        }
        j += 1;
    }
    let err_ok = m.tryReserve(64);
    if (err_ok != null) {
        return false;
    }
    let err_ovf = m.tryReserve(0x7FFF_FFFF_FFFF_FFFF);
    if (err_ovf == null) {
        return false;
    }
    m.truncate(16);
    if (m.len() != 16) {
        return false;
    }
    if (m.containsKey(16 * 3)) {
        return false;
    }
    if (!m.containsKey(15 * 3)) {
        return false;
    }
    m.shrinkToFit();
    if (m.len() != 16) {
        return false;
    }
    m.clear();
    if (!m.isEmpty()) {
        return false;
    }
    return true;
}

/// Test 3: `swap_remove`, `swap_remove_entry`, `swap_remove_full`, `swap_remove_index`, `pop`.
@cfg(FEATURE_STD)
pub fn testMapSwapRemoveAndPop(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    * = m.insert(1, 10);
    * = m.insert(2, 20);
    * = m.insert(3, 30);
    * = m.insert(4, 40);

    let removed = m.swapRemoveFull(2);
    if (removed == null) {
        return false;
    }
    if (m.len() != 3) {
        return false;
    }
    // Element 4 should now occupy index 1
    if ((m.getIndexOf(4) ?? 99) != 1) {
        return false;
    }
    if ((m.get(4) ?? -1) != 40) {
        return false;
    }
    let popped = m.pop();
    if (popped == null) {
        return false;
    }
    if ((popped ?? KeyValuePair<u64, i64>.new(0, 0)).key != 3) {
        return false;
    }
    let by_idx = m.swapRemoveIndex(0);
    if (by_idx == null) {
        return false;
    }
    if ((by_idx ?? KeyValuePair<u64, i64>.new(0, 0)).key != 1) {
        return false;
    }
    if (m.len() != 1 || (m.get(4) ?? -1) != 40) {
        return false;
    }
    return true;
}

/// Test 4: `shift_remove`, `shift_remove_index`, `shift_insert`, `insert_before`, `insert_sorted`.
@cfg(FEATURE_STD)
pub fn testMapShiftOpsAndInsertSorted(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    * = m.insert(10, 1);
    * = m.insert(20, 2);
    * = m.insert(30, 3);
    * = m.insert(40, 4);

    let v = m.shiftRemove(20);
    if ((v ?? -1) != 2 || m.len() != 3) {
        return false;
    }
    // Order must remain [10, 30, 40]
    if ((m.getIndexOf(10) ?? 99) != 0) {
        return false;
    }
    if ((m.getIndexOf(30) ?? 99) != 1) {
        return false;
    }
    if ((m.getIndexOf(40) ?? 99) != 2) {
        return false;
    }
    // Insert 25 at index 1 -> [10, 25, 30, 40]
    let prev = m.shiftInsert(1, 25, 250);
    if (prev != null || (m.getIndexOf(25) ?? 99) != 1) {
        return false;
    }
    // Insert sorted 35 -> index 3 -> [10, 25, 30, 35, 40]
    let sr = m.insertSorted(35, 350, cmpU64);
    if (sr.index != 3 || sr.previous != null) {
        return false;
    }
    // insertBefore index 1 with key 5 -> [10, 5, 25, 30, 35, 40]
    let ib = m.insertBefore(1, 5, 50);
    if (ib.index != 1 || ib.previous != null) {
        return false;
    }
    return m.len() == 6;
}

/// Test 5: `move_index`, `move_index_oob_check`, `swap_indices`, `reverse`.
@cfg(FEATURE_STD)
pub fn testMapReorderAndMoveIndexOob(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    * = m.insert(1, 10);
    * = m.insert(2, 20);
    * = m.insert(3, 30);
    * = m.insert(4, 40);

    // Migrated `move_index_oob!` checks
    if (!moveIndexOobCheck(*m, 4, 0)) {
        return false;
    }
    if (!moveIndexOobCheck(*m, 0, 4)) {
        return false;
    }
    if (!moveIndexOobCheck(*m, 0, 3)) {
        return false;
    }
    // After moving 0 -> 3: [2, 3, 4, 1]
    if ((m.getIndexOf(1) ?? 99) != 3 || (m.getIndexOf(2) ?? 99) != 0) {
        return false;
    }
    if (!m.swapIndices(0, 2)) {
        return false;
    }
    // Now [4, 3, 2, 1]
    m.reverse();
    // Now [1, 2, 3, 4]
    if ((m.getIndexOf(1) ?? 99) != 0 || (m.getIndexOf(4) ?? 99) != 3) {
        return false;
    }
    return true;
}

/// Test 6: `sort_by`, `sort_unstable_by`, `binary_search_keys`, `binary_search_by_key`, `partition_point`.
@cfg(FEATURE_STD)
pub fn testMapSortingAndBinarySearch(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    * = m.insert(40, 400);
    * = m.insert(10, 100);
    * = m.insert(30, 300);
    * = m.insert(20, 200);

    m.sortBy(cmpBucketKeyU64);
    if ((m.getIndexOf(10) ?? 99) != 0 || (m.getIndexOf(40) ?? 99) != 3) {
        return false;
    }
    let bs_hit = m.binarySearchKeys(30, cmpU64);
    if (!bs_hit.found || bs_hit.index != 2) {
        return false;
    }
    let bs_miss = m.binarySearchKeys(25, cmpU64);
    if (bs_miss.found || bs_miss.index != 2) {
        return false;
    }
    let bs_val = m.binarySearchByKey(200, extractValI64);
    if (!bs_val.found || bs_val.index != 1) {
        return false;
    }
    let pp = m.partitionPoint(predKeyLessThan30);
    if (pp != 2) {
        return false;
    }
    m.sortUnstableBy(cmpBucketValI64);
    return (m.getIndexOf(10) ?? 99) == 0 && (m.getIndexOf(40) ?? 99) == 3;
}

/// Test 7: `Entry` API (`entry`, `orInsert`, `andModify`, `OccupiedEntry`, `VacantEntry`, `IndexedEntry`).
@cfg(FEATURE_STD)
pub fn testMapEntryApi(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    let e1 = m.entry(10);
    if (!e1.isVacant()) {
        return false;
    }
    let idx1 = e1.orInsert(*m.core, 100);
    if (idx1 != 0 || (m.get(10) ?? -1) != 100) {
        return false;
    }
    let e2 = m.entry(10);
    if (!e2.isOccupied()) {
        return false;
    }
    * = e2.andModify(*m.core, addTenToVal);
    if ((m.get(10) ?? -1) != 110) {
        return false;
    }
    if (ie := m.getIndexEntry(0)) {
        let old = ie.insert(*m.core, 222);
        if (old != 110) {
            return false;
        }
    } else {
        return false;
    }
    return (m.get(10) ?? -1) == 222;
}

/// Test 8: `retain`, `drain`, `extract_if`, `splice`, `split_off`.
@cfg(FEATURE_STD)
pub fn testMapRetainDrainSpliceSplitOff(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    let i: u64 = 0;
    while (i < 10) {
        * = m.insert(i, (i as i64) * 10);
        i += 1;
    }
    m.retain(keepEvenKeyU64);
    // Keys left: [0, 2, 4, 6, 8]
    if (m.len() != 5) {
        return false;
    }
    let right = m.splitOff(3);
    // m: [0, 2, 4], right: [6, 8]
    if (m.len() != 3 || right.len() != 2) {
        return false;
    }
    let drained = m.drain(RangeSpec.range(1, 2));
    let dvec = drained.collectVec();
    if (dvec.len != 1 || dvec.get(0).key != 2 || m.len() != 2) {
        return false;
    }
    let repl: [2]KeyValuePair<u64, i64> = [
        KeyValuePair<u64, i64>.new(100, 1000),
        KeyValuePair<u64, i64>.new(200, 2000),
    ];
    let sp = m.splice(RangeSpec.range(1, 2), repl[0..2]);
    let svec = sp.collectVec();
    if (svec.len != 1 || svec.get(0).key != 4 || m.len() != 3) {
        return false;
    }
    let ex = m.extractIf(RangeSpec.full());
    let extracted = ex.collectVec(*m.core, keepPositiveVal);
    if (extracted.len != 2 || m.len() != 1) {
        return false;
    }
    return true;
}

/// Test 9: `get_disjoint_indices`, `get_disjoint_keys`, `MutableKeys`, `RawEntryApiV1`.
@cfg(FEATURE_STD)
pub fn testMapDisjointMutableAndRawEntry(): bool {
    let m = IndexMap<u64, i64, RandomState>.withHasher(RandomState.new(), randomHashU64, eqU64);
    * = m.insert(10, 100);
    * = m.insert(20, 200);
    * = m.insert(30, 300);

    let ok_idx: [2]usize = [0, 2];
    let dres = m.getDisjointIndices(ok_idx[0..2]);
    if (!dres.isOk() || dres.entries.len != 2) {
        return false;
    }
    let dup_idx: [2]usize = [1, 1];
    let derr = m.getDisjointIndices(dup_idx[0..2]);
    if (derr.isOk() || (derr.err ?? GetDisjointMutError.IndexOutOfBounds) != GetDisjointMutError.OverlappingIndices) {
        return false;
    }
    let apply_err = mapApplyDisjointIndicesMut(*m, ok_idx[0..2], addIdxToVal);
    if (apply_err != null) {
        return false;
    }
    let rb = mapRawEntryV1(m);
    let h20 = m.hashKey(20).get();
    let found_raw = rb.fromHash(m, h20, predKeyIs20);
    if (found_raw == null) {
        return false;
    }
    mapRetain2(*m, retainEvenMut2);
    return m.len() == 3;
}

/// Test 10: `serde`, `serde_seq`, `borsh`, `arbitrary`, `rayon`, and `indexmap!` / `indexmap_with_default!` macros.
@cfg(FEATURE_STD)
pub fn testMapSerdeBorshRayonAndMacros(): bool {
    let pairs: [3]KeyValuePair<u64, i64> = [
        KeyValuePair<u64, i64>.new(5, 50),
        KeyValuePair<u64, i64>.new(2, 20),
        KeyValuePair<u64, i64>.new(8, 80),
    ];
    let m = indexmapU64(pairs[0..3]);
    if (m.len() != 3) {
        return false;
    }
    let m_def = indexmapWithDefaultU64(pairs[0..3]);
    if (m_def.len() != 3) {
        return false;
    }
    // Serde round-trip
    let evs = serdeSerializeMapU64(m);
    let decoded = serdeDeserializeMapU64(evs.asSlice());
    if (!decoded.isOk()) {
        return false;
    }
    // serde_seq round-trip
    let seq_evs = serdeSeqSerializeMapU64(m);
    let seq_dec = serdeSeqDeserializeMapU64(seq_evs.asSlice());
    if (!seq_dec.isOk()) {
        return false;
    }
    // Borsh round-trip
    let bytes = borshSerializeMapU64(m);
    let bdec = borshDeserializeMapU64(bytes.asSlice());
    if (!bdec.isOk()) {
        return false;
    }
    // Rayon par_iter + par_sort
    let pit = mapParIter(m);
    if (pit.len() != 3) {
        return false;
    }
    mapParSortBy(*m, cmpBucketKeyU64);
    if ((m.getIndexOf(2) ?? 99) != 0) {
        return false;
    }
    // Arbitrary generator
    let seed: [24]u8 = [1; 24];
    let u = Unstructured.new(seed[0..24]);
    let am = arbitraryIndexMapU64(*u);
    if (am.len() != 1) {
        return false;
    }
    return true;
}

/// Run the full `IndexMap` parity test suite and return a `MapTestReport`.
@cfg(FEATURE_STD)
pub fn runMapParityTests(): MapTestReport {
    let rep = MapTestReport.new();
    rep.record(testMapBasicInsertOrder());
    rep.record(testMapGrowthAndCapacity());
    rep.record(testMapSwapRemoveAndPop());
    rep.record(testMapShiftOpsAndInsertSorted());
    rep.record(testMapReorderAndMoveIndexOob());
    rep.record(testMapSortingAndBinarySearch());
    rep.record(testMapEntryApi());
    rep.record(testMapRetainDrainSpliceSplitOff());
    rep.record(testMapDisjointMutableAndRawEntry());
    rep.record(testMapSerdeBorshRayonAndMacros());
    return rep;
}
