// Ion second-chance spill-bundle register allocation, spillslot coloring, and state dump utilities.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/{spill.rs, dump.rs}`.

const std = @import("std");
import { Block } from "./entity_index.cp";
import { Allocation, SpillSlot, VOID_UNIT } from "./types.cp";
import {
    IonEnv,
    LiveBundleIndex,
    LiveRangeKey,
    LiveRangeListEntry,
    PRegIndex,
    RegTraversalIter,
    SpillSetIndex,
    SpillSetRanges,
    SpillSlotData,
    SpillSlotIndex,
} from "./ion_data.cp";
import { AllocRegResultTag, tryToAllocateBundleToReg } from "./ion_process.cp";

fn lrEntryLessThan(_ctx: void, a: LiveRangeListEntry, b: LiveRangeListEntry): bool {
    * = _ctx;
    return a.range.start.lt(b.range.start);
}

/// Second-chance allocation: try to place spilled bundles into free registers before assigning stack slots.
pub fn tryAllocatingRegsForSpilledBundles(env: *IonEnv): !void {
    const alloc = env.alloc;
    let scratch = std.ArrayListUnmanaged(LiveBundleIndex).empty;
    defer scratch.deinit(alloc);

    let i: usize = 0;
    while (i < env.ctx.spilled_bundles.items.len) : (i += 1) {
        const bundle = env.ctx.spilled_bundles.items[i];
        const bidx = bundle.index();
        if (env.ctx.bundles.items[bidx].ranges.items.len == 0) {
            continue;
        }

        const ssidx = env.ctx.bundles.items[bidx].spillset;
        const rc = env.ctx.spillsets.items[ssidx.index()].reg_class;
        const hint = env.ctx.spillsets.items[ssidx.index()].hint.asValid();

        std.mem.sort(LiveRangeListEntry, env.ctx.bundles.items[bidx].ranges.items, VOID_UNIT, lrEntryLessThan);

        let success = false;
        env.ctx.output.stats.spill_bundle_reg_probes += 1;
        const lim: usize? = if (l := env.ctx.bundles.items[bidx].limit) @as(usize, l) else null;

        let reg_iter = RegTraversalIter.init(env.env, rc, null, hint, bidx, lim);
        while (preg := reg_iter.next()) {
            const preg_idx = PRegIndex.new(preg.index());
            const res = try tryToAllocateBundleToReg(env, bundle, preg_idx, 0, &scratch);
            if (res.kind == AllocRegResultTag.Allocated) {
                env.ctx.output.stats.spill_bundle_reg_success += 1;
                success = true;
                break;
            }
        }

        if (!success) {
            env.ctx.spillsets.items[ssidx.index()].required = true;
        }
    }
}

pub fn spillslotCanFitSpillset(
    env: *const IonEnv,
    spillslot: SpillSlotIndex,
    spillset: SpillSetIndex,
): bool {
    const key = LiveRangeKey.fromRange(env.ctx.spillsets.items[spillset.index()].range);
    return !env.ctx.spillslots.items[spillslot.index()].ranges.containsOverlap(key);
}

pub fn allocateSpillsetToSpillslot(
    env: *IonEnv,
    spillset: SpillSetIndex,
    spillslot: SpillSlotIndex,
): !void {
    env.ctx.spillsets.items[spillset.index()].slot = spillslot;
    const key = LiveRangeKey.fromRange(env.ctx.spillsets.items[spillset.index()].range);
    const inserted = try env.ctx.spillslots.items[spillslot.index()].ranges.insert(env.alloc, key, spillset);
    std.debug.assert(inserted);
}

/// Allocate a physical stack slot of `size` logical slots respecting alignment and naming conventions.
pub fn allocateSpillslot(env: *IonEnv, size: u32): Allocation {
    std.debug.assert(std.math.isPowerOfTwo(size));
    let offset: u32 = @intCast(env.ctx.output.num_spillslots);
    offset = (offset + size - 1) & ~(size - 1);
    const slot = if (env.func.multiSpillslotNamedByLastSlot())
        offset + size - 1
    else
        offset;
    offset += size;
    env.ctx.output.num_spillslots = @as(usize, offset);
    return Allocation.stack(SpillSlot.new(@as(usize, slot)));
}

/// Assign non-overlapping spillslots to all required spillsets.
pub fn allocateSpillslots(env: *IonEnv): !void {
    const MAX_ATTEMPTS: usize = 10;
    const alloc = env.alloc;

    let si: usize = 0;
    while (si < env.ctx.spillsets.items.len) : (si += 1) {
        const spillset = SpillSetIndex.new(si);
        if (!env.ctx.spillsets.items[si].required) {
            continue;
        }
        const rc = env.ctx.spillsets.items[si].reg_class;
        const ci = rc.index();
        const existing_len = env.ctx.slots_by_class[ci].slots.items.len;
        const max_probes = if (existing_len < MAX_ATTEMPTS) existing_len else MAX_ATTEMPTS;

        let probe_idx = env.ctx.slots_by_class[ci].probe_start;
        let success = false;
        let attempt: usize = 0;
        while (attempt < max_probes) : (attempt += 1) {
            const spillslot = env.ctx.slots_by_class[ci].slots.items[probe_idx];
            if (spillslotCanFitSpillset(env, spillslot, spillset)) {
                try allocateSpillsetToSpillslot(env, spillset, spillslot);
                success = true;
                env.ctx.slots_by_class[ci].probe_start = probe_idx;
                break;
            }
            probe_idx = env.ctx.slots_by_class[ci].nextIndex(probe_idx);
        }

        if (!success) {
            const spillslot = SpillSlotIndex.new(env.ctx.spillslots.items.len);
            try env.ctx.spillslots.append(alloc, SpillSlotData {
                ranges: SpillSetRanges.init(),
                slots: @intCast(env.func.spillslotSize(rc)),
                alloc: Allocation.none(),
            });
            try env.ctx.slots_by_class[ci].slots.append(alloc, spillslot);
            env.ctx.slots_by_class[ci].probe_start = env.ctx.slots_by_class[ci].slots.items.len - 1;
            try allocateSpillsetToSpillslot(env, spillset, spillslot);
        }
    }

    let i: usize = 0;
    while (i < env.ctx.spillslots.items.len) : (i += 1) {
        env.ctx.spillslots.items[i].alloc = allocateSpillslot(env, env.ctx.spillslots.items[i].slots);
    }
}

/// Format a human-readable summary of Ion allocator state for debugging.
pub fn formatIonStateSummary(env: *const IonEnv, writer: anytype): !void {
    try writer.print(
        "IonState(bundles={d}, ranges={d}, vregs={d}, spillsets={d}, spillslots={d})\n",
        .{
            env.ctx.bundles.items.len,
            env.ctx.ranges.items.len,
            env.ctx.vregs.items.len,
            env.ctx.spillsets.items.len,
            env.ctx.spillslots.items.len,
        },
    );
    let bi: usize = 0;
    while (bi < env.func.numBlocks()) : (bi += 1) {
        const blk = Block.new(bi);
        try writer.print(
            "  block{d}: insns={d} preds={d} succs={d}\n",
            .{
                bi,
                env.func.blockInsns(blk).len(),
                env.func.blockPreds(blk).len,
                env.func.blockSuccs(blk).len,
            },
        );
    }
}
