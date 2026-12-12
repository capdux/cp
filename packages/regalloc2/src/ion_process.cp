// Ion backtracking bundle allocation, eviction, splitting, and minimal-bundle fallback.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/process.rs`.

const std = @import("std");
import { Inst } from "./entity_index.cp";
import {
    Allocation,
    InstPosition,
    OperandConstraint,
    OperandConstraintTag,
    OperandKind,
    PReg,
    ProgPoint,
    RegAllocError,
    VOID_UNIT,
} from "./types.cp";
import {
    BUNDLE_MAX_NORMAL_SPILL_WEIGHT,
    CodeRange,
    IonEnv,
    LiveBundleIndex,
    LiveRangeFlag,
    LiveRangeIndex,
    LiveRangeKey,
    LiveRangeListEntry,
    MAX_SPLITS_PER_SPILLSET,
    MINIMAL_BUNDLE_SPILL_WEIGHT,
    MINIMAL_FIXED_BUNDLE_SPILL_WEIGHT,
    MINIMAL_LIMITED_BUNDLE_SPILL_WEIGHT,
    PRegIndex,
    RegTraversalIter,
    Requirement,
    SpillWeight,
    spillWeightFromConstraint,
    Use,
    VRegIndex,
} from "./ion_data.cp";

pub enum AllocRegResultTag: u8 {
    Allocated = 0,
    Conflict = 1,
    ConflictWithFixed = 2,
    ConflictHighCost = 3,
}

pub struct AllocRegResult {
    pub kind: AllocRegResultTag = AllocRegResultTag.ConflictHighCost,
    pub alloc: Allocation = Allocation.none(),
    pub first_conflict: ProgPoint = ProgPoint.invalid(),
    pub fixed_max_cost: u32 = 0,
}

/// Compute the minimal range that covers a given use in a minimal bundle.
pub fn minimalRangeForUse(u: Use): CodeRange {
    const early = ProgPoint.before(u.pos.inst());
    const late = ProgPoint.after(u.pos.inst());
    const next_early = ProgPoint.before(u.pos.inst().next());
    if (u.pos.pos() == InstPosition.Before and u.operand.kind() == OperandKind.Def) {
        return CodeRange { start: early, end: next_early };
    }
    if (u.pos.pos() == InstPosition.Before and u.operand.kind() == OperandKind.Use) {
        return CodeRange { start: early, end: late };
    }
    if (u.pos.pos() == InstPosition.After and u.operand.kind() == OperandKind.Def) {
        return CodeRange { start: late, end: next_early };
    }
    return CodeRange { start: early, end: next_early };
}

pub fn recomputeRangeProperties(env: *IonEnv, range: LiveRangeIndex) {
    const rdata = &env.ctx.ranges.items[range.index()];
    let w = SpillWeight.zero();
    for (u of rdata.uses.items) {
        w = w.add(SpillWeight.fromBits(u.weight));
    }
    rdata.setUsesSpillWeight(w);
    if (rdata.uses.items.len > 0 and rdata.uses.items[0].operand.kind() == OperandKind.Def) {
        rdata.setFlag(LiveRangeFlag.StartsAtDef);
    }
}

pub fn recomputeBundleProperties(env: *IonEnv, bundle: LiveBundleIndex) {
    const bidx = bundle.index();
    const num_ranges = env.ctx.bundles.items[bidx].ranges.items.len;
    if (num_ranges == 0) {
        return;
    }
    const first_range = env.ctx.bundles.items[bidx].ranges.items[0].index;
    const first_rdata = &env.ctx.ranges.items[first_range.index()];

    env.ctx.bundles.items[bidx].prio = env.computeBundlePrio(bundle);
    env.ctx.bundles.items[bidx].limit = env.computeBundleLimit(bundle);

    let minimal = false;
    let fixed = false;
    let fixed_def = false;
    let stack = false;

    if (first_rdata.vreg.isInvalid()) {
        minimal = true;
        fixed = true;
    } else if (num_ranges == 1) {
        for (u of first_rdata.uses.items) {
            switch (u.operand.constraint()) {
                .FixedReg => {
                    fixed = true;
                    if (u.operand.kind() == OperandKind.Def) {
                        fixed_def = true;
                    }
                },
                .Stack => {
                    stack = true;
                },
                else => {},
            }
            if (stack and fixed) {
                break;
            }
        }
        if (first_rdata.uses.items.len == 0) {
            minimal = true;
        } else if (first_rdata.uses.items.len == 1) {
            const min_r = minimalRangeForUse(first_rdata.uses.items[0]);
            minimal = min_r.contains(first_rdata.range);
        } else {
            minimal = false;
        }
    } else {
        minimal = false;
    }

    let spill_weight: u32 = 0;
    if (minimal) {
        if (fixed) {
            spill_weight = MINIMAL_FIXED_BUNDLE_SPILL_WEIGHT;
        } else if (lim := env.ctx.bundles.items[bidx].limit) {
            spill_weight = MINIMAL_LIMITED_BUNDLE_SPILL_WEIGHT - @as(u32, lim);
        } else {
            spill_weight = MINIMAL_BUNDLE_SPILL_WEIGHT;
        }
    } else {
        let total = SpillWeight.zero();
        for (entry of env.ctx.bundles.items[bidx].ranges.items) {
            total = total.add(env.ctx.ranges.items[entry.index.index()].usesSpillWeight());
        }
        const prio = env.ctx.bundles.items[bidx].prio;
        if (prio > 0) {
            const fw = total.toInt() / prio;
            spill_weight = if (fw < BUNDLE_MAX_NORMAL_SPILL_WEIGHT) fw else BUNDLE_MAX_NORMAL_SPILL_WEIGHT;
        } else {
            spill_weight = 0;
        }
    }

    env.ctx.bundles.items[bidx].setCachedSpillWeightAndProps(
        spill_weight,
        minimal,
        fixed,
        fixed_def,
        stack,
    );
}

