// packages/loom/src/rt_vv.cp — Vector clocks (VersionVec), Access tracking, and Synchronize primitives
// Ported 1:1 from crates.io/loom@0.7.3 (src/rt/vv.rs, src/rt/access.rs, src/rt/synchronize.rs)

/// Maximum number of concurrent threads supported in a single loom execution.
pub const MAX_THREADS: usize = 5;

/// Maximum atomic store history length tracked per atomic location for C11 relaxed loads.
pub const MAX_ATOMIC_HISTORY: usize = 7;

/// Vector clock tracking causal happens-before relationships across up to `MAX_THREADS` threads.
/// Ported 1:1 from `loom/src/rt/vv.rs::VersionVec`.
pub struct VersionVec {
    pub versions: [5]u16;

    pub static fn new(): VersionVec {
        return VersionVec {
            versions: [0, 0, 0, 0, 0],
        };
    }

    pub static fn filled(v: u16): VersionVec {
        return VersionVec {
            versions: [v, v, v, v, v],
        };
    }

    pub fn clone(): VersionVec {
        return VersionVec {
            versions: [
                _.versions[0],
                _.versions[1],
                _.versions[2],
                _.versions[3],
                _.versions[4],
            ],
        };
    }

    /// Returns the logical timestamp for `thread_id`.
    pub fn get(thread_id: usize): u16 {
        if (thread_id >= MAX_THREADS) {
            return 0;
        }
        return _.versions[thread_id];
    }

    /// Sets the logical timestamp for `thread_id`.
    pub fn set(*_, thread_id: usize, val: u16) {
        if (thread_id < MAX_THREADS) {
            _.versions[thread_id] = val;
        }
    }

    /// Increments the logical timestamp for `thread_id` and returns the new value.
    pub fn inc(*_, thread_id: usize): u16 {
        if (thread_id < MAX_THREADS) {
            _.versions[thread_id] += 1;
            return _.versions[thread_id];
        }
        return 0;
    }

    /// Component-wise maximum (join): `self[i] = max(self[i], other[i])`.
    pub fn join(*_, other: VersionVec) {
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (other.versions[i] > _.versions[i]) {
                _.versions[i] = other.versions[i];
            }
            i += 1;
        }
    }

    /// Returns true if `self` causally happens-before or equals `other` (`forall i: self[i] <= other[i]`).
    pub fn happensBeforeOrEq(other: VersionVec): bool {
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (_.versions[i] > other.versions[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if `self` strictly happens-before `other`.
    pub fn happensBefore(other: VersionVec): bool {
        let strictly_less = false;
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (_.versions[i] > other.versions[i]) {
                return false;
            }
            if (_.versions[i] < other.versions[i]) {
                strictly_less = true;
            }
            i += 1;
        }
        return strictly_less;
    }

    /// Returns true if `self` and `other` are causally concurrent (neither happens-before the other).
    pub fn isConcurrentWith(other: VersionVec): bool {
        return !_.happensBeforeOrEq(other) && !other.happensBeforeOrEq(_);
    }

    /// Returns true if all entries in `self` equal those in `other`.
    pub fn equals(other: VersionVec): bool {
        let i: usize = 0;
        while (i < MAX_THREADS) {
            if (_.versions[i] != other.versions[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if `self[thread_id] >= other[thread_id]`.
    pub fn hasSeenThread(thread_id: usize, version: u16): bool {
        if (thread_id >= MAX_THREADS) {
            return false;
        }
        return _.versions[thread_id] >= version;
    }

    /// Resets all vector clock entries to zero.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < MAX_THREADS) {
            _.versions[i] = 0;
            i += 1;
        }
    }

    /// Returns the sum of all thread versions (total logical steps).
    pub fn totalSteps(): u32 {
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < MAX_THREADS) {
            sum += _.versions[i] as u32;
            i += 1;
        }
        return sum;
    }
}

/// Source location descriptor for DPOR diagnostics and leak tracking.
/// Ported from `loom/src/rt/location.rs`.
pub struct Location {
    pub file: string;
    pub line: u32;
    pub col: u32;

    pub static fn unknown(): Location {
        return Location { file: "<unknown>", line: 0, col: 0 };
    }

    pub static fn at(file: string, line: u32, col: u32): Location {
        return Location { file: file, line: line, col: col };
    }

    pub fn isKnown(): bool {
        return _.line > 0;
    }

    pub fn equals(other: Location): bool {
        return _.line == other.line && _.col == other.col && _.file == other.file;
    }
}

/// Records an access event with its DPOR vector clock and source location.
/// Ported from `loom/src/rt/access.rs::Access`.
pub struct Access {
    pub dpor_vv: VersionVec;
    pub location: Location;
    pub thread_id: usize;
    pub is_write: bool;

    pub static fn new(thread_id: usize, dpor_vv: VersionVec, location: Location, is_write: bool): Access {
        return Access {
            dpor_vv: dpor_vv,
            location: location,
            thread_id: thread_id,
            is_write: is_write,
        };
    }

    pub fn conflictsWith(other: Access): bool {
        if (_.thread_id == other.thread_id) {
            return false;
        }
        if (!_.is_write && !other.is_write) {
            return false;
        }
        return _.dpor_vv.isConcurrentWith(other.dpor_vv);
    }
}

/// Synchronization point holding release-acquire causality vector clocks.
/// Ported from `loom/src/rt/synchronize.rs::Synchronize`.
pub struct Synchronize {
    pub vv: VersionVec;
    pub sync_count: usize;

    pub static fn new(): Synchronize {
        return Synchronize {
            vv: VersionVec.new(),
            sync_count: 0,
        };
    }

    /// Synchronizes an acquiring thread's causality clock with this synchronization point.
    pub fn syncLoad(*_, thread_causality: *VersionVec) {
        thread_causality.join(_.vv);
        _.sync_count += 1;
    }

    /// Publishes a releasing thread's causality clock into this synchronization point.
    pub fn syncStore(*_, thread_causality: VersionVec) {
        _.vv.join(thread_causality);
        _.sync_count += 1;
    }

    /// Performs an acquire-release (read-modify-write) synchronization.
    pub fn syncAcqRel(*_, thread_causality: *VersionVec) {
        thread_causality.join(_.vv);
        _.vv.join(*thread_causality);
        _.sync_count += 1;
    }

    pub fn reset(*_) {
        _.vv.reset();
        _.sync_count = 0;
    }
}
