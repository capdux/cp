// Ion bundle merging (reused inputs, blockparams, non-overlapping compatible ranges) and queuing.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/merge.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Inst } from "./entity_index.cp";
import { OperandConstraint, OperandKind, PReg, ProgPoint, VOID_UNIT } from "./types.cp";
import {
    CodeRange,
    IonEnv,
    LiveBundleIndex,
    LiveRangeListEntry,
    SpillSet,
    SpillSetIndex,
    SpillSlotIndex,
    VRegIndex,
} from "./ion_data.cp";
import { recomputeBundleProperties } from "./ion_process.cp";

fn lrEntryLessThan(_ctx: void, a: LiveRangeListEntry, b: LiveRangeListEntry): bool {
    * = _ctx;
    return a.range.start.lt(b.range.start);
}

fn mergeBundleProperties(env: *IonEnv, src: LiveBundleIndex, dst: LiveBundleIndex) {
    const s = &env.ctx.bundles.items[src.index()];
    let d = &env.ctx.bundles.items[dst.index()];
    if (s.cachedFixed()) {
        d.setCachedFixed();
    }
    if (s.cachedFixedDef()) {
        d.setCachedFixedDef();
    }
    if (s.cachedStack()) {
        d.setCachedStack();
    }
    if (theirs := s.limit) {
        if (ours := d.limit) {
            d.limit = if (ours < theirs) ours else theirs;
        } else {
            d.limit = theirs;
        }
    }
}

fn adjustRangeStart(env: *const IonEnv, bundle_idx: LiveBundleIndex, r: CodeRange): ProgPoint {
    if (env.ctx.bundles.items[bundle_idx.index()].cachedFixedDef()) {
        return ProgPoint.before(r.start.inst());
    }
    return r.start;
}

/// Attempt to merge `src` bundle into `dst` bundle if non-overlapping and requirements-compatible.
pub fn mergeBundles(env: *IonEnv, src: LiveBundleIndex, dst: LiveBundleIndex): !bool {
    if (src.eql(dst)) {
        return true;
    }

    const src_ss = env.ctx.bundles.items[src.index()].spillset;
    const dst_ss = env.ctx.bundles.items[dst.index()].spillset;
    if (env.ctx.spillsets.items[src_ss.index()].reg_class != env.ctx.spillsets.items[dst_ss.index()].reg_class) {
        return false;
    }

    if (env.ctx.bundles.items[src.index()].allocation.isSome() or
        env.ctx.bundles.items[dst.index()].allocation.isSome())
    {
        return false;
    }

    const ranges_src = env.ctx.bundles.items[src.index()].ranges.items;
    const ranges_dst = env.ctx.bundles.items[dst.index()].ranges.items;

    let idx_src: usize = 0;
    let idx_dst: usize = 0;
    let range_count: usize = 0;
    while (idx_src < ranges_src.len and idx_dst < ranges_dst.len) {
        range_count += 1;
        if (range_count > 200) {
            return false;
        }
        const adj_src = adjustRangeStart(env, src, ranges_src[idx_src].range);
        const adj_dst = adjustRangeStart(env, dst, ranges_dst[idx_dst].range);
        if (adj_src.ge(ranges_dst[idx_dst].range.end)) {
            idx_dst += 1;
        } else if (adj_dst.ge(ranges_src[idx_src].range.end)) {
            idx_src += 1;
        } else {
            return false;
        }
    }

    if (env.ctx.bundles.items[src.index()].cachedStack() or
        env.ctx.bundles.items[src.index()].cachedFixed() or
        env.ctx.bundles.items[src.index()].limit != null or
        env.ctx.bundles.items[dst.index()].cachedStack() or
        env.ctx.bundles.items[dst.index()].cachedFixed() or
        env.ctx.bundles.items[dst.index()].limit != null)
    {
        if (env.mergeBundleRequirements(src, dst) == null) {
            return false;
        }
    }

    if (ranges_src.len == 0) {
        return true;
    }

    const alloc = env.alloc;
    if (ranges_dst.len == 0) {
        const list = env.ctx.bundles.items[src.index()].ranges;
        env.ctx.bundles.items[src.index()].ranges = ManagedVec<LiveRangeListEntry>.init(alloc);
        for (entry of list.items) {
            env.ctx.ranges.items[entry.index.index()].bundle = dst;
        }
        env.ctx.bundles.items[dst.index()].ranges.deinit();
        env.ctx.bundles.items[dst.index()].ranges = list;
        mergeBundleProperties(env, src, dst);
        return true;
    }

    let src_list = env.ctx.bundles.items[src.index()].ranges;
    env.ctx.bundles.items[src.index()].ranges = ManagedVec<LiveRangeListEntry>.init(alloc);

    for (entry of src_list.items) {
        env.ctx.ranges.items[entry.index.index()].bundle = dst;
    }

    try env.ctx.bundles.items[dst.index()].ranges.appendSlice(src_list.items);
    std.mem.sort(LiveRangeListEntry, env.ctx.bundles.items[dst.index()].ranges.items, VOID_UNIT, lrEntryLessThan);

    if (!src_ss.eql(dst_ss)) {
        const src_range = env.ctx.spillsets.items[src_ss.index()].range;
        env.ctx.spillsets.items[dst_ss.index()].range = env.ctx.spillsets.items[dst_ss.index()].range.join(src_range);
    }

    mergeBundleProperties(env, src, dst);
    return true;
}