pub fn minimalBundle(env: *const IonEnv, bundle: LiveBundleIndex): bool {
    return env.ctx.bundles.items[bundle.index()].cachedMinimal();
}

pub fn bundleSpillWeight(env: *const IonEnv, bundle: LiveBundleIndex): u32 {
    return env.ctx.bundles.items[bundle.index()].cachedSpillWeight();
}

pub fn maximumSpillWeightInBundleSet(env: *const IonEnv, bundles: []const LiveBundleIndex): u32 {
    let max_w: u32 = 0;
    for (b of bundles) {
        const w = env.ctx.bundles.items[b.index()].cachedSpillWeight();
        if (w > max_w) {
            max_w = w;
        }
    }
    return max_w;
}

pub fn getOrCreateSpillBundle(
    env: *IonEnv,
    bundle: LiveBundleIndex,
    create_if_absent: bool,
): !LiveBundleIndex? {
    const ssidx = env.ctx.bundles.items[bundle.index()].spillset;
    const existing = env.ctx.spillsets.items[ssidx.index()].spill_bundle;
    if (existing.isValid()) {
        return existing;
    }
    if (!create_if_absent) {
        return null;
    }
    const idx = try env.ctx.addBundle(env.alloc);
    env.ctx.spillsets.items[ssidx.index()].spill_bundle = idx;
    env.ctx.bundles.items[idx.index()].spillset = ssidx;
    try env.ctx.spilled_bundles.append(env.alloc, idx);
    return idx;
}

/// Attempt to allocate `bundle` to physical register `reg`, populating `conflicts` on overlap.
pub fn tryToAllocateBundleToReg(
    env: *IonEnv,
    bundle: LiveBundleIndex,
    reg: PRegIndex,
    max_allowable_cost: u32?,
    conflicts: *std.ArrayListUnmanaged(LiveBundleIndex),
): !AllocRegResult {
    const alloc = env.alloc;
    conflicts.clearRetainingCapacity();
    env.ctx.conflict_set.clearRetainingCapacity();

    let max_conflict_weight: u32 = 0;
    let first_conflict: ProgPoint? = null;

    const bundle_ranges = env.ctx.bundles.items[bundle.index()].ranges.items;
    const preg_entries = env.ctx.pregs.items[reg.index()].allocations.entries.items;

    let preg_pos: usize = env.ctx.pregs.items[reg.index()].allocations.lowerBound(bundle_ranges[0].range.start.toIndex());

    for (entry of bundle_ranges) {
        const key = LiveRangeKey.fromRange(entry.range);
        while (preg_pos < preg_entries.len and preg_entries[preg_pos].key.end <= key.start) {
            preg_pos += 1;
        }
        if (preg_pos >= preg_entries.len) {
            break;
        }
        while (preg_pos < preg_entries.len and preg_entries[preg_pos].key.start < key.end) {
            const pentry = preg_entries[preg_pos];
            preg_pos += 1;

            if (pentry.val.isValid()) {
                const conflict_bundle = env.ctx.ranges.items[pentry.val.index()].bundle;
                let gop = try env.ctx.conflict_set.getOrPut(alloc, conflict_bundle.raw);
                if (!gop.found_existing) {
                    try conflicts.append(alloc, conflict_bundle);
                    const cw = env.ctx.bundles.items[conflict_bundle.index()].cachedSpillWeight();
                    if (cw > max_conflict_weight) {
                        max_conflict_weight = cw;
                    }
                    if (max_cost := max_allowable_cost) {
                        if (max_conflict_weight > max_cost) {
                            return AllocRegResult { kind: AllocRegResultTag.ConflictHighCost };
                        }
                    }
                }
                if (first_conflict == null) {
                    const pt = if (pentry.key.start > key.start) pentry.key.start else key.start;
                    first_conflict = ProgPoint.fromIndex(pt);
                }
            } else {
                return AllocRegResult {
                    kind: AllocRegResultTag.ConflictWithFixed,
                    fixed_max_cost: max_conflict_weight,
                    first_conflict: ProgPoint.fromIndex(pentry.key.start),
                };
            }
        }
        // Step back one in case the last overlapping preg entry also overlaps the next bundle range.
        if (preg_pos > 0 and preg_entries[preg_pos - 1].key.end > key.end) {
            preg_pos -= 1;
        }
    }

    if (conflicts.items.len > 0) {
        return AllocRegResult {
            kind: AllocRegResultTag.Conflict,
            first_conflict: first_conflict.?,
        };
    }

    // No conflicts: assign `bundle` to `reg` and insert all ranges into `reg`'s interval set.
    const preg = PReg.fromIndex(reg.index());
    const reg_alloc = Allocation.reg(preg);
    env.ctx.bundles.items[bundle.index()].allocation = reg_alloc;
    for (entry of env.ctx.bundles.items[bundle.index()].ranges.items) {
        const key = LiveRangeKey.fromRange(entry.range);
        const inserted = try env.ctx.pregs.items[reg.index()].allocations.insert(alloc, key, entry.index);
        std.debug.assert(inserted);
    }

    return AllocRegResult {
        kind: AllocRegResultTag.Allocated,
        alloc: reg_alloc,
    };
}

