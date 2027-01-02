// Ion backtracking register allocator core data structures, requirement analysis,
// register traversal, priority queue, and redundant-move eliminator.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/{data_structures.rs, requirement.rs, reg_traversal.rs, redundant_moves.rs}`.

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";
import { Block, Inst, INVALID_INDEX_U32, u64Key } from "./entity_index.cp";
import {
    Allocation,
    Edit,
    Function,
    InstPosition,
    IonStats,
    MachineEnv,
    Operand,
    OperandConstraint,
    OperandKind,
    Output,
    PReg,
    PRegSet,
    PRegSetIter,
    ProgPoint,
    ProgPointEdit,
    RegClass,
    SpillSlot,
    VOID_UNIT,
    VReg,
} from "./types.cp";
import { CFGInfo, CFGInfoCtx } from "./cfg.cp";
import { IndexSet } from "./indexset.cp";

pub fn u128Key(d: u32, c: u32, b: u32, a: u32): u128 {
    return @as(u128, a) |
        (@as(u128, b) << 32) |
        (@as(u128, c) << 64) |
        (@as(u128, d) << 96);
}

/// Half-open range of program points `[start, end)`.
pub struct CodeRange {
    pub start: ProgPoint = ProgPoint.invalid();
    pub end: ProgPoint = ProgPoint.invalid();

    pub static fn init(s: ProgPoint, e: ProgPoint): CodeRange {
        return CodeRange { start: s, end: e };
    }

    pub static fn singleton(pos: ProgPoint): CodeRange {
        return CodeRange { start: pos, end: pos.next() };
    }

    pub fn isEmpty(): bool {
        return _.start.ge(_.end);
    }

    pub fn contains(other: CodeRange): bool {
        return other.start.ge(_.start) and other.end.le(_.end);
    }

    pub fn containsPoint(pt: ProgPoint): bool {
        return pt.ge(_.start) and pt.lt(_.end);
    }

    pub fn overlaps(other: CodeRange): bool {
        return other.end.gt(_.start) and other.start.lt(_.end);
    }

    pub fn len(): usize {
        if (_.end.le(_.start)) {
            return 0;
        }
        return _.end.inst().index() - _.start.inst().index();
    }

    pub fn join(other: CodeRange): CodeRange {
        const s = if (_.start.lt(other.start)) _.start else other.start;
        const e = if (_.end.gt(other.end)) _.end else other.end;
        return CodeRange { start: s, end: e };
    }

    pub fn cmpOverlap(other: CodeRange): std.math.Order {
        if (_.end.le(other.start)) {
            return std.math.Order.lt;
        }
        if (_.start.ge(other.end)) {
            return std.math.Order.gt;
        }
        return std.math.Order.eq;
    }
}

/// Compact `[start, end)` program-point key with overlap-based ordering.
pub struct LiveRangeKey {
    pub start: u32 = 0;
    pub end: u32 = 0;

    pub static fn fromRange(r: CodeRange): LiveRangeKey {
        return LiveRangeKey {
            start: r.start.toIndex(),
            end: r.end.toIndex(),
        };
    }

    pub fn toRange(): CodeRange {
        return CodeRange {
            start: ProgPoint.fromIndex(_.start),
            end: ProgPoint.fromIndex(_.end),
        };
    }

    pub fn overlaps(other: LiveRangeKey): bool {
        return _.end > other.start and _.start < other.end;
    }

    pub fn cmpOverlap(other: LiveRangeKey): std.math.Order {
        if (_.end <= other.start) {
            return std.math.Order.lt;
        }
        if (_.start >= other.end) {
            return std.math.Order.gt;
        }
        return std.math.Order.eq;
    }
}

/// Typed indices for Ion tables.
pub struct LiveBundleIndex {
    pub raw: u32 = INVALID_INDEX_U32;
    pub static fn new(i: usize): LiveBundleIndex { return LiveBundleIndex { raw: @intCast(i) }; }
    pub static fn invalid(): LiveBundleIndex { return LiveBundleIndex { raw: INVALID_INDEX_U32 }; }
    pub fn index(): usize { return @as(usize, _.raw); }
    pub fn isValid(): bool { return _.raw != INVALID_INDEX_U32; }
    pub fn isInvalid(): bool { return _.raw == INVALID_INDEX_U32; }
    pub fn eql(other: LiveBundleIndex): bool { return _.raw == other.raw; }
}

pub struct LiveRangeIndex {
    pub raw: u32 = INVALID_INDEX_U32;
    pub static fn new(i: usize): LiveRangeIndex { return LiveRangeIndex { raw: @intCast(i) }; }
    pub static fn invalid(): LiveRangeIndex { return LiveRangeIndex { raw: INVALID_INDEX_U32 }; }
    pub fn index(): usize { return @as(usize, _.raw); }
    pub fn isValid(): bool { return _.raw != INVALID_INDEX_U32; }
    pub fn isInvalid(): bool { return _.raw == INVALID_INDEX_U32; }
    pub fn eql(other: LiveRangeIndex): bool { return _.raw == other.raw; }
}

pub struct SpillSetIndex {
    pub raw: u32 = INVALID_INDEX_U32;
    pub static fn new(i: usize): SpillSetIndex { return SpillSetIndex { raw: @intCast(i) }; }
    pub static fn invalid(): SpillSetIndex { return SpillSetIndex { raw: INVALID_INDEX_U32 }; }
    pub fn index(): usize { return @as(usize, _.raw); }
    pub fn isValid(): bool { return _.raw != INVALID_INDEX_U32; }
    pub fn isInvalid(): bool { return _.raw == INVALID_INDEX_U32; }
    pub fn eql(other: SpillSetIndex): bool { return _.raw == other.raw; }
}

pub struct VRegIndex {
    pub raw: u32 = INVALID_INDEX_U32;
    pub static fn new(i: usize): VRegIndex { return VRegIndex { raw: @intCast(i) }; }
    pub static fn invalid(): VRegIndex { return VRegIndex { raw: INVALID_INDEX_U32 }; }
    pub fn index(): usize { return @as(usize, _.raw); }
    pub fn isValid(): bool { return _.raw != INVALID_INDEX_U32; }
    pub fn isInvalid(): bool { return _.raw == INVALID_INDEX_U32; }
    pub fn eql(other: VRegIndex): bool { return _.raw == other.raw; }
    pub fn lt(other: VRegIndex): bool { return _.raw < other.raw; }
}

pub struct PRegIndex {
    pub raw: u32 = INVALID_INDEX_U32;
    pub static fn new(i: usize): PRegIndex { return PRegIndex { raw: @intCast(i) }; }
    pub static fn invalid(): PRegIndex { return PRegIndex { raw: INVALID_INDEX_U32 }; }
    pub fn index(): usize { return @as(usize, _.raw); }
    pub fn isValid(): bool { return _.raw != INVALID_INDEX_U32; }
    pub fn eql(other: PRegIndex): bool { return _.raw == other.raw; }
}

