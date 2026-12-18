// packages/loom/src/rt_diagnostics.cp — Execution trace logging, vector-clock formatting, and diagnostics
// Ported from crates.io/loom@0.7.3 (trace & diagnostic logging in src/rt/{execution,thread,cell,mod}.rs)

import { CpVec } from "cap:col";
import { MAX_THREADS, VersionVec, Location } from "./rt_vv.cp";
import { Ordering } from "./rt_atomic.cp";
import { DataRaceReport } from "./rt_cell_alloc.cp";

/// Event category recorded in an `ExecutionLog`.
pub enum TraceEventKind {
    ThreadSpawn,
    ThreadSwitch,
    ThreadPark,
    ThreadUnpark,
    ThreadExit,
    AtomicLoad,
    AtomicStore,
    AtomicRmw,
    Fence,
    MutexLock,
    MutexUnlock,
    RwRead,
    RwWrite,
    CellRead,
    CellWrite,
    DataRace,
    Deadlock,
    Leak,
}

/// Returns a short human-readable label for a `TraceEventKind`.
pub fn traceEventLabel(kind: TraceEventKind): string {
    match (kind) {
        TraceEventKind.ThreadSpawn => return "thread::spawn",
        TraceEventKind.ThreadSwitch => return "thread::switch",
        TraceEventKind.ThreadPark => return "thread::park",
        TraceEventKind.ThreadUnpark => return "thread::unpark",
        TraceEventKind.ThreadExit => return "thread::exit",
        TraceEventKind.AtomicLoad => return "atomic::load",
        TraceEventKind.AtomicStore => return "atomic::store",
        TraceEventKind.AtomicRmw => return "atomic::rmw",
        TraceEventKind.Fence => return "atomic::fence",
        TraceEventKind.MutexLock => return "mutex::lock",
        TraceEventKind.MutexUnlock => return "mutex::unlock",
        TraceEventKind.RwRead => return "rwlock::read",
        TraceEventKind.RwWrite => return "rwlock::write",
        TraceEventKind.CellRead => return "cell::read",
        TraceEventKind.CellWrite => return "cell::write",
        TraceEventKind.DataRace => return "ERROR::data_race",
        TraceEventKind.Deadlock => return "ERROR::deadlock",
        TraceEventKind.Leak => return "ERROR::leak",
    }
}

/// Returns a string name for an atomic `Ordering`.
pub fn orderingName(order: Ordering): string {
    match (order) {
        Ordering.Relaxed => return "Relaxed",
        Ordering.Release => return "Release",
        Ordering.Acquire => return "Acquire",
        Ordering.AcqRel => return "AcqRel",
        Ordering.SeqCst => return "SeqCst",
    }
}

/// Single structured trace entry recorded during a loom permutation.
pub struct TraceRecord {
    pub step: usize;
    pub tid: usize;
    pub kind: TraceEventKind;
    pub object_index: usize;
    pub value: u64;
    pub causality: VersionVec;
    pub location: Location;
}

/// Append-only structured trace log for debugging failing loom permutations.
pub struct ExecutionLog {
    pub records: CpVec<TraceRecord>;
    pub enabled: bool;
    pub max_records: usize;

    pub static fn new(enabled: bool, max_records: usize): ExecutionLog {
        return ExecutionLog {
            records: CpVec<TraceRecord>.new(),
            enabled: enabled,
            max_records: max_records,
        };
    }

    pub fn deinit(*_) {
        _.records.deinit();
    }

    pub fn clear(*_) {
        _.records.clear();
    }

    pub fn record(
        *_,
        tid: usize,
        kind: TraceEventKind,
        object_index: usize,
        value: u64,
        causality: VersionVec,
        loc: Location,
    ) {
        if (!_.enabled || _.records.len >= _.max_records) {
            return;
        }
        _.records.push(TraceRecord {
            step: _.records.len,
            tid: tid,
            kind: kind,
            object_index: object_index,
            value: value,
            causality: causality,
            location: loc,
        });
    }

    pub fn countByKind(kind: TraceEventKind): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.records.len) {
            if (_.records.data[i].kind == kind) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    pub fn countByThread(tid: usize): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.records.len) {
            if (_.records.data[i].tid == tid) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    pub fn hasErrors(): bool {
        let i: usize = 0;
        while (i < _.records.len) {
            let k = _.records.data[i].kind;
            if (k == TraceEventKind.DataRace || k == TraceEventKind.Deadlock || k == TraceEventKind.Leak) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.records.len;
    }

    /// Formats the trace log into a compact byte buffer for diagnostic inspection.
    pub fn formatSummary(): CpVec<u8> {
        let out = CpVec<u8>.new();
        let i: usize = 0;
        while (i < _.records.len) {
            let rec = _.records.data[i];
            out.push(84); // 'T'
            out.push((48 + (rec.tid % 10)) as u8);
            out.push(58); // ':'
            out.push(32); // ' '
            let lbl = traceEventLabel(rec.kind);
            let k: usize = 0;
            while (k < lbl.len) {
                out.push(lbl[k]);
                k += 1;
            }
            out.push(10); // '\n'
            i += 1;
        }
        return out;
    }
}

/// Aggregates permutation statistics across an entire `ModelBuilder` run.
pub struct RunMetrics {
    pub total_permutations: usize;
    pub total_branches: usize;
    pub max_depth_seen: usize;
    pub total_atomic_ops: usize;
    pub total_lock_ops: usize;
    pub total_races: usize;
    pub total_deadlocks: usize;
    pub total_leaks: usize;

    pub static fn zero(): RunMetrics {
        return RunMetrics {
            total_permutations: 0,
            total_branches: 0,
            max_depth_seen: 0,
            total_atomic_ops: 0,
            total_lock_ops: 0,
            total_races: 0,
            total_deadlocks: 0,
            total_leaks: 0,
        };
    }

    pub fn recordPermutation(*_, depth: usize, atomic_ops: usize, lock_ops: usize, race: bool, deadlock: bool, leak: bool) {
        _.total_permutations += 1;
        _.total_branches += depth;
        if (depth > _.max_depth_seen) {
            _.max_depth_seen = depth;
        }
        _.total_atomic_ops += atomic_ops;
        _.total_lock_ops += lock_ops;
        if (race) { _.total_races += 1; }
        if (deadlock) { _.total_deadlocks += 1; }
        if (leak) { _.total_leaks += 1; }
    }

    pub fn averageDepth(): usize {
        if (_.total_permutations == 0) {
            return 0;
        }
        return _.total_branches / _.total_permutations;
    }

    pub fn isAllClean(): bool {
        return _.total_races == 0 && _.total_deadlocks == 0 && _.total_leaks == 0;
    }
}