/// Evict `bundle` from its assigned register and re-enqueue it.
pub fn evictBundle(env: *IonEnv, bundle: LiveBundleIndex): !void {
    const cur_alloc = env.ctx.bundles.items[bundle.index()].allocation;
    const maybe_preg = cur_alloc.asReg();
    if (maybe_preg == null) {
        return;
    }
    const preg = maybe_preg.?;
    env.ctx.bundles.items[bundle.index()].allocation = Allocation.none();
    for (entry of env.ctx.bundles.items[bundle.index()].ranges.items) {
        env.ctx.pregs.items[preg.index()].allocations.remove(LiveRangeKey.fromRange(entry.range));
    }
    const prio: usize = @as(usize, env.ctx.bundles.items[bundle.index()].prio);
    try env.ctx.allocation_queue.insert(env.alloc, bundle, prio, PReg.invalid());
}

fn bundleSpansHotAndCold(env: *const IonEnv, bundle: LiveBundleIndex): bool {
    if (!env.ctx.cfginfo.any_cold) {
        return false;
    }
    let seen_hot = false;
    let seen_cold = false;
    for (entry of env.ctx.bundles.items[bundle.index()].ranges.items) {
        const first = env.ctx.cfginfo.insn_block.items[entry.range.start.inst().index()].index();
        const last = env.ctx.cfginfo.insn_block.items[entry.range.end.prev().inst().index()].index();
        let blk = first;
        while (blk <= last) : (blk += 1) {
            if (env.ctx.cfginfo.cold.items[blk]) {
                seen_cold = true;
            } else {
                seen_hot = true;
            }
            if (seen_hot and seen_cold) {
                return true;
            }
        }
    }
    return false;
}

/// Split off the cold portion of a bundle spanning hot and cold blocks.
pub fn trySplitOffCold(env: *IonEnv, bundle: LiveBundleIndex, hint: PReg): !bool {
    if (!bundleSpansHotAndCold(env, bundle)) {
        return false;
    }
    const alloc = env.alloc;
    env.ctx.output.stats.splits_hot_cold += 1;

    let orig_ranges = env.ctx.bundles.items[bundle.index()].ranges;
    env.ctx.bundles.items[bundle.index()].ranges = std.ArrayListUnmanaged(LiveRangeListEntry).empty;
    defer orig_ranges.deinit(alloc);

    let hot = std.ArrayListUnmanaged(LiveRangeListEntry).empty;
    errdefer hot.deinit(alloc);
    let cold = std.ArrayListUnmanaged(LiveRangeListEntry).empty;
    errdefer cold.deinit(alloc);

    for (entry of orig_ranges.items) {
        const end = entry.range.end;
        const first_lr = entry.index;
        let lr = first_lr;
        let next_use: usize = 0;
        let first_piece_uses: usize = 0;

        while (true) {
            const start_pp = env.ctx.ranges.items[lr.index()].range.start;
            const blk = env.ctx.cfginfo.insn_block.items[start_pp.inst().index()].index();
            const is_cold = env.ctx.cfginfo.cold.items[blk];

            let next_blk = blk + 1;
            while (next_blk < env.ctx.cfginfo.block_entry.items.len and
                env.ctx.cfginfo.block_entry.items[next_blk].lt(end) and
                env.ctx.cfginfo.cold.items[next_blk] == is_cold)
            {
                next_blk += 1;
            }

            const cut: ProgPoint? = if (next_blk < env.ctx.cfginfo.block_entry.items.len and
                env.ctx.cfginfo.block_entry.items[next_blk].lt(end))
                env.ctx.cfginfo.block_entry.items[next_blk]
            else
                null;

            const first_use = next_use;
            const orig_uses = env.ctx.ranges.items[first_lr.index()].uses.items;
            if (cut_pt := cut) {
                let cnt: usize = 0;
                while (first_use + cnt < orig_uses.len and orig_uses[first_use + cnt].pos.lt(cut_pt)) {
                    cnt += 1;
                }
                next_use = first_use + cnt;
            } else {
                next_use = orig_uses.len;
            }

            if (lr.eql(first_lr)) {
                first_piece_uses = next_use;
            } else {
                try env.ctx.ranges.items[lr.index()].uses.appendSlice(alloc, orig_uses[first_use..next_use]);
                recomputeRangeProperties(env, lr);
            }

            let rest_lr: LiveRangeIndex? = null;
            if (cut_pt := cut) {
                const new_lr = try env.ctx.addRange(alloc, CodeRange { start: cut_pt, end: end });
                const vr = env.ctx.ranges.items[lr.index()].vreg;
                env.ctx.ranges.items[new_lr.index()].vreg = vr;
                env.ctx.ranges.items[lr.index()].range.end = cut_pt;
                try env.ctx.vregs.items[vr.index()].ranges.append(alloc, LiveRangeListEntry {
                    range: env.ctx.ranges.items[new_lr.index()].range,
                    index: new_lr,
                });
                rest_lr = new_lr;
            }

            const piece = LiveRangeListEntry {
                range: env.ctx.ranges.items[lr.index()].range,
                index: lr,
            };
            if (is_cold) {
                try cold.append(alloc, piece);
            } else {
                try hot.append(alloc, piece);
            }

            if (next_lr := rest_lr) {
                lr = next_lr;
            } else {
                break;
            }
        }

        if (!lr.eql(first_lr)) {
            env.ctx.ranges.items[first_lr.index()].uses.items.len = first_piece_uses;
            recomputeRangeProperties(env, first_lr);
        }
    }

    const spillset = env.ctx.bundles.items[bundle.index()].spillset;
    const cold_bundle = try env.ctx.addBundle(alloc);
    env.ctx.bundles.items[cold_bundle.index()].spillset = spillset;
    for (entry of cold.items) {
        env.ctx.ranges.items[entry.index.index()].bundle = cold_bundle;
    }
    env.ctx.bundles.items[cold_bundle.index()].ranges = cold;

    for (entry of hot.items) {
        env.ctx.ranges.items[entry.index.index()].bundle = bundle;
    }
    env.ctx.bundles.items[bundle.index()].ranges = hot;

    const pair: [2]LiveBundleIndex = [bundle, cold_bundle];
    for (b of pair) {
        recomputeBundleProperties(env, b);
        try env.ctx.allocation_queue.insert(alloc, b, @as(usize, env.ctx.bundles.items[b.index()].prio), hint);
    }
    return true;
}

