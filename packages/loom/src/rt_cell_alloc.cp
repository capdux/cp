// packages/loom/src/rt_cell_alloc.cp — UnsafeCell data-race detector, allocation leak tracker, and lazy statics
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/cell.rs, src/rt/alloc.rs, src/rt/lazy_static.rs)

import { CpVec } from "cap:col";
import { VersionVec, Location } from "./rt_vv.cp";
import { ThreadSet } from "./rt_thread.cp";

/// Describes a detected data race on a `loom::cell::UnsafeCell`.
pub struct DataRaceReport {
    pub detected: bool;
    pub reader_tid: usize;
    pub writer_tid: usize;
    pub message: string;
    pub location: Location;

    pub static fn none(): DataRaceReport {
        return DataRaceReport {
            detected: false,
            reader_tid: 0,
            writer_tid: 0,
            message: "",
            location: Location.unknown(),
        };
    }

    pub static fn race(reader_tid: usize, writer_tid: usize, message: string, loc: Location): DataRaceReport {
        return DataRaceReport {
            detected: true,
            reader_tid: reader_tid,
            writer_tid: writer_tid,
            message: message,
            location: loc,
        };
    }
}

/// Tracks causal read and write vector clocks for an `UnsafeCell` to detect C11 data races.
/// Ported 1:1 from `loom/src/rt/cell.rs::Cell`.
pub struct RtCell {
    pub read_access: VersionVec;
    pub write_access: VersionVec;
    pub active_readers: usize;
    pub active_writers: usize;
    pub last_writer_tid: usize;
    pub last_reader_tid: usize;
    pub last_race: DataRaceReport;

    pub static fn new(threads: *ThreadSet): RtCell {
        let tid = threads.activeId();
        let vv = threads.threads.data[tid].causality.clone();
        return RtCell {
            read_access: vv.clone(),
            write_access: vv,
            active_readers: 0,
            active_writers: 0,
            last_writer_tid: tid,
            last_reader_tid: tid,
            last_race: DataRaceReport.none(),
        };
    }

    pub static fn empty(): RtCell {
        return RtCell {
            read_access: VersionVec.new(),
            write_access: VersionVec.new(),
            active_readers: 0,
            active_writers: 0,
            last_writer_tid: 0,
            last_reader_tid: 0,
            last_race: DataRaceReport.none(),
        };
    }

    /// Starts a shared read access. Detects write-read data races if a previous write
    /// does not causally happen-before the active thread, or if a writer is currently active.
    pub fn startRead(*_, threads: *ThreadSet, loc: Location): DataRaceReport {
        let tid = threads.activeId();
        let cur_vv = threads.stepActive();

        if (_.active_writers > 0) {
            let rep = DataRaceReport.race(tid, _.last_writer_tid, "concurrent read while mutable borrow is active", loc);
            _.last_race = rep;
            return rep;
        }
        if (!_.write_access.happensBeforeOrEq(cur_vv)) {
            let rep = DataRaceReport.race(tid, _.last_writer_tid, "unsynchronized read racing with prior write", loc);
            _.last_race = rep;
            return rep;
        }

        _.active_readers += 1;
        _.last_reader_tid = tid;
        _.read_access.join(cur_vv);
        return DataRaceReport.none();
    }

    pub fn endRead(*_) {
        if (_.active_readers > 0) {
            _.active_readers -= 1;
        }
    }

    /// Starts an exclusive write access. Detects write-write and read-write data races
    /// if any prior read or write does not causally happen-before the active thread.
    pub fn startWrite(*_, threads: *ThreadSet, loc: Location): DataRaceReport {
        let tid = threads.activeId();
        let cur_vv = threads.stepActive();

        if (_.active_writers > 0) {
            let rep = DataRaceReport.race(tid, _.last_writer_tid, "concurrent mutable borrows of UnsafeCell", loc);
            _.last_race = rep;
            return rep;
        }
        if (_.active_readers > 0) {
            let rep = DataRaceReport.race(_.last_reader_tid, tid, "mutable borrow while shared read is active", loc);
            _.last_race = rep;
            return rep;
        }
        if (!_.write_access.happensBeforeOrEq(cur_vv)) {
            let rep = DataRaceReport.race(tid, _.last_writer_tid, "unsynchronized write racing with prior write", loc);
            _.last_race = rep;
            return rep;
        }
        if (!_.read_access.happensBeforeOrEq(cur_vv)) {
            let rep = DataRaceReport.race(_.last_reader_tid, tid, "unsynchronized write racing with prior read", loc);
            _.last_race = rep;
            return rep;
        }

        _.active_writers += 1;
        _.last_writer_tid = tid;
        _.write_access.join(cur_vv);
        return DataRaceReport.none();
    }