pub struct SpillSlotIndex {
    pub raw: u32 = INVALID_INDEX_U32;
    pub static fn new(i: usize): SpillSlotIndex { return SpillSlotIndex { raw: @intCast(i) }; }
    pub static fn invalid(): SpillSlotIndex { return SpillSlotIndex { raw: INVALID_INDEX_U32 }; }
    pub fn index(): usize { return @as(usize, _.raw); }
    pub fn isValid(): bool { return _.raw != INVALID_INDEX_U32; }
    pub fn eql(other: SpillSlotIndex): bool { return _.raw == other.raw; }
}

/// Spill weight for a use or live range.
pub struct SpillWeight {
    pub val: f32 = 0.0;

    pub static fn zero(): SpillWeight {
        return SpillWeight { val: 0.0 };
    }

    pub static fn fromF32(x: f32): SpillWeight {
        return SpillWeight { val: x };
    }

    pub fn toF32(): f32 {
        return _.val;
    }

    pub fn toInt(): u32 {
        if (_.val <= 0.0) {
            return 0;
        }
        return @intFromFloat(_.val);
    }

    pub fn toBits(): u16 {
        const raw: u32 = @bitCast(_.val);
        return @intCast(raw >> 15);
    }

    pub static fn fromBits(b: u16): SpillWeight {
        const raw: u32 = @as(u32, b) << 15;
        return SpillWeight { val: @bitCast(raw) };
    }

    pub fn add(other: SpillWeight): SpillWeight {
        return SpillWeight { val: _.val + other.val };
    }
}

/// Compute spill weight for an operand constraint at a given loop depth.
pub fn spillWeightFromConstraint(
    constraint: OperandConstraint,
    loop_depth: usize,
    is_def: bool,
): SpillWeight {
    const capped = if (loop_depth > 10) @as(usize, 10) else loop_depth;
    let hot_bonus: f32 = 1000.0;
    let i: usize = 0;
    while (i < capped) : (i += 1) {
        hot_bonus *= 4.0;
    }
    const def_bonus: f32 = if (is_def) 2000.0 else 0.0;
    const constraint_bonus: f32 = switch (constraint) {
        .Any => 1000.0,
        .Reg, .FixedReg => 2000.0,
        else => 0.0,
    };
    return SpillWeight.fromF32(hot_bonus + def_bonus + constraint_bonus);
}

/// Entry in a sorted non-overlapping interval map keyed by `LiveRangeKey`.
pub struct LiveRangeSetEntry {
    pub key: LiveRangeKey = LiveRangeKey {},
    pub val: LiveRangeIndex = LiveRangeIndex.invalid(),
}

/// Sorted non-overlapping interval map for physical register allocations.
pub struct LiveRangeSet {
    pub entries: ManagedVec<LiveRangeSetEntry> = ManagedVec<LiveRangeSetEntry>.init(std.heap.page_allocator),