struct NewVRegLr {
    vreg: VRegIndex,
    lr: LiveRangeIndex,
}

/// Fallback splitter: split `bundle` directly into minimal per-use bundles plus a spill bundle.
pub fn splitIntoMinimalBundles(env: *IonEnv, bundle: LiveBundleIndex, hint: PReg): !void {
    const alloc = env.alloc;
    env.ctx.output.stats.splits_all += 1;
    env.ctx.scratch_removed_lrs.clearRetainingCapacity();
    env.ctx.scratch_removed_lrs_vregs.clearRetainingCapacity();

    let new_lrs = std.ArrayListUnmanaged(NewVRegLr).empty;
    defer new_lrs.deinit(alloc);
    let new_bundles = std.ArrayListUnmanaged(LiveBundleIndex).empty;
    defer new_bundles.deinit(alloc);

    const spillset = env.ctx.bundles.items[bundle.index()].spillset;
    const spill = (try getOrCreateSpillBundle(env, bundle, true)).?;

    let spill_uses = std.ArrayListUnmanaged(Use).empty;
    defer spill_uses.deinit(alloc);

    let orig_ranges = env.ctx.bundles.items[bundle.index()].ranges;
    env.ctx.bundles.items[bundle.index()].ranges = std.ArrayListUnmanaged(LiveRangeListEntry).empty;
    defer orig_ranges.deinit(alloc);

    for (entry of orig_ranges.items) {
        const vreg = env.ctx.ranges.items[entry.index.index()].vreg;
        try env.ctx.scratch_removed_lrs.put(alloc, entry.index.raw, VOID_UNIT);
        try env.ctx.scratch_removed_lrs_vregs.put(alloc, vreg.raw, VOID_UNIT);

        let spill_range = entry.range;
        let spill_starts_def = false;

        let orig_uses = env.ctx.ranges.items[entry.index.index()].uses;
        env.ctx.ranges.items[entry.index.index()].uses = std.ArrayListUnmanaged(Use).empty;
        defer orig_uses.deinit(alloc);

        for (u of orig_uses.items) {
            const is_def = u.operand.kind() == OperandKind.Def;
            if (std.meta.activeTag(u.operand.constraint()) == OperandConstraintTag.Any) {
                try spill_uses.append(alloc, u);
                spill_starts_def = spill_starts_def or is_def;
                continue;
            }
            if (is_def) {
                spill_range.start = ProgPoint.before(u.pos.inst().next());
            }

            const cr = minimalRangeForUse(u);
            const lr = try env.ctx.addRange(alloc, cr);
            try new_lrs.append(alloc, NewVRegLr { vreg: vreg, lr: lr });
            try env.ctx.ranges.items[lr.index()].uses.append(alloc, u);
            env.ctx.ranges.items[lr.index()].vreg = vreg;

            const nb = try env.ctx.addBundle(alloc);
            env.ctx.ranges.items[lr.index()].bundle = nb;
            env.ctx.bundles.items[nb.index()].spillset = spillset;
            try env.ctx.bundles.items[nb.index()].ranges.append(alloc, LiveRangeListEntry {
                range: cr,
                index: lr,
            });
            try new_bundles.append(alloc, nb);

            if (is_def) {
                env.ctx.ranges.items[lr.index()].setFlag(LiveRangeFlag.StartsAtDef);
            }
        }

        if (!spill_range.isEmpty()) {
            const spill_lr = try env.ctx.addRange(alloc, spill_range);
            env.ctx.ranges.items[spill_lr.index()].vreg = vreg;
            env.ctx.ranges.items[spill_lr.index()].bundle = spill;
            try env.ctx.ranges.items[spill_lr.index()].uses.appendSlice(alloc, spill_uses.items);
            spill_uses.clearRetainingCapacity();
            try new_lrs.append(alloc, NewVRegLr { vreg: vreg, lr: spill_lr });
            if (spill_starts_def) {
                env.ctx.ranges.items[spill_lr.index()].setFlag(LiveRangeFlag.StartsAtDef);
            }
            try env.ctx.bundles.items[spill.index()].ranges.append(alloc, LiveRangeListEntry {
                range: spill_range,
                index: spill_lr,
            });
        } else {
            spill_uses.clearRetainingCapacity();
        }
    }

    // Filter removed LRs from affected vregs.
    let v_it = env.ctx.scratch_removed_lrs_vregs.keyIterator();
    while (vraw := v_it.next()) {
        const vr_ranges = &env.ctx.vregs.items[@as(usize, vraw.*)].ranges;
        let wi: usize = 0;
        let ri: usize = 0;
        while (ri < vr_ranges.items.len) : (ri += 1) {
            if (!env.ctx.scratch_removed_lrs.contains(vr_ranges.items[ri].index.raw)) {
                vr_ranges.items[wi] = vr_ranges.items[ri];
                wi += 1;
            }
        }
        vr_ranges.items.len = wi;
    }
    env.ctx.scratch_removed_lrs_vregs.clearRetainingCapacity();

    for (item of new_lrs.items) {
        const r = env.ctx.ranges.items[item.lr.index()].range;
        try env.ctx.vregs.items[item.vreg.index()].ranges.append(alloc, LiveRangeListEntry {
            range: r,
            index: item.lr,
        });
    }

    for (nb of new_bundles.items) {
        if (env.ctx.bundles.items[nb.index()].ranges.items.len > 0) {
            recomputeBundleProperties(env, nb);
            try env.ctx.allocation_queue.insert(alloc, nb, @as(usize, env.ctx.bundles.items[nb.index()].prio), hint);
        }
    }
}