    pub fn endWrite(*_) {
        if (_.active_writers > 0) {
            _.active_writers -= 1;
        }
    }

    pub fn hasDetectedRace(): bool {
        return _.last_race.detected;
    }
}

/// Record for a tracked heap allocation inside a loom model execution.
/// Ported from `loom/src/rt/alloc.rs::Allocation`.
pub struct AllocationRecord {
    pub ptr_id: usize;
    pub size: usize;
    pub freed: bool;
    pub alloc_location: Location;
    pub free_location: Location;
}

/// Tracks allocations and deallocations per execution to detect memory leaks and double frees.
pub struct AllocTracker {
    pub records: CpVec<AllocationRecord>;
    pub double_free_count: usize;
    pub invalid_free_count: usize;

    pub static fn new(): AllocTracker {
        return AllocTracker {
            records: CpVec<AllocationRecord>.new(),
            double_free_count: 0,
            invalid_free_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.records.deinit();
    }

    pub fn reset(*_) {
        _.records.clear();
        _.double_free_count = 0;
        _.invalid_free_count = 0;
    }

    pub fn trackAlloc(*_, ptr_id: usize, size: usize, loc: Location) {
        _.records.push(AllocationRecord {
            ptr_id: ptr_id,
            size: size,
            freed: false,
            alloc_location: loc,
            free_location: Location.unknown(),
        });
    }

    /// Marks `ptr_id` as freed. Returns true on valid free, false on double-free or unknown pointer.
    pub fn trackDealloc(*_, ptr_id: usize, loc: Location): bool {
        let i: usize = 0;
        while (i < _.records.len) {
            if (_.records.data[i].ptr_id == ptr_id) {
                if (_.records.data[i].freed) {
                    _.double_free_count += 1;
                    return false;
                }
                _.records.data[i].freed = true;
                _.records.data[i].free_location = loc;
                return true;
            }
            i += 1;
        }
        _.invalid_free_count += 1;
        return false;
    }

    /// Returns the count of live (unfreed) allocations at the end of an execution.
    pub fn leakedCount(): usize {
        let leaks: usize = 0;
        let i: usize = 0;
        while (i < _.records.len) {
            if (!_.records.data[i].freed) {
                leaks += 1;
            }
            i += 1;
        }
        return leaks;
    }

    pub fn hasErrors(): bool {
        return _.leakedCount() > 0 || _.double_free_count > 0 || _.invalid_free_count > 0;
    }
}

/// Entry for per-execution resettable `loom::lazy_static!`.
/// Ported from `loom/src/rt/lazy_static.rs`.
pub struct StaticSlot {
    pub key_id: usize;
    pub value: i64;
    pub initialized: bool;
}

/// Per-execution lazy static registry that automatically resets between permutations.
pub struct LazyStaticSet {
    pub slots: CpVec<StaticSlot>;

    pub static fn new(): LazyStaticSet {
        return LazyStaticSet {
            slots: CpVec<StaticSlot>.new(),
        };
    }

    pub fn deinit(*_) {
        _.slots.deinit();
    }

    pub fn reset(*_) {
        _.slots.clear();
    }

    pub fn get(key_id: usize): i64? {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.data[i].key_id == key_id && _.slots.data[i].initialized) {
                return _.slots.data[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn getOrInit(*_, key_id: usize, init_val: i64): i64 {
        if (existing := _.get(key_id)) {
            return existing;
        }
        _.slots.push(StaticSlot {
            key_id: key_id,
            value: init_val,
            initialized: true,
        });
        return init_val;
    }
}