/// Create initial per-VReg bundles and opportunistically merge reused inputs and blockparams.
pub fn mergeVregBundles(env: *IonEnv): !void {
    const alloc = env.alloc;
    const num_vregs = env.ctx.vregs.items.len;

    let vi: usize = 0;
    while (vi < num_vregs) : (vi += 1) {
        const vreg_idx = VRegIndex.new(vi);
        const vr_ranges = env.ctx.vregs.items[vi].ranges.items;
        if (vr_ranges.len == 0) {
            continue;
        }

        const bundle = try env.ctx.addBundle(alloc);
        let agg_range = vr_ranges[0].range;
        try env.ctx.bundles.items[bundle.index()].ranges.appendSlice(vr_ranges);

        for (entry of vr_ranges) {
            agg_range = agg_range.join(entry.range);
            env.ctx.ranges.items[entry.index.index()].bundle = bundle;
        }

        let fixed = false;
        let fixed_def = false;
        let stack = false;
        let limit: u8? = null;
        for (entry of vr_ranges) {
            for (u of env.ctx.ranges.items[entry.index.index()].uses.items) {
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
                    .Limit => |cur| {
                        const c8: u8 = @intCast(cur);
                        if (prev := limit) {
                            limit = if (prev < c8) prev else c8;
                        } else {
                            limit = c8;
                        }
                    },
                    else => {},
                }
            }
        }

        if (fixed) env.ctx.bundles.items[bundle.index()].setCachedFixed();
        if (fixed_def) env.ctx.bundles.items[bundle.index()].setCachedFixedDef();
        if (stack) env.ctx.bundles.items[bundle.index()].setCachedStack();
        env.ctx.bundles.items[bundle.index()].limit = limit;

        const reg = env.vreg(vreg_idx);
        const ssidx = SpillSetIndex.new(env.ctx.spillsets.items.len);
        try env.ctx.spillsets.push(SpillSet {
            slot: SpillSlotIndex.invalid(),
            required: false,
            reg_class: reg.regClass(),
            hint: PReg.invalid(),
            spill_bundle: LiveBundleIndex.invalid(),
            splits: 0,
            range: agg_range,
        });
        env.ctx.bundles.items[bundle.index()].spillset = ssidx;
    }

    // Attempt to merge reused-input outputs with their input bundles.
    let ii: usize = 0;
    const num_insts = env.func.numInsts();
    while (ii < num_insts) : (ii += 1) {
        const ops = env.func.instOperands(Inst.new(ii));
        for (op of ops) {
            switch (op.constraint()) {
                .Reuse => |reuse_idx| {
                    const src_vreg = op.vreg().vreg();
                    const dst_vreg = ops[reuse_idx].vreg().vreg();
                    if (env.ctx.vregs.items[src_vreg].ranges.items.len > 0 and
                        env.ctx.vregs.items[dst_vreg].ranges.items.len > 0)
                    {
                        const src_bundle = env.ctx.ranges.items[env.ctx.vregs.items[src_vreg].ranges.items[0].index.index()].bundle;
                        const dst_bundle = env.ctx.ranges.items[env.ctx.vregs.items[dst_vreg].ranges.items[0].index.index()].bundle;
                        if (src_bundle.isValid() and dst_bundle.isValid()) {
                            * = try mergeBundles(env, dst_bundle, src_bundle);
                        }
                    }
                },
                else => {},
            }
        }
    }

    // Attempt to merge blockparams with their incoming branch args.
    let bi: usize = 0;
    while (bi < env.ctx.blockparam_outs.items.len) : (bi += 1) {
        const bp_out = env.ctx.blockparam_outs.items[bi];
        const from_vr = bp_out.from_vreg.index();
        const to_vr = bp_out.to_vreg.index();
        if (env.ctx.vregs.items[from_vr].ranges.items.len > 0 and
            env.ctx.vregs.items[to_vr].ranges.items.len > 0)
        {
            const from_bundle = env.ctx.ranges.items[env.ctx.vregs.items[from_vr].ranges.items[0].index.index()].bundle;
            const to_bundle = env.ctx.ranges.items[env.ctx.vregs.items[to_vr].ranges.items[0].index.index()].bundle;
            if (from_bundle.isValid() and to_bundle.isValid()) {
                * = try mergeBundles(env, from_bundle, to_bundle);
            }
        }
    }
}

/// Recompute properties for all non-empty bundles and enqueue them into `allocation_queue`.
pub fn queueBundles(env: *IonEnv): !void {
    let bi: usize = 0;
    while (bi < env.ctx.bundles.items.len) : (bi += 1) {
        const bundle = LiveBundleIndex.new(bi);
        if (env.ctx.bundles.items[bi].ranges.items.len == 0) {
            continue;
        }
        recomputeBundleProperties(env, bundle);
        const prio: usize = @as(usize, env.ctx.bundles.items[bi].prio);
        try env.ctx.allocation_queue.insert(env.alloc, bundle, prio, PReg.invalid());
    }
    env.ctx.output.stats.merged_bundle_count = env.ctx.allocation_queue.len();
}