/// Split `bundle` at `split_at_in` and requeue both halves.
pub fn splitAndRequeueBundle(
    env: *IonEnv,
    bundle: LiveBundleIndex,
    split_at_in: ProgPoint,
    hint: PReg,
    trim_ends_in: bool,
): !void {
    const alloc = env.alloc;
    env.ctx.output.stats.splits += 1;
    let split_at = split_at_in;
    let trim_ends = trim_ends_in;

    const spillset = env.ctx.bundles.items[bundle.index()].spillset;
    if (env.ctx.spillsets.items[spillset.index()].splits >= MAX_SPLITS_PER_SPILLSET) {
        try splitIntoMinimalBundles(env, bundle, hint);
        return;
    }
    env.ctx.spillsets.items[spillset.index()].splits += 1;

    const branges = env.ctx.bundles.items[bundle.index()].ranges.items;
    const bundle_start = branges[0].range.start;
    const bundle_end = branges[branges.len - 1].range.end;

    if (bundle_end.prev().inst().eql(bundle_start.inst())) {
        try splitIntoMinimalBundles(env, bundle, hint);
        return;
    }

    if (split_at.eql(bundle_start)) {
        let first_use: ProgPoint? = null;
        outer: for (entry of branges) {
            for (u of env.ctx.ranges.items[entry.index.index()].uses.items) {
                first_use = u.pos;
                break :outer;
            }
        }
        if (pos := first_use) {
            if (pos.inst().eql(bundle_start.inst())) {
                split_at = ProgPoint.before(pos.inst().next());
            } else {
                split_at = ProgPoint.before(pos.inst());
            }
        } else {
            split_at = ProgPoint.before(bundle_start.inst().next());
        }
    } else {
        if (split_at.pos() == InstPosition.After) {
            split_at = split_at.next();
        }
        if (split_at.ge(bundle_end)) {
            split_at = split_at.prev().prev();
        }
    }

    if (split_at.le(bundle_start) or split_at.ge(bundle_end)) {
        try splitIntoMinimalBundles(env, bundle, hint);
        return;
    }

    let last_lr_in_old: usize = 0;
    let first_lr_in_new: usize = 0;
    let i: usize = 0;
    while (i < branges.len) : (i += 1) {
        const entry = branges[i];
        if (split_at.gt(entry.range.start)) {
            last_lr_in_old = i;
            first_lr_in_new = i;
        }
        if (split_at.lt(entry.range.end)) {
            first_lr_in_new = i;
            if (env.ctx.bundles.items[bundle.index()].cachedFixed()) {
                for (u of env.ctx.ranges.items[entry.index.index()].uses.items) {
                    if (u.pos.lt(split_at)) {
                        continue;
                    }
                    if (std.meta.activeTag(u.operand.constraint()) == OperandConstraintTag.FixedReg) {
                        const cand = ProgPoint.before(u.pos.inst());
                        if (cand.gt(bundle_start) and cand.lt(bundle_end)) {
                            split_at = cand;
                            if (split_at.gt(entry.range.start)) {
                                last_lr_in_old = i;
                            }
                            trim_ends = false;
                        }
                        break;
                    }
                }
            }
            break;
        }
    }

    let new_lr_list = std.ArrayListUnmanaged(LiveRangeListEntry).empty;
    errdefer new_lr_list.deinit(alloc);
    try new_lr_list.appendSlice(alloc, branges[first_lr_in_new..]);
    env.ctx.bundles.items[bundle.index()].ranges.items.len = last_lr_in_old + 1;

    if (split_at.gt(new_lr_list.items[0].range.start)) {
        const orig_lr = new_lr_list.items[0].index;
        const new_lr = try env.ctx.addRange(alloc, CodeRange {
            start: split_at,
            end: new_lr_list.items[0].range.end,
        });
        const vr = env.ctx.ranges.items[orig_lr.index()].vreg;
        env.ctx.ranges.items[new_lr.index()].vreg = vr;

        const orig_uses = env.ctx.ranges.items[orig_lr.index()].uses.items;
        let first_use_idx: usize = orig_uses.len;
        let ui: usize = 0;
        while (ui < orig_uses.len) : (ui += 1) {
            if (orig_uses[ui].pos.ge(split_at)) {
                first_use_idx = ui;
                break;
            }
        }
        try env.ctx.ranges.items[new_lr.index()].uses.appendSlice(alloc, orig_uses[first_use_idx..]);
        env.ctx.ranges.items[orig_lr.index()].uses.items.len = first_use_idx;
        recomputeRangeProperties(env, orig_lr);
        recomputeRangeProperties(env, new_lr);

        new_lr_list.items[0].index = new_lr;
        new_lr_list.items[0].range = env.ctx.ranges.items[new_lr.index()].range;
        env.ctx.ranges.items[orig_lr.index()].range.end = split_at;
        env.ctx.bundles.items[bundle.index()].ranges.items[last_lr_in_old].range = env.ctx.ranges.items[orig_lr.index()].range;

        try env.ctx.vregs.items[vr.index()].ranges.append(alloc, LiveRangeListEntry {
            range: env.ctx.ranges.items[new_lr.index()].range,
            index: new_lr,
        });
    }

    const new_bundle = try env.ctx.addBundle(alloc);
    env.ctx.bundles.items[new_bundle.index()].spillset = spillset;
    for (entry of new_lr_list.items) {
        env.ctx.ranges.items[entry.index.index()].bundle = new_bundle;
    }
    env.ctx.bundles.items[new_bundle.index()].ranges = new_lr_list;

    if (trim_ends) {
        while (env.ctx.bundles.items[bundle.index()].ranges.items.len > 0) {
            const blen = env.ctx.bundles.items[bundle.index()].ranges.items.len;
            const entry = env.ctx.bundles.items[bundle.index()].ranges.items[blen - 1];
            const end = entry.range.end;
            const vreg = env.ctx.ranges.items[entry.index.index()].vreg;
            const uses = env.ctx.ranges.items[entry.index.index()].uses.items;
            if (uses.len == 0) {
                const spill = (try getOrCreateSpillBundle(env, bundle, true)).?;
                try env.ctx.bundles.items[spill.index()].ranges.append(alloc, entry);
                * = env.ctx.bundles.items[bundle.index()].ranges.pop();
                env.ctx.ranges.items[entry.index.index()].bundle = spill;
                continue;
            }
            const last_use = uses[uses.len - 1].pos;
            const split = ProgPoint.before(last_use.inst().next());
            if (split.lt(end)) {
                const spill = (try getOrCreateSpillBundle(env, bundle, true)).?;
                env.ctx.bundles.items[bundle.index()].ranges.items[blen - 1].range.end = split;
                env.ctx.ranges.items[entry.index.index()].range.end = split;
                const empty_r = CodeRange { start: split, end: end };
                const empty_lr = try env.ctx.addRange(alloc, empty_r);
                env.ctx.ranges.items[empty_lr.index()].vreg = vreg;
                env.ctx.ranges.items[empty_lr.index()].bundle = spill;
                try env.ctx.bundles.items[spill.index()].ranges.append(alloc, LiveRangeListEntry {
                    range: empty_r,
                    index: empty_lr,
                });
                try env.ctx.vregs.items[vreg.index()].ranges.append(alloc, LiveRangeListEntry {
                    range: empty_r,
                    index: empty_lr,
                });
            }
            break;
        }

        while (env.ctx.bundles.items[new_bundle.index()].ranges.items.len > 0) {
            const entry = env.ctx.bundles.items[new_bundle.index()].ranges.items[0];
            if (env.ctx.ranges.items[entry.index.index()].hasFlag(LiveRangeFlag.StartsAtDef)) {
                break;
            }
            const start_pp = entry.range.start;
            const vreg = env.ctx.ranges.items[entry.index.index()].vreg;
            const uses = env.ctx.ranges.items[entry.index.index()].uses.items;
            if (uses.len == 0) {
                const spill = (try getOrCreateSpillBundle(env, new_bundle, true)).?;
                try env.ctx.bundles.items[spill.index()].ranges.append(alloc, entry);
                * = env.ctx.bundles.items[new_bundle.index()].ranges.orderedRemove(0);
                env.ctx.ranges.items[entry.index.index()].bundle = spill;
                continue;
            }
            const first_use = uses[0].pos;
            const split = ProgPoint.before(first_use.inst());
            if (split.gt(start_pp)) {
                const spill = (try getOrCreateSpillBundle(env, new_bundle, true)).?;
                env.ctx.bundles.items[new_bundle.index()].ranges.items[0].range.start = split;
                env.ctx.ranges.items[entry.index.index()].range.start = split;
                const empty_r = CodeRange { start: start_pp, end: split };
                const empty_lr = try env.ctx.addRange(alloc, empty_r);
                env.ctx.ranges.items[empty_lr.index()].vreg = vreg;
                env.ctx.ranges.items[empty_lr.index()].bundle = spill;
                try env.ctx.bundles.items[spill.index()].ranges.append(alloc, LiveRangeListEntry {
                    range: empty_r,
                    index: empty_lr,
                });
                try env.ctx.vregs.items[vreg.index()].ranges.append(alloc, LiveRangeListEntry {
                    range: empty_r,
                    index: empty_lr,
                });
            }
            break;
        }
    }

    if (env.ctx.bundles.items[bundle.index()].ranges.items.len > 0) {
        recomputeBundleProperties(env, bundle);
        try env.ctx.allocation_queue.insert(alloc, bundle, @as(usize, env.ctx.bundles.items[bundle.index()].prio), hint);
    }
    if (env.ctx.bundles.items[new_bundle.index()].ranges.items.len > 0) {
        recomputeBundleProperties(env, new_bundle);
        try env.ctx.allocation_queue.insert(alloc, new_bundle, @as(usize, env.ctx.bundles.items[new_bundle.index()].prio), hint);
    }
}