    pub static fn init(): LiveRangeSet {
        return LiveRangeSet {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.entries.deinit();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Return first index `i` such that `entries[i].key.end > start_pt`.
    pub fn lowerBound(start_pt: u32): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.entries.items[mid].key.end <= start_pt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Return `true` if any stored range overlaps `k`.
    pub fn containsOverlap(k: LiveRangeKey): bool {
        const idx = _.lowerBound(k.start);
        if (idx < _.entries.items.len) {
            return _.entries.items[idx].key.overlaps(k);
        }
        return false;
    }

    /// Insert `(k, v)` keeping entries sorted and disjoint. Returns `true` if no overlap existed.
    pub fn insert(*_, alloc: std.mem.Allocator, k: LiveRangeKey, v: LiveRangeIndex): !bool {
        const idx = _.lowerBound(k.start);
        if (idx < _.entries.items.len and _.entries.items[idx].key.overlaps(k)) {
            return false;
        }
        if (_.entries.buf.len == 0) {
            _.entries.alloc = alloc;
        }
        try _.entries.insert(idx, LiveRangeSetEntry { key: k, val: v });
        return true;
    }

    /// Remove the entry overlapping `k`, if present.
    pub fn remove(*_, k: LiveRangeKey) {
        const idx = _.lowerBound(k.start);
        if (idx < _.entries.items.len and _.entries.items[idx].key.overlaps(k)) {
            * = _.entries.orderedRemove(idx);
        }
    }
}

/// Entry in a sorted non-overlapping spillset interval map.
pub struct SpillSetRangeEntry {
    pub key: LiveRangeKey = LiveRangeKey {},
    pub val: SpillSetIndex = SpillSetIndex.invalid(),
}

/// Sorted non-overlapping interval map for spill slot occupancy.
pub struct SpillSetRanges {
    pub entries: ManagedVec<SpillSetRangeEntry> = ManagedVec<SpillSetRangeEntry>.init(std.heap.page_allocator),

    pub static fn init(): SpillSetRanges {
        return SpillSetRanges {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.entries.deinit();
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    pub fn lowerBound(start_pt: u32): usize {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.entries.items[mid].key.end <= start_pt) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    pub fn containsOverlap(k: LiveRangeKey): bool {
        const idx = _.lowerBound(k.start);
        if (idx < _.entries.items.len) {
            return _.entries.items[idx].key.overlaps(k);
        }
        return false;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, k: LiveRangeKey, v: SpillSetIndex): !bool {
        const idx = _.lowerBound(k.start);
        if (idx < _.entries.items.len and _.entries.items[idx].key.overlaps(k)) {
            return false;
        }
        if (_.entries.buf.len == 0) {
            _.entries.alloc = alloc;
        }
        try _.entries.insert(idx, SpillSetRangeEntry { key: k, val: v });
        return true;
    }
}

pub struct LiveRangeListEntry {
    pub range: CodeRange = CodeRange {},
    pub index: LiveRangeIndex = LiveRangeIndex.invalid(),
}

pub enum LiveRangeFlag: u32 {
    StartsAtDef = 1,
}

/// A single use or def recorded inside a `LiveRange`.
pub struct Use {
    pub operand: Operand = Operand {},
    pub pos: ProgPoint = ProgPoint.invalid(),
    pub slot: u16 = 0,
    pub weight: u16 = 0,

    pub static fn init(operand: Operand, pos: ProgPoint, slot: u16): Use {
        return Use {
            operand: operand,
            pos: pos,
            slot: slot,
            weight: 0,
        };
    }
}

/// A contiguous live range of a single `VReg`.
pub struct LiveRange {
    pub range: CodeRange = CodeRange {},
    pub vreg: VRegIndex = VRegIndex.invalid(),
    pub bundle: LiveBundleIndex = LiveBundleIndex.invalid(),
    pub uses_spill_weight_and_flags: u32 = 0,
    pub uses: ManagedVec<Use> = ManagedVec<Use>.init(std.heap.page_allocator),

    pub static fn init(r: CodeRange): LiveRange {
        return LiveRange { range: r };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.uses.deinit();
    }

    pub fn setFlag(*_, flag: LiveRangeFlag) {
        _.uses_spill_weight_and_flags |= (@intFromEnum(flag) << 29);
    }

    pub fn clearFlag(*_, flag: LiveRangeFlag) {
        _.uses_spill_weight_and_flags &= ~(@intFromEnum(flag) << 29);
    }

    pub fn hasFlag(flag: LiveRangeFlag): bool {
        return (_.uses_spill_weight_and_flags & (@intFromEnum(flag) << 29)) != 0;
    }

    pub fn usesSpillWeight(): SpillWeight {
        const b: u32 = (_.uses_spill_weight_and_flags & 0x1fff_ffff) << 2;
        return SpillWeight.fromF32(@bitCast(b));
    }

    pub fn setUsesSpillWeight(*_, w: SpillWeight) {
        const raw: u32 = @bitCast(w.toF32());
        const wb: u32 = (raw >> 2) & 0x1fff_ffff;
        _.uses_spill_weight_and_flags = (_.uses_spill_weight_and_flags & 0xe000_0000) | wb;
    }
}

pub const BUNDLE_MAX_SPILL_WEIGHT: u32 = 0x0fff_ffff;
pub const MINIMAL_FIXED_BUNDLE_SPILL_WEIGHT: u32 = 0x0fff_ffff;
pub const MINIMAL_LIMITED_BUNDLE_SPILL_WEIGHT: u32 = 0x0fff_fffe;
pub const MINIMAL_BUNDLE_SPILL_WEIGHT: u32 = 0x0fff_fefe;
pub const BUNDLE_MAX_NORMAL_SPILL_WEIGHT: u32 = 0x0fff_fefd;
pub const MAX_SPLITS_PER_SPILLSET: u8 = 2;

/// A bundle of non-overlapping `LiveRange`s allocated as a single unit.
pub struct LiveBundle {
    pub ranges: ManagedVec<LiveRangeListEntry> = ManagedVec<LiveRangeListEntry>.init(std.heap.page_allocator),
    pub spillset: SpillSetIndex = SpillSetIndex.invalid(),
    pub allocation: Allocation = Allocation.none(),
    pub prio: u32 = 0,
    pub spill_weight_and_props: u32 = 0,
    pub limit: u8? = null,

    pub static fn init(): LiveBundle {
        return LiveBundle {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.ranges.deinit();
    }

    pub fn setCachedSpillWeightAndProps(
        *_,
        spill_weight: u32,
        minimal: bool,
        fixed: bool,
        fixed_def: bool,
        stack: bool,
    ) {
        std.debug.assert(spill_weight <= BUNDLE_MAX_SPILL_WEIGHT);
        _.spill_weight_and_props = spill_weight |
            (if (minimal) @as(u32, 1) << 31 else @as(u32, 0)) |
            (if (fixed) @as(u32, 1) << 30 else @as(u32, 0)) |
            (if (fixed_def) @as(u32, 1) << 29 else @as(u32, 0)) |
            (if (stack) @as(u32, 1) << 28 else @as(u32, 0));
    }

    pub fn cachedMinimal(): bool {
        return (_.spill_weight_and_props & (@as(u32, 1) << 31)) != 0;
    }

    pub fn cachedFixed(): bool {
        return (_.spill_weight_and_props & (@as(u32, 1) << 30)) != 0;
    }

    pub fn cachedFixedDef(): bool {
        return (_.spill_weight_and_props & (@as(u32, 1) << 29)) != 0;
    }

    pub fn cachedStack(): bool {
        return (_.spill_weight_and_props & (@as(u32, 1) << 28)) != 0;
    }

    pub fn setCachedFixed(*_) {
        _.spill_weight_and_props |= (@as(u32, 1) << 30);
    }

    pub fn setCachedFixedDef(*_) {
        _.spill_weight_and_props |= (@as(u32, 1) << 29);
    }

    pub fn setCachedStack(*_) {
        _.spill_weight_and_props |= (@as(u32, 1) << 28);
    }

    pub fn cachedSpillWeight(): u32 {
        return _.spill_weight_and_props & BUNDLE_MAX_SPILL_WEIGHT;
    }
}

/// Group of bundles derived from splitting the same original value, sharing a spill slot.
pub struct SpillSet {
    pub slot: SpillSlotIndex = SpillSlotIndex.invalid(),
    pub hint: PReg = PReg.invalid(),
    pub reg_class: RegClass = RegClass.Int,
    pub spill_bundle: LiveBundleIndex = LiveBundleIndex.invalid(),
    pub required: bool = false,
    pub splits: u8 = 0,
    pub range: CodeRange = CodeRange {},
}

/// Per-VReg range list and observed register class.
pub struct VRegData {
    pub ranges: ManagedVec<LiveRangeListEntry> = ManagedVec<LiveRangeListEntry>.init(std.heap.page_allocator),
    pub blockparam: Block = Block.invalid(),
    pub reg_class: RegClass? = null,

    pub static fn init(): VRegData {
        return VRegData {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.ranges.deinit();
    }
}

/// Per-PReg occupancy set and fixed-stack flag.
pub struct PRegData {
    pub allocations: LiveRangeSet = LiveRangeSet.init(),
    pub is_stack: bool = false,

    pub static fn init(): PRegData {
        return PRegData {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.allocations.deinit(alloc);
    }
}

pub enum FixedRegFixupLevel: u8 {
    Initial = 0,
    Secondary = 1,
}

pub struct MultiFixedRegFixup {
    pub pos: ProgPoint = ProgPoint.invalid(),
    pub from_slot: u16 = 0,
    pub to_slot: u16 = 0,
    pub level: FixedRegFixupLevel = FixedRegFixupLevel.Initial,
    pub to_preg: PRegIndex = PRegIndex.invalid(),
    pub vreg: VRegIndex = VRegIndex.invalid(),
}

pub struct BlockparamOut {
    pub to_vreg: VRegIndex = VRegIndex.invalid(),
    pub to_block: Block = Block.invalid(),
    pub from_block: Block = Block.invalid(),
    pub from_vreg: VRegIndex = VRegIndex.invalid(),

    pub fn key(): u128 {
        return u128Key(_.from_vreg.raw, _.from_block.raw, _.to_block.raw, _.to_vreg.raw);
    }
}

pub struct BlockparamIn {
    pub from_block: Block = Block.invalid(),
    pub to_block: Block = Block.invalid(),
    pub to_vreg: VRegIndex = VRegIndex.invalid(),

    pub fn key(): u128 {
        return u128Key(_.to_vreg.raw, _.to_block.raw, _.from_block.raw, 0);
    }
}

pub struct SpillSlotData {
    pub ranges: SpillSetRanges = SpillSetRanges.init(),
    pub slots: u32 = 1,
    pub alloc: Allocation = Allocation.none(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ranges.deinit(alloc);
    }
}

pub struct SpillSlotList {
    pub slots: ManagedVec<SpillSlotIndex> = ManagedVec<SpillSlotIndex>.init(std.heap.page_allocator),
    pub probe_start: usize = 0,

    pub static fn init(): SpillSlotList {
        return SpillSlotList {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.slots.deinit();
    }

    pub fn clear(*_) {
        _.slots.clearRetainingCapacity();
        _.probe_start = 0;
    }

    pub fn nextIndex(idx: usize): usize {
        std.debug.assert(idx < _.slots.items.len);
        if (idx + 1 == _.slots.items.len) {
            return 0;
        }
        return idx + 1;
    }
}

/// Entry in the Ion bundle priority queue (max-heap by `(prio, bundle, hint)`).
pub struct PrioQueueEntry {
    pub prio: u32 = 0,
    pub bundle: LiveBundleIndex = LiveBundleIndex.invalid(),
    pub hint: PReg = PReg.invalid(),

    pub fn gt(other: PrioQueueEntry): bool {
        if (_.prio != other.prio) {
            return _.prio > other.prio;
        }
        if (_.bundle.raw != other.bundle.raw) {
            return _.bundle.raw > other.bundle.raw;
        }
        return _.hint.bits > other.hint.bits;
    }
}

/// Binary max-heap priority queue of bundles to allocate.
pub struct PrioQueue {
    pub heap: ManagedVec<PrioQueueEntry> = ManagedVec<PrioQueueEntry>.init(std.heap.page_allocator),

    pub static fn init(): PrioQueue {
        return PrioQueue {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.heap.deinit();
    }

    pub fn clear(*_) {
        _.heap.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.heap.items.len;
    }

    pub fn isEmpty(): bool {
        return _.heap.items.len == 0;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, bundle: LiveBundleIndex, prio: usize, hint: PReg): !void {
        const entry = PrioQueueEntry {
            prio: @intCast(prio),
            bundle: bundle,
            hint: hint,
        };
        if (_.heap.buf.len == 0) {
            _.heap.alloc = alloc;
        }
        try _.heap.push(entry);
        let idx = _.heap.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.heap.items[idx].gt(_.heap.items[parent])) {
                const tmp = _.heap.items[idx];
                _.heap.items[idx] = _.heap.items[parent];
                _.heap.items[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    pub fn pop(*_): PrioQueueEntry? {
        if (_.heap.items.len == 0) {
            return null;
        }
        const top = _.heap.items[0];
        const last = _.heap.pop().?;
        if (_.heap.items.len > 0) {
            _.heap.items[0] = last;
            let idx: usize = 0;
            const n = _.heap.items.len;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let largest = idx;
                if (left < n and _.heap.items[left].gt(_.heap.items[largest])) {
                    largest = left;
                }
                if (right < n and _.heap.items[right].gt(_.heap.items[largest])) {
                    largest = right;
                }
                if (largest == idx) {
                    break;
                }
                const tmp = _.heap.items[idx];
                _.heap.items[idx] = _.heap.items[largest];
                _.heap.items[largest] = tmp;
                idx = largest;
            }
        }
        return top;
    }
}

/// Move insertion priority ordering at the same `ProgPoint`.
pub enum InsertMovePrio: u32 {
    InEdgeMoves = 0,
    Regular = 1,
    MultiFixedRegInitial = 2,
    MultiFixedRegSecondary = 3,
    ReusedInput = 4,
    OutEdgeMoves = 5,
}

pub struct PosWithPrio {
    pub prio: u32 = 0,
    pub pos: ProgPoint = ProgPoint.invalid(),

    pub fn key(): u64 {
        return u64Key(_.pos.toIndex(), _.prio);
    }

    pub fn eql(other: PosWithPrio): bool {
        return _.pos.eql(other.pos) and _.prio == other.prio;
    }
}

pub struct InsertedMove {
    pub pos_prio: PosWithPrio = PosWithPrio {},
    pub from_alloc: Allocation = Allocation.none(),
    pub to_alloc: Allocation = Allocation.none(),
    pub to_vreg: VReg = VReg.invalid(),
}

pub struct InsertedMoves {
    pub moves: ManagedVec<InsertedMove> = ManagedVec<InsertedMove>.init(std.heap.page_allocator),

    pub static fn init(): InsertedMoves {
        return InsertedMoves {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.moves.deinit();
    }

    pub fn push(
        *_,
        alloc: std.mem.Allocator,
        pos: ProgPoint,
        prio: InsertMovePrio,
        from_alloc: Allocation,
        to_alloc: Allocation,
        to_vreg: VReg,
    ): !void {
        if (from_alloc.eql(to_alloc)) {
            return;
        }
        if (_.moves.buf.len == 0) {
            _.moves.alloc = alloc;
        }
        try _.moves.push(InsertedMove {
            pos_prio: PosWithPrio { pos: pos, prio: @intFromEnum(prio) },
            from_alloc: from_alloc,
            to_alloc: to_alloc,
            to_vreg: to_vreg,
        });
    }
}

pub struct IonEditEntry {
    pub pos_prio: PosWithPrio = PosWithPrio {},
    pub edit: Edit = Edit {},
}

fn ionEditLessThan(_ctx: void, a: IonEditEntry, b: IonEditEntry): bool {
    * = _ctx;
    return a.pos_prio.key() < b.pos_prio.key();
}

pub struct IonEdits {
    pub edits: ManagedVec<IonEditEntry> = ManagedVec<IonEditEntry>.init(std.heap.page_allocator),

    pub static fn init(): IonEdits {
        return IonEdits {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.edits.deinit();
    }

    pub fn len(): usize {
        return _.edits.items.len;
    }

    pub fn add(*_, alloc: std.mem.Allocator, pos_prio: PosWithPrio, src: Allocation, dst: Allocation): !void {
        if (!src.eql(dst)) {
            if (_.edits.buf.len == 0) {
                _.edits.alloc = alloc;
            }
            try _.edits.push(IonEditEntry {
                pos_prio: pos_prio,
                edit: Edit.move(src, dst),
            });
        }
    }

    /// Stable sort edits by `(pos, prio)`.
    pub fn sort(*_) {
        // Insertion/merge stable sort via std.sort.insertion for stability on equal keys.
        std.sort.insertion(IonEditEntry, _.edits.items, VOID_UNIT, ionEditLessThan);
    }
}

/// Cursor traversing a `PRegSet` starting from a rotating offset.
pub struct RegTraversalCursor {
    pub first: PRegSetIter = PRegSetIter {},
    pub second: PRegSetIter = PRegSetIter {},

    pub static fn init(registers: PRegSet, rc: RegClass, offset_hint: usize): RegTraversalCursor {
        let mask = PRegSet.empty();
        mask.addUpTo(PReg.new(offset_hint % PReg.MAX, rc));
        const first_set = registers.bitAnd(mask.invert());
        const second_set = registers.bitAnd(mask);
        return RegTraversalCursor {
            first: first_set.iter(),
            second: second_set.iter(),
        };
    }

    pub fn next(*_): PReg? {
        if (r := _.first.next()) {
            return r;
        }
        return _.second.next();
    }
}

/// Register traversal iterator: fixed -> hint -> preferred (offset) -> non-preferred (offset).
pub struct RegTraversalIter {
    pub is_fixed: bool = false,
    pub fixed: PReg? = null,
    pub use_hint: bool = false,
    pub hint: PReg? = null,
    pub preferred: RegTraversalCursor = RegTraversalCursor {},
    pub non_preferred: RegTraversalCursor = RegTraversalCursor {},
    pub limit: usize? = null,

    pub static fn init(
        env: *const MachineEnv,
        rc: RegClass,
        fixed: PReg?,
        hint: PReg?,
        offset: usize,
        limit: usize?,
    ): RegTraversalIter {
        const ci = rc.index();
        return RegTraversalIter {
            is_fixed: fixed != null,
            fixed: fixed,
            use_hint: hint != null,
            hint: hint,
            preferred: RegTraversalCursor.init(env.preferred_regs_by_class[ci], rc, offset),
            non_preferred: RegTraversalCursor.init(env.non_preferred_regs_by_class[ci], rc, offset),
            limit: limit,
        };
    }

    pub fn next(*_): PReg? {
        if (_.is_fixed) {
            const r = _.fixed;
            _.fixed = null;
            return r;
        }
        const lim = _.limit orelse std.math.maxInt(usize);
        if (_.use_hint) {
            _.use_hint = false;
            if (h := _.hint) {
                if (h.hwEnc() < lim) {
                    return h;
                }
            }
        }
        while (reg := _.preferred.next()) {
            if (h := _.hint) {
                if (reg.eql(h)) {
                    continue;
                }
            }
            if (reg.hwEnc() >= lim) {
                continue;
            }
            return reg;
        }
        while (reg := _.non_preferred.next()) {
            if (h := _.hint) {
                if (reg.eql(h)) {
                    continue;
                }
            }
            if (reg.hwEnc() >= lim) {
                continue;
            }
            return reg;
        }
        return null;
    }
}

/// Allocation requirement for a bundle.
pub enum RequirementTag: u8 {
    Any = 0,
    Register = 1,
    FixedReg = 2,
    Limit = 3,
    Stack = 4,
    FixedStack = 5,
}

pub const Requirement = union(RequirementTag) {
    Any: void,
    Register: void,
    FixedReg: PReg,
    Limit: usize,
    Stack: void,
    FixedStack: PReg,

    pub fn isStack(): bool {
        return switch (_) {
            .Stack, .FixedStack => true,
            else => false,
        };
    }

    pub fn isReg(): bool {
        return switch (_) {
            .Register, .FixedReg, .Limit => true,
            else => false,
        };
    }

    /// Merge two requirements; returns `null` if they conflict.
    pub fn merge(other: Requirement): Requirement? {
        switch (_) {
            .Any => return other,
            .Register => return switch (other) {
                .Any, .Register => Requirement { .Register = VOID_UNIT },
                .Limit => |a| Requirement { .Limit = a },
                .FixedReg => |p| Requirement { .FixedReg = p },
                else => null,
            },
            .Stack => return switch (other) {
                .Any, .Stack => Requirement { .Stack = VOID_UNIT },
                .FixedStack => |p| Requirement { .FixedStack = p },
                else => null,
            },
            .Limit => |a| return switch (other) {
                .Any, .Register => Requirement { .Limit = a },
                .Limit => |b| Requirement { .Limit = if (a < b) a else b },
                .FixedReg => |p| if (a > p.hwEnc()) Requirement { .FixedReg = p } else null,
                else => null,
            },
            .FixedReg => |a| return switch (other) {
                .Any, .Register => Requirement { .FixedReg = a },
                .FixedReg => |b| if (a.eql(b)) Requirement { .FixedReg = a } else null,
                .Limit => |lim| if (lim > a.hwEnc()) Requirement { .FixedReg = a } else null,
                else => null,
            },
            .FixedStack => |a| return switch (other) {
                .Any, .Stack => Requirement { .FixedStack = a },
                .FixedStack => |b| if (a.eql(b)) Requirement { .FixedStack = a } else null,
                else => null,
            },
        }
    }
};

pub enum RequirementConflictAtTag: u8 {
    StackToReg = 0,
    RegToStack = 1,
    Other = 2,
}

pub struct RequirementConflictAt {
    pub kind: RequirementConflictAtTag = RequirementConflictAtTag.Other,
    pub point: ProgPoint = ProgPoint.invalid(),

    pub fn shouldTrimEdgesAroundSplit(): bool {
        return _.kind == RequirementConflictAtTag.Other;
    }

    pub fn suggestedSplitPoint(): ProgPoint {
        return _.point;
    }
}

pub struct RequirementResult {
    pub ok: bool = true,
    pub req: Requirement = Requirement { .Any = VOID_UNIT },
    pub conflict: RequirementConflictAt = RequirementConflictAt {},
}

/// State tracked per allocation by `RedundantMoveEliminator`.
pub enum RedundantMoveStateTag: u8 {
    None = 0,
    Orig = 1,
    Copy = 2,
}

pub struct RedundantMoveState {
    pub kind: RedundantMoveStateTag = RedundantMoveStateTag.None,
    pub orig_alloc: Allocation = Allocation.none(),
    pub vreg: VReg? = null,
}

pub struct RedundantMoveAction {
    pub elide: bool = false,
}

/// Tracks live copies between allocations within a basic block to elide redundant moves.
pub struct RedundantMoveEliminator {
    pub allocs: ManagedAutoMap<u32, RedundantMoveState> = ManagedAutoMap<u32, RedundantMoveState>.init(std.heap.page_allocator),
    pub reverse_allocs: ManagedAutoMap<u32, ManagedVec<u32> > = ManagedAutoMap<u32, ManagedVec<u32> >.init(std.heap.page_allocator),

    pub static fn init(): RedundantMoveEliminator {
        return RedundantMoveEliminator {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        let slot: usize = 0;
        const nslots = _.reverse_allocs.slotCount();
        while (slot < nslots) : (slot += 1) {
            if (_.reverse_allocs.isOccupied(slot)) {
                _.reverse_allocs.valuePtrAt(slot).deinit();
            }
        }
        _.reverse_allocs.deinit();
        _.allocs.deinit();
    }

    pub fn clear(*_) {
        _.allocs.clearRetainingCapacity();
        let slot: usize = 0;
        const nslots = _.reverse_allocs.slotCount();
        while (slot < nslots) : (slot += 1) {
            if (_.reverse_allocs.isOccupied(slot)) {
                _.reverse_allocs.valuePtrAt(slot).clearRetainingCapacity();
            }
        }
    }

    pub fn clearAlloc(*_, a: Allocation) {
        const key = a.rawBits();
        if (copies := _.reverse_allocs.getPtr(key)) {
            for (to_inval of copies.items) {
                * = _.allocs.remove(to_inval);
            }
            copies.clearRetainingCapacity();
        }
        * = _.allocs.remove(key);
    }

    pub fn processMove(
        *_,
        alloc: std.mem.Allocator,
        src: Allocation,
        dst: Allocation,
        to_vreg: VReg?,
    ): !RedundantMoveAction {
        if (_.allocs.capacity() == 0) {
            _.allocs.alloc = alloc;
        }
        if (_.reverse_allocs.capacity() == 0) {
            _.reverse_allocs.alloc = alloc;
        }
        const src_state = _.allocs.get(src.rawBits()) orelse RedundantMoveState {};
        const dst_state = _.allocs.get(dst.rawBits()) orelse RedundantMoveState {};

        if (src.eql(dst) and to_vreg != null) {
            _.clearAlloc(dst);
            try _.allocs.put(dst.rawBits(), RedundantMoveState {
                kind: RedundantMoveStateTag.Orig,
                vreg: to_vreg,
            });
            return RedundantMoveAction { elide: true };
        }

        const src_vreg: VReg? = switch (src_state.kind) {
            .Copy, .Orig => src_state.vreg,
            .None => null,
        };
        const dst_vreg: VReg? = to_vreg orelse src_vreg;

        const elide = (dst_state.kind == RedundantMoveStateTag.Copy and dst_state.orig_alloc.eql(src)) or
            (src_state.kind == RedundantMoveStateTag.Copy and src_state.orig_alloc.eql(dst));

        if (!elide) {
            _.clearAlloc(dst);
        }

        if (src.isReg() or dst.isReg()) {
            try _.allocs.put(dst.rawBits(), RedundantMoveState {
                kind: RedundantMoveStateTag.Copy,
                orig_alloc: src,
                vreg: dst_vreg,
            });
            if (existing := _.reverse_allocs.getPtr(src.rawBits())) {
                try existing.push(dst.rawBits());
            } else {
                let v = ManagedVec<u32>.init(alloc);
                try v.push(dst.rawBits());
                try _.reverse_allocs.put(src.rawBits(), v);
            }
        }

        return RedundantMoveAction { elide: elide };
    }
}

/// Reusable context for Ion register allocation (`Ctx` in upstream).
pub struct IonCtx {
    pub cfginfo: CFGInfo = CFGInfo.empty(),
    pub cfginfo_ctx: CFGInfoCtx = CFGInfoCtx.init(),
    pub liveins: ManagedVec<IndexSet> = ManagedVec<IndexSet>.init(std.heap.page_allocator),
    pub liveouts: ManagedVec<IndexSet> = ManagedVec<IndexSet>.init(std.heap.page_allocator),
    pub blockparam_outs: ManagedVec<BlockparamOut> = ManagedVec<BlockparamOut>.init(std.heap.page_allocator),
    pub blockparam_ins: ManagedVec<BlockparamIn> = ManagedVec<BlockparamIn>.init(std.heap.page_allocator),

    pub ranges: ManagedVec<LiveRange> = ManagedVec<LiveRange>.init(std.heap.page_allocator),
    pub bundles: ManagedVec<LiveBundle> = ManagedVec<LiveBundle>.init(std.heap.page_allocator),
    pub spillsets: ManagedVec<SpillSet> = ManagedVec<SpillSet>.init(std.heap.page_allocator),
    pub vregs: ManagedVec<VRegData> = ManagedVec<VRegData>.init(std.heap.page_allocator),
    pub pregs: ManagedVec<PRegData> = ManagedVec<PRegData>.init(std.heap.page_allocator),
    pub allocation_queue: PrioQueue = PrioQueue.init(),

    pub spilled_bundles: ManagedVec<LiveBundleIndex> = ManagedVec<LiveBundleIndex>.init(std.heap.page_allocator),
    pub spillslots: ManagedVec<SpillSlotData> = ManagedVec<SpillSlotData>.init(std.heap.page_allocator),
    pub slots_by_class: [3]SpillSlotList = [SpillSlotList.init(), SpillSlotList.init(), SpillSlotList.init()],
    pub extra_spillslots_by_class: [3]ManagedVec<Allocation> = [
        ManagedVec<Allocation>.init(std.heap.page_allocator),
        ManagedVec<Allocation>.init(std.heap.page_allocator),
        ManagedVec<Allocation>.init(std.heap.page_allocator),
    ],
    pub preferred_victim_by_class: [3]PReg = [PReg.invalid(), PReg.invalid(), PReg.invalid()],
    pub multi_fixed_reg_fixups: ManagedVec<MultiFixedRegFixup> = ManagedVec<MultiFixedRegFixup>.init(std.heap.page_allocator),
    pub allocated_bundle_count: usize = 0,
    pub annotations_enabled: bool = false,

    pub conflict_set: ManagedAutoMap<u32, u8> = ManagedAutoMap<u32, u8>.init(std.heap.page_allocator),
    pub scratch_conflicts: ManagedVec<LiveBundleIndex> = ManagedVec<LiveBundleIndex>.init(std.heap.page_allocator),
    pub scratch_bundle: ManagedVec<LiveBundleIndex> = ManagedVec<LiveBundleIndex>.init(std.heap.page_allocator),
    pub scratch_vreg_ranges: ManagedVec<LiveRangeIndex> = ManagedVec<LiveRangeIndex>.init(std.heap.page_allocator),
    pub scratch_workqueue: ManagedVec<Block> = ManagedVec<Block>.init(std.heap.page_allocator),
    pub scratch_workqueue_set: ManagedAutoMap<u32, u8> = ManagedAutoMap<u32, u8>.init(std.heap.page_allocator),
    pub scratch_operand_rewrites: ManagedAutoMap<usize, Operand> = ManagedAutoMap<usize, Operand>.init(std.heap.page_allocator),
    pub scratch_removed_lrs: ManagedAutoMap<u32, u8> = ManagedAutoMap<u32, u8>.init(std.heap.page_allocator),
    pub scratch_removed_lrs_vregs: ManagedAutoMap<u32, u8> = ManagedAutoMap<u32, u8>.init(std.heap.page_allocator),

    pub output: Output = Output.empty(),

    pub static fn init(): IonCtx {
        return IonCtx {};
    }

    pub fn reset(*_, alloc: std.mem.Allocator) {
        if (_.liveins.buf.len == 0) _.liveins.alloc = alloc;
        if (_.liveouts.buf.len == 0) _.liveouts.alloc = alloc;
        if (_.blockparam_outs.buf.len == 0) _.blockparam_outs.alloc = alloc;
        if (_.blockparam_ins.buf.len == 0) _.blockparam_ins.alloc = alloc;
        if (_.ranges.buf.len == 0) _.ranges.alloc = alloc;
        if (_.bundles.buf.len == 0) _.bundles.alloc = alloc;
        if (_.spillsets.buf.len == 0) _.spillsets.alloc = alloc;
        if (_.vregs.buf.len == 0) _.vregs.alloc = alloc;
        if (_.pregs.buf.len == 0) _.pregs.alloc = alloc;
        if (_.spilled_bundles.buf.len == 0) _.spilled_bundles.alloc = alloc;
        if (_.spillslots.buf.len == 0) _.spillslots.alloc = alloc;
        if (_.multi_fixed_reg_fixups.buf.len == 0) _.multi_fixed_reg_fixups.alloc = alloc;
        if (_.conflict_set.capacity() == 0) _.conflict_set.alloc = alloc;
        if (_.scratch_conflicts.buf.len == 0) _.scratch_conflicts.alloc = alloc;
        if (_.scratch_bundle.buf.len == 0) _.scratch_bundle.alloc = alloc;
        if (_.scratch_vreg_ranges.buf.len == 0) _.scratch_vreg_ranges.alloc = alloc;
        if (_.scratch_workqueue.buf.len == 0) _.scratch_workqueue.alloc = alloc;
        if (_.scratch_workqueue_set.capacity() == 0) _.scratch_workqueue_set.alloc = alloc;
        if (_.scratch_operand_rewrites.capacity() == 0) _.scratch_operand_rewrites.alloc = alloc;
        if (_.scratch_removed_lrs.capacity() == 0) _.scratch_removed_lrs.alloc = alloc;
        if (_.scratch_removed_lrs_vregs.capacity() == 0) _.scratch_removed_lrs_vregs.alloc = alloc;
        if (_.output.edits.buf.len == 0) _.output.edits.alloc = alloc;
        if (_.output.allocs.buf.len == 0) _.output.allocs.alloc = alloc;
        if (_.output.inst_alloc_offsets.buf.len == 0) _.output.inst_alloc_offsets.alloc = alloc;
        if (_.output.debug_locations.buf.len == 0) _.output.debug_locations.alloc = alloc;

        let i: usize = 0;
        while (i < _.liveins.items.len) : (i += 1) {
            _.liveins.items[i].deinit(alloc);
        }
        _.liveins.clearRetainingCapacity();

        i = 0;
        while (i < _.liveouts.items.len) : (i += 1) {
            _.liveouts.items[i].deinit(alloc);
        }
        _.liveouts.clearRetainingCapacity();

        _.blockparam_outs.clearRetainingCapacity();
        _.blockparam_ins.clearRetainingCapacity();

        i = 0;
        while (i < _.ranges.items.len) : (i += 1) {
            _.ranges.items[i].deinit(alloc);
        }
        _.ranges.clearRetainingCapacity();

        i = 0;
        while (i < _.bundles.items.len) : (i += 1) {
            _.bundles.items[i].deinit(alloc);
        }
        _.bundles.clearRetainingCapacity();

        _.spillsets.clearRetainingCapacity();

        i = 0;
        while (i < _.vregs.items.len) : (i += 1) {
            _.vregs.items[i].deinit(alloc);
        }
        _.vregs.clearRetainingCapacity();

        i = 0;
        while (i < _.pregs.items.len) : (i += 1) {
            _.pregs.items[i].is_stack = false;
            _.pregs.items[i].allocations.clear();
        }

        _.allocation_queue.clear();
        _.spilled_bundles.clearRetainingCapacity();

        i = 0;
        while (i < _.spillslots.items.len) : (i += 1) {
            _.spillslots.items[i].deinit(alloc);
        }
        _.spillslots.clearRetainingCapacity();

        i = 0;
        while (i < 3) : (i += 1) {
            _.slots_by_class[i].clear();
            if (_.slots_by_class[i].slots.buf.len == 0) _.slots_by_class[i].slots.alloc = alloc;
            _.extra_spillslots_by_class[i].clearRetainingCapacity();
            if (_.extra_spillslots_by_class[i].buf.len == 0) _.extra_spillslots_by_class[i].alloc = alloc;
            _.preferred_victim_by_class[i] = PReg.invalid();
        }

        _.multi_fixed_reg_fixups.clearRetainingCapacity();
        _.allocated_bundle_count = 0;
        _.conflict_set.clearRetainingCapacity();
        _.scratch_conflicts.clearRetainingCapacity();
        _.scratch_bundle.clearRetainingCapacity();
        _.scratch_vreg_ranges.clearRetainingCapacity();
        _.scratch_workqueue.clearRetainingCapacity();
        _.scratch_workqueue_set.clearRetainingCapacity();
        _.scratch_operand_rewrites.clearRetainingCapacity();
        _.scratch_removed_lrs.clearRetainingCapacity();
        _.scratch_removed_lrs_vregs.clearRetainingCapacity();
        _.output.clear();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.reset(alloc);
        _.cfginfo.deinit(alloc);
        _.cfginfo_ctx.deinit(alloc);
        _.liveins.deinit();
        _.liveouts.deinit();
        _.blockparam_outs.deinit();
        _.blockparam_ins.deinit();
        _.ranges.deinit();
        _.bundles.deinit();
        _.spillsets.deinit();
        _.vregs.deinit();
        let i: usize = 0;
        while (i < _.pregs.items.len) : (i += 1) {
            _.pregs.items[i].deinit(alloc);
        }
        _.pregs.deinit();
        _.allocation_queue.deinit(alloc);
        _.spilled_bundles.deinit();
        _.spillslots.deinit();
        i = 0;
        while (i < 3) : (i += 1) {
            _.slots_by_class[i].deinit(alloc);
            _.extra_spillslots_by_class[i].deinit();
        }
        _.multi_fixed_reg_fixups.deinit();
        _.conflict_set.deinit();
        _.scratch_conflicts.deinit();
        _.scratch_bundle.deinit();
        _.scratch_vreg_ranges.deinit();
        _.scratch_workqueue.deinit();
        _.scratch_workqueue_set.deinit();
        _.scratch_operand_rewrites.deinit();
        _.scratch_removed_lrs.deinit();
        _.scratch_removed_lrs_vregs.deinit();
        _.output.deinit(alloc);
    }

    pub fn addRange(*_, alloc: std.mem.Allocator, r: CodeRange): !LiveRangeIndex {
        const idx = LiveRangeIndex.new(_.ranges.items.len);
        if (_.ranges.buf.len == 0) _.ranges.alloc = alloc;
        try _.ranges.push(LiveRange {
            range: r,
            uses: ManagedVec<Use>.init(alloc),
        });
        return idx;
    }

    pub fn addBundle(*_, alloc: std.mem.Allocator): !LiveBundleIndex {
        const idx = LiveBundleIndex.new(_.bundles.items.len);
        if (_.bundles.buf.len == 0) _.bundles.alloc = alloc;
        try _.bundles.push(LiveBundle {
            ranges: ManagedVec<LiveRangeListEntry>.init(alloc),
        });
        return idx;
    }
}

/// Active Ion allocation environment combining allocator, `Function`, `MachineEnv`, and `IonCtx`.
pub struct IonEnv {
    pub alloc: std.mem.Allocator,
    pub func: Function,
    pub env: *const MachineEnv,
    pub ctx: *IonCtx,

    pub static fn init(
        alloc: std.mem.Allocator,
        func: Function,
        env: *const MachineEnv,
        ctx: *IonCtx,
    ): IonEnv {
        ctx.reset(alloc);
        return IonEnv {
            alloc: alloc,
            func: func,
            env: env,
            ctx: ctx,
        };
    }

    pub fn vreg(idx: VRegIndex): VReg {
        const rc = _.ctx.vregs.items[idx.index()].reg_class.?;
        return VReg.new(idx.index(), rc);
    }

    pub fn observeVregClass(*_, vr: VReg) {
        const idx = vr.vreg();
        if (idx < _.ctx.vregs.items.len) {
            _.ctx.vregs.items[idx].reg_class = vr.regClass();
        }
    }

    pub fn isVregUsed(idx: VRegIndex): bool {
        return _.ctx.vregs.items[idx.index()].reg_class != null;
    }

    pub fn isStartOfBlock(pos: ProgPoint): bool {
        const blk = _.ctx.cfginfo.insn_block.items[pos.inst().index()];
        return pos.eql(_.ctx.cfginfo.block_entry.items[blk.index()]);
    }

    pub fn isEndOfBlock(pos: ProgPoint): bool {
        const blk = _.ctx.cfginfo.insn_block.items[pos.inst().index()];
        return pos.eql(_.ctx.cfginfo.block_exit.items[blk.index()]);
    }

    pub fn getAlloc(inst: Inst, slot: usize): Allocation {
        const off: usize = @as(usize, _.ctx.output.inst_alloc_offsets.items[inst.index()]);
        return _.ctx.output.allocs.items[off + slot];
    }

    pub fn setAlloc(*_, inst: Inst, slot: usize, a: Allocation) {
        const off: usize = @as(usize, _.ctx.output.inst_alloc_offsets.items[inst.index()]);
        _.ctx.output.allocs.items[off + slot] = a;
    }

    pub fn getAllocForRange(r: LiveRangeIndex): Allocation {
        const b = _.ctx.ranges.items[r.index()].bundle;
        let bdata = &_.ctx.bundles.items[b.index()];
        if (!bdata.allocation.isNone()) {
            return bdata.allocation;
        }
        let ss = &_.ctx.spillsets.items[bdata.spillset.index()];
        return _.ctx.spillslots.items[ss.slot.index()].alloc;
    }

    pub fn requirementFromOperand(op: Operand): Requirement {
        return switch (op.constraint()) {
            .FixedReg => |preg| if (_.ctx.pregs.items[preg.index()].is_stack)
                Requirement { .FixedStack = preg }
            else
                Requirement { .FixedReg = preg },
            .Reg, .Reuse => Requirement { .Register = VOID_UNIT },
            .Limit => |m| Requirement { .Limit = m },
            .Stack => Requirement { .Stack = VOID_UNIT },
            .Any => Requirement { .Any = VOID_UNIT },
        };
    }

    pub fn computeRequirement(bundle: LiveBundleIndex): RequirementResult {
        let req = Requirement { .Any = VOID_UNIT };
        let last_pos = ProgPoint.before(Inst.new(0));
        const ranges = _.ctx.bundles.items[bundle.index()].ranges.items;
        for (entry of ranges) {
            const uses = _.ctx.ranges.items[entry.index.index()].uses.items;
            for (u of uses) {
                const r = _.requirementFromOperand(u.operand);
                if (merged := req.merge(r)) {
                    req = merged;
                    last_pos = u.pos;
                } else {
                    if (req.isStack() and r.isReg()) {
                        return RequirementResult {
                            ok: false,
                            conflict: RequirementConflictAt {
                                kind: RequirementConflictAtTag.StackToReg,
                                point: u.pos,
                            },
                        };
                    } else if (req.isReg() and r.isStack()) {
                        return RequirementResult {
                            ok: false,
                            conflict: RequirementConflictAt {
                                kind: RequirementConflictAtTag.RegToStack,
                                point: last_pos,
                            },
                        };
                    } else {
                        return RequirementResult {
                            ok: false,
                            conflict: RequirementConflictAt {
                                kind: RequirementConflictAtTag.Other,
                                point: u.pos,
                            },
                        };
                    }
                }
            }
        }
        return RequirementResult { ok: true, req: req };
    }

    pub fn mergeBundleRequirements(a: LiveBundleIndex, b: LiveBundleIndex): Requirement? {
        const ra = _.computeRequirement(a);
        if (!ra.ok) {
            return null;
        }
        const rb = _.computeRequirement(b);
        if (!rb.ok) {
            return null;
        }
        return ra.req.merge(rb.req);
    }

    pub fn computeBundlePrio(bundle: LiveBundleIndex): u32 {
        let total: u32 = 0;
        for (entry of _.ctx.bundles.items[bundle.index()].ranges.items) {
            total += @as(u32, @intCast(entry.range.len()));
        }
        return total;
    }

    pub fn computeBundleLimit(bundle: LiveBundleIndex): u8? {
        let limit: u8? = null;
        for (entry of _.ctx.bundles.items[bundle.index()].ranges.items) {
            for (u of _.ctx.ranges.items[entry.index.index()].uses.items) {
                switch (u.operand.constraint()) {
                    .Limit => |cur| {
                        const c8: u8 = @intCast(cur);
                        if (prev := limit) {
                            limit = if (prev < c8) prev else c8;
                        } else {
                            limit = c8;
                        }
                    },
                    .FixedReg, .Stack => break,
                    else => {},
                }
            }
        }
        return limit;
    }
}
