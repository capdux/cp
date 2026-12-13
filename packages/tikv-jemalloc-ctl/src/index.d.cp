// Type definitions for CP

export fn errorFromErrno(code: i32): JemallocError?;
export fn errorToErrno(err_val: JemallocError): i32;
export fn describeError(err_val: JemallocError): &[]u8;
export fn isRetryable(err_val: JemallocError): bool;
export class MallctlErrorDetail {
    err_kind: JemallocError,
    key: []u8,
    fn init(allocator: std.mem.Allocator, err_kind: JemallocError, key: &[]u8): !MallctlErrorDetail;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { JemallocError } from "./error.cp";
export class Name {
    raw: []u8,
    fn fromSlice(allocator: std.mem.Allocator, key: &[]u8): !Name;
    fn asStr(): &[]u8;
    fn segmentCount(): usize;
    fn startsWith(prefix: &[]u8): bool;
    fn eql(other: Name): bool;
    fn clone(allocator: std.mem.Allocator): !Name;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Mib {
    ids: [MAX_MIB_DEPTH]usize,
    len: usize,
    fn empty(): Mib;
    fn fromSlice(slice: &[]usize): !Mib;
    fn push(_: auto, id: usize): !void;
    fn asSlice(_: auto): &[]usize;
    fn eql(other: Mib): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class MibMapping {
    name: []u8,
    mib: Mib,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MibTable {
    entries: std.ArrayList(MibMapping),
    next_leaf_id: usize,
    fn init(): MibTable;
    fn topNamespaceId(seg: &[]u8): usize;
    fn intern(_: auto, allocator: std.mem.Allocator, key: &[]u8): !Mib;
    fn lookupByName(key: &[]u8): Mib?;
    fn lookupByMib(mib: Mib): (&[]u8)?;
    fn count(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn splitKeySegments(allocator: std.mem.Allocator, key: &[]u8): ![]&[]u8;
import { JemallocError } from "./error.cp";
import { Mib, MibTable } from "./keys.cp";
export class MallctlSlot {
    key: []u8,
    mib: Mib,
    access: AccessMode,
    value: MallctlValue,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MallctlEngine {
    mib_table: MibTable,
    slots: std.ArrayList(MallctlSlot),
    epoch_counter: u64,
    stats_refresh_count: u64,
    fn init(allocator: std.mem.Allocator): !MallctlEngine;
    fn defineSlot(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, val: MallctlValue): !void;
    fn defineBool(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, v: bool): !void;
    fn defineUsize(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, v: usize): !void;
    fn defineIsize(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, v: isize): !void;
    fn defineU64(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, v: u64): !void;
    fn defineU32(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, v: u32): !void;
    fn defineStr(_: auto, allocator: std.mem.Allocator, key: &[]u8, access: AccessMode, v: &[]u8): !void;
    fn findSlotByName(key: &[]u8): usize?;
    fn findSlotByMib(mib: Mib): usize?;
    fn nameToMib(key: &[]u8): !Mib;
    fn read(allocator: std.mem.Allocator, key: &[]u8): !MallctlValue;
    fn readBool(key: &[]u8): !bool;
    fn readUsize(key: &[]u8): !usize;
    fn readIsize(key: &[]u8): !isize;
    fn readU32(key: &[]u8): !u32;
    fn readU64(key: &[]u8): !u64;
    fn readStr(allocator: std.mem.Allocator, key: &[]u8): ![]u8;
    fn readMib(allocator: std.mem.Allocator, mib: Mib): !MallctlValue;
    fn write(_: auto, allocator: std.mem.Allocator, key: &[]u8, new_val: MallctlValue): !void;
    fn update(_: auto, allocator: std.mem.Allocator, key: &[]u8, new_val: MallctlValue): !MallctlValue;
    fn advanceEpoch(_: auto, allocator: std.mem.Allocator): !u64;
    fn setInternalStat(_: auto, key: &[]u8, val: usize): !void;
    fn keyCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { MallctlEngine } from "./raw.cp";
export class ConfigSnapshot {
    cache_oblivious: bool,
    debug: bool,
    fill: bool,
    lazy_lock: bool,
    prof: bool,
    prof_libgcc: bool,
    prof_libunwind: bool,
    stats: bool,
    utrace: bool,
    xmalloc: bool,
    fn read(allocator: std.mem.Allocator, eng: &MallctlEngine): !ConfigSnapshot;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class OptSnapshot {
    abort: bool,
    abort_conf: bool,
    background_thread: bool,
    retain: bool,
    dss: []u8,
    narenas: u32,
    dirty_decay_ms: isize,
    muzzy_decay_ms: isize,
    stats_print: bool,
    stats_print_opts: []u8,
    junk: []u8,
    zero: bool,
    tcache: bool,
    lg_tcache_max: usize,
    thp: []u8,
    prof: bool,
    prof_active: bool,
    prof_prefix: []u8,
    lg_prof_sample: isize,
    fn read(allocator: std.mem.Allocator, eng: &MallctlEngine): !OptSnapshot;
    fn tcacheMaxBytes(): usize;
    fn profSampleIntervalBytes(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn readBackgroundThread(allocator: std.mem.Allocator, eng: &MallctlEngine): !bool;
export fn writeBackgroundThread(allocator: std.mem.Allocator, eng: &mut MallctlEngine, enabled: bool): !void;
export fn readMaxBackgroundThreads(allocator: std.mem.Allocator, eng: &MallctlEngine): !usize;
export fn writeMaxBackgroundThreads(allocator: std.mem.Allocator, eng: &mut MallctlEngine, count: usize): !void;
export fn readVersion(allocator: std.mem.Allocator, eng: &MallctlEngine): ![]u8;
import { MallctlEngine } from "./raw.cp";
export class StatsSnapshot {
    epoch: u64,
    allocated: usize,
    active: usize,
    metadata: usize,
    resident: usize,
    mapped: usize,
    retained: usize,
    fn readFresh(allocator: std.mem.Allocator, eng: &mut MallctlEngine): !StatsSnapshot;
    fn readCached(allocator: std.mem.Allocator, eng: &MallctlEngine, ep: u64): !StatsSnapshot;
    fn internalFragmentation(): f64;
    fn residentOverheadRatio(): f64;
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

export class StatsDelta {
    allocated_delta: i64,
    active_delta: i64,
    resident_delta: i64,
    mapped_delta: i64,
    retained_delta: i64,
    fn compute(before: StatsSnapshot, after: StatsSnapshot): StatsDelta;
    fn hasMemoryGrowth(): bool;
}

export class ArenaStats {
    arena_index: u32,
    pactive: usize,
    pdirty: usize,
    pmuzzy: usize,
    small_allocated: usize,
    large_allocated: usize,
    nmalloc: u64,
    ndalloc: u64,
    nrequests: u64,
    fn totalAllocated(): usize;
    fn liveAllocations(): u64;
    fn dirtyBytes(page_size: usize): usize;
    fn muzzyBytes(page_size: usize): usize;
}

import { MallctlEngine } from "./raw.cp";
import { StatsSnapshot } from "./stats.cp";
export class StatsPrintOptions {
    skip_constants: bool,
    skip_merged_arenas: bool,
    skip_destroyed_arenas: bool,
    skip_per_arena: bool,
    skip_bin_stats: bool,
    skip_large_stats: bool,
    skip_extents: bool,
    skip_mutex_stats: bool,
    json_format: bool,
    fn defaults(): StatsPrintOptions;
    fn jsonOnly(): StatsPrintOptions;
    fn compactSummary(): StatsPrintOptions;
    fn toFlagString(allocator: std.mem.Allocator): ![]u8;
}

export fn formatStatsPrint(allocator: std.mem.Allocator, eng: &mut MallctlEngine, opts: StatsPrintOptions): ![]u8;
import { JemallocError } from "./error.cp";
import { MallctlEngine } from "./raw.cp";
import { ArenaStats } from "./stats.cp";
export class ArenaRecord {
    index: u32,
    dirty_decay_ms: isize,
    muzzy_decay_ms: isize,
    purge_count: u64,
    decay_count: u64,
    destroyed: bool,
    stats: ArenaStats,
}

export class ArenaManager {
    arenas: std.ArrayList(ArenaRecord),
    default_dirty_decay_ms: isize,
    default_muzzy_decay_ms: isize,
    page_size: usize,
    fn init(allocator: std.mem.Allocator, initial_count: u32): !ArenaManager;
    fn createArena(_: auto, allocator: std.mem.Allocator): !u32;
    fn destroyArena(_: auto, arena_idx: u32): !void;
    fn purgeArena(_: auto, arena_idx: u32): !usize;
    fn decayArena(_: auto, arena_idx: u32): !void;
    fn setDirtyDecayMs(_: auto, ms: isize): !void;
    fn setMuzzyDecayMs(_: auto, ms: isize): !void;
    fn activeArenaCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn readNarenas(allocator: std.mem.Allocator, eng: &MallctlEngine): !u32;
export fn readPageSize(allocator: std.mem.Allocator, eng: &MallctlEngine): !usize;
export fn readQuantum(allocator: std.mem.Allocator, eng: &MallctlEngine): !usize;
export fn readTcacheMax(allocator: std.mem.Allocator, eng: &MallctlEngine): !usize;
export fn writeDirtyDecayMs(allocator: std.mem.Allocator, eng: &mut MallctlEngine, ms: isize): !void;
export fn writeMuzzyDecayMs(allocator: std.mem.Allocator, eng: &mut MallctlEngine, ms: isize): !void;
import { JemallocError } from "./error.cp";
import { MallctlEngine } from "./raw.cp";
export class HeapProfileDump {
    path: []u8,
    epoch: u64,
    lg_sample: usize,
    total_samples: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ProfController {
    active: bool,
    thread_active_init: bool,
    gdump: bool,
    lg_sample: usize,
    sample_counter: u64,
    dumps: std.ArrayList(HeapProfileDump),
    fn init(): ProfController;
    fn activate(_: auto, allocator: std.mem.Allocator, eng: &mut MallctlEngine): !void;
    fn deactivate(_: auto, allocator: std.mem.Allocator, eng: &mut MallctlEngine): !void;
    fn isActive(allocator: std.mem.Allocator, eng: &MallctlEngine): !bool;
    fn setGdump(_: auto, allocator: std.mem.Allocator, eng: &mut MallctlEngine, enabled: bool): !void;
    fn setThreadActiveInit(_: auto, allocator: std.mem.Allocator, eng: &mut MallctlEngine, enabled: bool): !void;
    fn reset(_: auto, allocator: std.mem.Allocator, eng: &mut MallctlEngine, new_lg_sample: usize): !void;
    fn recordSample(_: auto);
    fn dump(_: auto, allocator: std.mem.Allocator, eng: &mut MallctlEngine, path: &[]u8): !void;
    fn sampleIntervalBytes(): usize;
    fn dumpCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { JemallocError } from "./error.cp";
export class ThreadAllocState {
    thread_id: u64,
    allocated: u64,
    deallocated: u64,
    arena_index: u32,
    tcache_enabled: bool,
    tcache_flush_count: u64,
    prof_active: bool,
    prof_name: []u8,
    fn init(allocator: std.mem.Allocator, tid: u64, arena_index: u32): !ThreadAllocState;
    fn recordAlloc(_: auto, bytes: u64);
    fn recordDealloc(_: auto, bytes: u64);
    fn netAllocated(): i64;
    fn setArena(_: auto, arena_idx: u32);
    fn setTcacheEnabled(_: auto, enabled: bool);
    fn flushTcache(_: auto);
    fn setProfActive(_: auto, active: bool);
    fn setProfName(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ThreadRegistry {
    threads: std.ArrayList(ThreadAllocState),
    fn init(): ThreadRegistry;
    fn registerThread(_: auto, allocator: std.mem.Allocator, tid: u64, arena_idx: u32): !void;
    fn getMut(_: auto, tid: u64): (&mut ThreadAllocState)?;
    fn totalAllocatedAllThreads(): u64;
    fn totalDeallocatedAllThreads(): u64;
    fn threadCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { Mib } from "./keys.cp";
import { MallctlEngine } from "./raw.cp";
export class EpochMib {
    mib: Mib,
    fn lookup(eng: &MallctlEngine): !EpochMib;
    fn read(eng: &MallctlEngine): !u64;
    fn advance(allocator: std.mem.Allocator, eng: &mut MallctlEngine): !u64;
}

export class UsizeStatMib {
    key: &[]u8,
    mib: Mib,
    fn lookup(eng: &MallctlEngine, key: &[]u8): !UsizeStatMib;
    fn read(eng: &MallctlEngine): !usize;
}

export fn allocatedMib(eng: &MallctlEngine): !UsizeStatMib;
export fn activeMib(eng: &MallctlEngine): !UsizeStatMib;
export fn metadataMib(eng: &MallctlEngine): !UsizeStatMib;
export fn residentMib(eng: &MallctlEngine): !UsizeStatMib;
export fn mappedMib(eng: &MallctlEngine): !UsizeStatMib;
export fn retainedMib(eng: &MallctlEngine): !UsizeStatMib;
export class BoolRwMib {
    key: &[]u8,
    mib: Mib,
    fn lookup(eng: &MallctlEngine, key: &[]u8): !BoolRwMib;
    fn read(eng: &MallctlEngine): !bool;
    fn write(allocator: std.mem.Allocator, eng: &mut MallctlEngine, val: bool): !void;
    fn update(allocator: std.mem.Allocator, eng: &mut MallctlEngine, val: bool): !bool;
}

export class IsizeRwMib {
    key: &[]u8,
    mib: Mib,
    fn lookup(eng: &MallctlEngine, key: &[]u8): !IsizeRwMib;
    fn read(eng: &MallctlEngine): !isize;
    fn write(allocator: std.mem.Allocator, eng: &mut MallctlEngine, val: isize): !void;
    fn update(allocator: std.mem.Allocator, eng: &mut MallctlEngine, val: isize): !isize;
}

export class UsizeRwMib {
    key: &[]u8,
    mib: Mib,
    fn lookup(eng: &MallctlEngine, key: &[]u8): !UsizeRwMib;
    fn read(eng: &MallctlEngine): !usize;
    fn write(allocator: std.mem.Allocator, eng: &mut MallctlEngine, val: usize): !void;
    fn update(allocator: std.mem.Allocator, eng: &mut MallctlEngine, val: usize): !usize;
}

export class MetricsMibBundle {
    epoch: EpochMib,
    allocated: UsizeStatMib,
    active: UsizeStatMib,
    metadata: UsizeStatMib,
    resident: UsizeStatMib,
    mapped: UsizeStatMib,
    retained: UsizeStatMib,
    fn init(eng: &MallctlEngine): !MetricsMibBundle;
    fn refreshAndReadAllocated(allocator: std.mem.Allocator, eng: &mut MallctlEngine): !usize;
    fn refreshAndReadResident(allocator: std.mem.Allocator, eng: &mut MallctlEngine): !usize;
}

export class ProfMibBundle {
    active: BoolRwMib,
    gdump: BoolRwMib,
    thread_active_init: BoolRwMib,
    fn init(eng: &MallctlEngine): !ProfMibBundle;
}

export class DecayMibBundle {
    dirty_decay_ms: IsizeRwMib,
    muzzy_decay_ms: IsizeRwMib,
    background_thread: BoolRwMib,
    max_background_threads: UsizeRwMib,
    fn init(eng: &MallctlEngine): !DecayMibBundle;
    fn enableAggressiveReclaim(allocator: std.mem.Allocator, eng: &mut MallctlEngine): !void;
}

import { ArenaStats } from "./stats.cp";
export fn smallSizeClassAt(idx: usize): usize;
export fn smallSizeClassFor(bytes: usize): usize?;
export fn smallBinIndexFor(bytes: usize): usize?;
export class BinStats {
    bin_index: usize,
    region_size: usize,
    nmalloc: u64,
    ndalloc: u64,
    nrequests: u64,
    curregs: usize,
    curslabs: usize,
    nonfull_slabs: usize,
    fn allocatedBytes(): usize;
    fn netAllocations(): u64;
}

export class LargeExtentStats {
    extent_size: usize,
    nmalloc: u64,
    ndalloc: u64,
    curlextents: usize,
    fn allocatedBytes(): usize;
}

export class MutexStats {
    name: &[]u8,
    num_ops: u64,
    num_wait: u64,
    num_spin_acq: u64,
    num_owner_switch: u64,
    total_wait_time_ns: u64,
    max_wait_time_ns: u64,
    fn contentionRate(): f64;
    fn avgWaitTimeNs(): u64;
}

export class AggregatedArenaStats {
    arena_count: usize,
    total_pactive: usize,
    total_pdirty: usize,
    total_pmuzzy: usize,
    total_small_allocated: usize,
    total_large_allocated: usize,
    total_nmalloc: u64,
    total_ndalloc: u64,
    fn aggregate(arenas: &[]ArenaStats): AggregatedArenaStats;
    fn totalAllocated(): usize;
    fn totalDirtyBytes(page_size: usize): usize;
    fn totalMuzzyBytes(page_size: usize): usize;
    fn formatReport(allocator: std.mem.Allocator, page_size: usize): ![]u8;
}

export fn smallAllocationWasteBytes(requested: usize): usize;
import { JemallocError } from "./error.cp";
export class MallocConfEntry {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MallocConf {
    entries: std.ArrayList(MallocConfEntry),
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): !MallocConf;
    fn get(key: &[]u8): (&[]u8)?;
    fn getBool(key: &[]u8): bool?;
    fn getInt(key: &[]u8): i64?;
    fn len(): usize;
    fn format(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class HeapCallsite {
    stack_trace: []u8,
    live_objects: u64,
    live_bytes: u64,
    total_objects: u64,
    total_bytes: u64,
    fn avgObjectSize(): u64;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class HeapProfileReport {
    callsites: std.ArrayList(HeapCallsite),
    fn init(): HeapProfileReport;
    fn addSample(_: auto, allocator: std.mem.Allocator, stack_trace: &[]u8, live_objs: u64, live_bytes: u64, total_objs: u64, total_bytes: u64): !void;
    fn totalLiveBytes(): u64;
    fn totalAllocatedBytes(): u64;
    fn formatFoldedFlamegraph(allocator: std.mem.Allocator): ![]u8;
    fn count(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { AccessMode } from "./raw.cp";
export class KeySpec {
    name: &[]u8,
    namespace: &[]u8,
    value_type: KeyValueType,
    access: AccessMode,
    summary: &[]u8,
}

export fn lookupKeySpec(name: &[]u8): KeySpec?;
export fn countKeysInNamespace(ns: &[]u8): usize;
export fn formatNamespaceDocs(allocator: std.mem.Allocator, ns: &[]u8): ![]u8;
import { StatsSnapshot } from "./stats.cp";
export class MemoryBudgetPolicy {
    soft_limit_bytes: usize,
    hard_limit_bytes: usize,
    warn_fragmentation_ratio: f64,
    fn init(soft_limit_bytes: usize, hard_limit_bytes: usize): MemoryBudgetPolicy;
    fn evaluate(snap: StatsSnapshot): MemoryPressureLevel;
    fn shouldTriggerPurge(snap: StatsSnapshot): bool;
}

export fn exportPrometheusMetrics(allocator: std.mem.Allocator, prefix: &[]u8, snap: StatsSnapshot): ![]u8;
export class StatsHistoryRing {
    samples: std.ArrayList(StatsSnapshot),
    max_samples: usize,
    fn init(max_samples: usize): StatsHistoryRing;
    fn push(_: auto, allocator: std.mem.Allocator, snap: StatsSnapshot): !void;
    fn peakAllocated(): usize;
    fn peakResident(): usize;
    fn avgAllocated(): usize;
    fn len(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { JemallocError } from "./error.cp";
export class TcacheDescriptor {
    id: u32,
    cached_bytes: usize,
    flush_count: u64,
    destroyed: bool,
}

export class TcacheRegistry {
    caches: std.ArrayList(TcacheDescriptor),
    next_id: u32,
    fn init(): TcacheRegistry;
    fn create(_: auto, allocator: std.mem.Allocator): !u32;
    fn findIdx(id: u32): usize?;
    fn flush(_: auto, id: u32): !usize;
    fn destroy(_: auto, id: u32): !void;
    fn activeCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ExtentRecord {
    addr: usize,
    size: usize,
    arena_index: u32,
    state: ExtentState,
    zeroed: bool,
    committed: bool,
    fn endAddr(): usize;
    fn isAdjacentTo(other: ExtentRecord): bool;
}

export class ExtentHookCapabilities {
    supports_dalloc: bool,
    supports_destroy: bool,
    supports_commit: bool,
    supports_decommit: bool,
    supports_purge_lazy: bool,
    supports_purge_forced: bool,
    supports_split: bool,
    supports_merge: bool,
    fn defaultPosix(): ExtentHookCapabilities;
    fn retainOnly(): ExtentHookCapabilities;
}

export class ExtentPool {
    arena_index: u32,
    page_size: usize,
    next_addr: usize,
    caps: ExtentHookCapabilities,
    extents: std.ArrayList(ExtentRecord),
    fn init(arena_index: u32, page_size: usize, caps: ExtentHookCapabilities): ExtentPool;
    fn allocExtent(_: auto, allocator: std.mem.Allocator, size: usize, zeroed: bool): !usize;
    fn findByAddr(addr: usize): usize?;
    fn dallocExtent(_: auto, addr: usize): !void;
    fn purgeLazy(_: auto, addr: usize): !void;
    fn purgeForced(_: auto, addr: usize): !void;
    fn splitExtent(_: auto, allocator: std.mem.Allocator, addr: usize, first_size: usize): !usize;
    fn mergeExtents(_: auto, addr_a: usize, addr_b: usize): !usize;
    fn bytesInState(state: ExtentState): usize;
    fn extentCount(): usize;
    fn totalMappedBytes(): usize;
    fn purgeAllDirty(_: auto): usize;
    fn decayAllMuzzy(_: auto): usize;
    fn formatPoolSummary(allocator: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