/// Process a single bundle popped from the priority queue.
pub fn processBundle(env: *IonEnv, bundle: LiveBundleIndex, hint_in: PReg): !RegAllocError {
    const alloc = env.alloc;
    const ssidx = env.ctx.bundles.items[bundle.index()].spillset;
    const rc = env.ctx.spillsets.items[ssidx.index()].reg_class;

    let hint = if (!hint_in.isInvalid()) hint_in else env.ctx.spillsets.items[ssidx.index()].hint;
    if (hint.isValid() and env.ctx.pregs.items[hint.index()].is_stack) {
        hint = PReg.invalid();
    }

    const req_res = env.computeRequirement(bundle);
    if (!req_res.ok) {
        try splitAndRequeueBundle(
            env,
            bundle,
            req_res.conflict.suggestedSplitPoint(),
            hint,
            req_res.conflict.shouldTrimEdgesAroundSplit(),
        );
        return RegAllocError.ok();
    }
    const req = req_res.req;

    // If `Any` requirement and a spill bundle already exists, merge ranges into it.
    if (std.meta.activeTag(req) == .Any) {
        if (spill := try getOrCreateSpillBundle(env, bundle, false)) {
            let list = env.ctx.bundles.items[bundle.index()].ranges;
            env.ctx.bundles.items[bundle.index()].ranges = std.ArrayListUnmanaged(LiveRangeListEntry).empty;
            defer list.deinit(alloc);
            for (entry of list.items) {
                env.ctx.ranges.items[entry.index.index()].bundle = spill;
            }
            try env.ctx.bundles.items[spill.index()].ranges.appendSlice(alloc, list.items);
            return RegAllocError.ok();
        }
    }

    let attempts: usize = 0;
    let scratch = std.ArrayListUnmanaged(LiveBundleIndex).empty;
    defer scratch.deinit(alloc);
    let lowest_evict_set = std.ArrayListUnmanaged(LiveBundleIndex).empty;
    defer lowest_evict_set.deinit(alloc);

    while (true) {
        attempts += 1;

        let fixed_preg: PReg? = null;
        switch (req) {
            .FixedReg => |p| fixed_preg = p,
            .FixedStack => |p| fixed_preg = p,
            .Register, .Limit => fixed_preg = null,
            .Stack => {
                env.ctx.spillsets.items[ssidx.index()].required = true;
                return RegAllocError.ok();
            },
            .Any => {
                try env.ctx.spilled_bundles.append(alloc, bundle);
                break;
            },
        }

        let lowest_evict_cost: u32? = null;
        lowest_evict_set.clearRetainingCapacity();

        let lowest_split_cost: u32? = null;
        let lowest_split_point = ProgPoint.before(Inst.new(0));
        let lowest_split_reg = PReg.invalid();
        let cold_fixed_conflict = false;

        const first_lr_idx = env.ctx.bundles.items[bundle.index()].ranges.items[0].index;
        const scan_offset = env.ctx.ranges.items[first_lr_idx.index()].range.start.inst().index() + bundle.index();
        const lim: usize? = if (l := env.ctx.bundles.items[bundle.index()].limit) @as(usize, l) else null;

        let reg_iter = RegTraversalIter.init(env.env, rc, fixed_preg, hint.asValid(), scan_offset, lim);
        while (preg := reg_iter.next()) {
            env.ctx.output.stats.process_bundle_reg_probes += 1;
            const preg_idx = PRegIndex.new(preg.index());

            const scan_limit_cost: u32? = if (lowest_evict_cost != null and lowest_split_cost != null)
                if (lowest_evict_cost.? > lowest_split_cost.?) lowest_evict_cost.? else lowest_split_cost.?
            else
                null;

            const res = try tryToAllocateBundleToReg(env, bundle, preg_idx, scan_limit_cost, &scratch);
            switch (res.kind) {
                .Allocated => {
                    env.ctx.output.stats.process_bundle_reg_success += 1;
                    env.ctx.spillsets.items[ssidx.index()].hint = res.alloc.asReg().?;
                    return RegAllocError.ok();
                },
                .Conflict => {
                    const conflict_cost = maximumSpillWeightInBundleSet(env, scratch.items);
                    if (lowest_evict_cost == null or conflict_cost < lowest_evict_cost.?) {
                        lowest_evict_cost = conflict_cost;
                        lowest_evict_set.clearRetainingCapacity();
                        try lowest_evict_set.appendSlice(alloc, scratch.items);
                    }
                    const blk = env.ctx.cfginfo.insn_block.items[res.first_conflict.inst().index()];
                    const ld: usize = @as(usize, env.ctx.cfginfo.spillWeightLoopDepth(blk));
                    const move_cost = spillWeightFromConstraint(OperandConstraint { .Reg = VOID_UNIT }, ld, true).toInt();
                    const total_split_cost = conflict_cost +| move_cost;
                    if (lowest_split_cost == null or total_split_cost < lowest_split_cost.?) {
                        lowest_split_cost = total_split_cost;
                        lowest_split_point = res.first_conflict;
                        lowest_split_reg = preg;
                    }
                },
                .ConflictWithFixed => {
                    const blk = env.ctx.cfginfo.insn_block.items[res.first_conflict.inst().index()];
                    cold_fixed_conflict = cold_fixed_conflict or env.ctx.cfginfo.cold.items[blk.index()];
                    const ld: usize = @as(usize, env.ctx.cfginfo.spillWeightLoopDepth(blk));
                    const move_cost = spillWeightFromConstraint(OperandConstraint { .Reg = VOID_UNIT }, ld, true).toInt();
                    const total_split_cost = res.fixed_max_cost +| move_cost;
                    if (lowest_split_cost == null or total_split_cost < lowest_split_cost.?) {
                        lowest_split_cost = total_split_cost;
                        lowest_split_point = res.first_conflict;
                        lowest_split_reg = preg;
                    }
                },
                .ConflictHighCost => continue,
            }
        }

        const our_weight = bundleSpillWeight(env, bundle);
        const is_min = minimalBundle(env, bundle);

        if (is_min and (attempts >= 2 or lowest_evict_cost == null or lowest_evict_cost.? >= our_weight)) {
            return RegAllocError.tooManyLiveRegs();
        }

        if (!is_min and (attempts >= 2 or lowest_evict_cost == null or our_weight <= lowest_evict_cost.?)) {
            const bundle_start = env.ctx.bundles.items[bundle.index()].ranges.items[0].range.start;
            let split_pt = if (lowest_split_point.gt(bundle_start)) lowest_split_point else bundle_start;

            if (cold_fixed_conflict) {
                if (try trySplitOffCold(env, bundle, lowest_split_reg)) {
                    break;
                }
            }

            const start_blk = env.ctx.cfginfo.insn_block.items[bundle_start.inst().index()].index();
            const split_blk = env.ctx.cfginfo.insn_block.items[split_pt.inst().index()].index();
            const start_depth = env.ctx.cfginfo.approx_loop_depth.items[start_blk];
            const split_depth = env.ctx.cfginfo.approx_loop_depth.items[split_blk];
            if (split_depth > start_depth) {
                let bi = start_blk + 1;
                while (bi <= split_blk) : (bi += 1) {
                    if (env.ctx.cfginfo.approx_loop_depth.items[bi] > start_depth) {
                        split_pt = env.ctx.cfginfo.block_entry.items[bi];
                        break;
                    }
                }
            }

            try splitAndRequeueBundle(env, bundle, split_pt, lowest_split_reg, true);
            break;
        } else {
            env.ctx.output.stats.evict_bundle_event += 1;
            for (cb of lowest_evict_set.items) {
                try evictBundle(env, cb);
                env.ctx.output.stats.evict_bundle_count += 1;
            }
        }
    }

    return RegAllocError.ok();
}

/// Main priority-queue allocation loop processing all bundles.
pub fn processBundles(env: *IonEnv): !RegAllocError {
    while (entry := env.ctx.allocation_queue.pop()) {
        env.ctx.output.stats.process_bundle_count += 1;
        const err = try processBundle(env, entry.bundle, entry.hint);
        if (!err.isOk()) {
            return err;
        }
    }
    env.ctx.output.stats.final_liverange_count = env.ctx.ranges.items.len;
    env.ctx.output.stats.spill_bundle_count = env.ctx.spilled_bundles.items.len;
    return RegAllocError.ok();
}
