// Support for safepoints and stack maps.
//
// Performs backwards liveness analysis over needs-stack-map values, assigns and reuses
// stack slots for values live across any safepoint, emits spills after definitions and
// reloads before uses (splitting edges for `try_call` safepoints), and attaches
// `UserStackMapEntry` metadata to each safepoint instruction.
//
// Ported faithfully from `cranelift-frontend@0.138.1/src/frontend/safepoints.rs`.

const std = @import("std");
fn mkVoid() {}
import {
    EntitySet,
    SecondaryMap,
} from "cranelift-entity";
import {
    AliasRegion,
    AliasRegionSet,
    Block,
    BlockArg,
    BlockArgKind,
    Dfs,
    ExceptionTableItemKind,
    FuncCursor,
    Function,
    Inst,
    MemFlagsData,
    StackSlot,
    StackSlotData,
    StackSlotKind,
    Type,
    UserStackMapEntry,
    Value,
} from "./ir.cp";

// ---------------------------------------------------------------------------
// SlotSize & SlotSizeMap
// ---------------------------------------------------------------------------

pub const SLOT_SIZE_LEN: usize = 5;

pub enum SlotSize: u8 {
    Size8 = 0,
    Size16 = 1,
    Size32 = 2,
    Size64 = 3,
    Size128 = 4,

    pub static fn fromBytes(bytes: u32): SlotSize? {
        if (bytes == 1) { return SlotSize.Size8; }
        if (bytes == 2) { return SlotSize.Size16; }
        if (bytes == 4) { return SlotSize.Size32; }
        if (bytes == 8) { return SlotSize.Size64; }
        if (bytes == 16) { return SlotSize.Size128; }
        return null;
    }

    pub static fn fromType(ty: Type): SlotSize? {
        return SlotSize.fromBytes(ty.bytes());
    }

    pub static fn unwrapNew(bytes: u32): SlotSize {
        return SlotSize.fromBytes(bytes) orelse @panic("cannot create a SlotSize for unsupported byte size");
    }

    pub fn index(): usize {
        return @intFromEnum(_);
    }
}

/// Optional callback assigning an alias region to spill/reload loads and stores.
pub const MakeAliasRegionFn = *const fn (*AliasRegionSet, Type, StackSlot, u32) (AliasRegion?);

// ---------------------------------------------------------------------------
// Worklist (Post-order Block Indices)
// ---------------------------------------------------------------------------

pub struct Worklist {
    stack: std.ArrayListUnmanaged(u32),
    need_updates: std.AutoHashMapUnmanaged(u32, void),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Worklist {
        return Worklist {
            stack: std.ArrayListUnmanaged(u32).empty,
            need_updates: std.AutoHashMapUnmanaged(u32, void).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.allocator);
        _.need_updates.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.stack.clearRetainingCapacity();
        _.need_updates.clearRetainingCapacity();
    }

    pub fn reserve(*_, cap: usize): !void {
        try _.stack.ensureTotalCapacity(_.allocator, cap);
        try _.need_updates.ensureTotalCapacity(_.allocator, @as(u32, @intCast(cap)));
    }

    pub fn push(*_, block_index: u32): !void {
        try _.need_updates.put(_.allocator, block_index, mkVoid());
        try _.stack.append(_.allocator, block_index);
    }

    pub fn pop(*_): u32? {
        while (_.stack.items.len > 0) {
            const block_index = _.stack.pop().?;
            if (_.need_updates.remove(block_index)) {
                return block_index;
            }
        }
        return null;
    }
}

// ---------------------------------------------------------------------------
// LivenessAnalysis
// ---------------------------------------------------------------------------

enum RecordSafepoints: u8 {
    No = 0,
    Yes = 1,
}

fn valueLessThan(_ctx: void, a: Value, b: Value): bool {
    * = _ctx;
    return a.asU32() < b.asU32();
}

/// Backwards liveness analysis determining which needs-stack-map values are live
/// across safepoint instructions.
pub struct LivenessAnalysis {
    dfs: Dfs,
    pub post_order: std.ArrayListUnmanaged(Block),
    block_to_index: SecondaryMap(Block, u32),
    predecessors: std.ArrayListUnmanaged(std.ArrayListUnmanaged(u32)),
    worklist: Worklist,
    pub live_ins: std.ArrayListUnmanaged(std.AutoHashMapUnmanaged(u32, void)),
    pub live_outs: std.ArrayListUnmanaged(std.AutoHashMapUnmanaged(u32, void)),
    currently_live: std.AutoHashMapUnmanaged(u32, void),
    pub safepoints: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(Value)),
    pub live_across_any_safepoint: EntitySet(Value),
    succ_buf: std.ArrayListUnmanaged(Block),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): LivenessAnalysis {
        return LivenessAnalysis {
            dfs: Dfs.init(allocator),
            post_order: std.ArrayListUnmanaged(Block).empty,
            block_to_index: SecondaryMap(Block, u32).withDefault(std.math.maxInt(u32), allocator),
            predecessors: std.ArrayListUnmanaged(std.ArrayListUnmanaged(u32)).empty,
            worklist: Worklist.init(allocator),
            live_ins: std.ArrayListUnmanaged(std.AutoHashMapUnmanaged(u32, void)).empty,
            live_outs: std.ArrayListUnmanaged(std.AutoHashMapUnmanaged(u32, void)).empty,
            currently_live: std.AutoHashMapUnmanaged(u32, void).empty,
            safepoints: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(Value)).empty,
            live_across_any_safepoint: EntitySet(Value).init(allocator),
            succ_buf: std.ArrayListUnmanaged(Block).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.dfs.deinit();
        _.post_order.deinit(_.allocator);
        _.block_to_index.deinit();

        let i: usize = 0;
        while (i < _.predecessors.items.len) {
            _.predecessors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.predecessors.deinit(_.allocator);

        _.worklist.deinit();

        i = 0;
        while (i < _.live_ins.items.len) {
            _.live_ins.items[i].deinit(_.allocator);
            i += 1;
        }
        _.live_ins.deinit(_.allocator);

        i = 0;
        while (i < _.live_outs.items.len) {
            _.live_outs.items[i].deinit(_.allocator);
            i += 1;
        }
        _.live_outs.deinit(_.allocator);

        _.currently_live.deinit(_.allocator);

        let sp_it = _.safepoints.valueIterator();
        while (list := sp_it.next()) {
            list.deinit(_.allocator);
        }
        _.safepoints.deinit(_.allocator);

        _.live_across_any_safepoint.deinit();
        _.succ_buf.deinit(_.allocator);
    }

    /// Clear and reset all internal state for reuse with a new function.
    pub fn clear(*_) {
        _.dfs.clear();
        _.post_order.clearRetainingCapacity();
        _.block_to_index.clear();

        let i: usize = 0;
        while (i < _.predecessors.items.len) {
            _.predecessors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.predecessors.clearRetainingCapacity();

        _.worklist.clear();

        i = 0;
        while (i < _.live_ins.items.len) {
            _.live_ins.items[i].deinit(_.allocator);
            i += 1;
        }
        _.live_ins.clearRetainingCapacity();

        i = 0;
        while (i < _.live_outs.items.len) {
            _.live_outs.items[i].deinit(_.allocator);
            i += 1;
        }
        _.live_outs.clearRetainingCapacity();

        _.currently_live.clearRetainingCapacity();

        let sp_it = _.safepoints.valueIterator();
        while (list := sp_it.next()) {
            list.deinit(_.allocator);
        }
        _.safepoints.clearRetainingCapacity();

        _.live_across_any_safepoint.clear();
        _.succ_buf.clearRetainingCapacity();
    }

    fn reserveCapacity(*_, func: *const Function): !void {
        try _.block_to_index.resize(func.dfg.numBlocks());
        const cap = _.post_order.items.len;
        try _.worklist.reserve(cap);
        let i: usize = 0;
        while (i < cap) {
            try _.predecessors.append(_.allocator, std.ArrayListUnmanaged(u32).empty);
            try _.live_ins.append(_.allocator, std.AutoHashMapUnmanaged(u32, void).empty);
            try _.live_outs.append(_.allocator, std.AutoHashMapUnmanaged(u32, void).empty);
            i += 1;
        }
    }

    fn initializeBlockToIndexMap(*_): !void {
        let i: usize = 0;
        while (i < _.post_order.items.len) {
            try _.block_to_index.set(_.post_order.items[i], @as(u32, @intCast(i)));
            i += 1;
        }
    }

    fn initializePredecessorsMap(*_, func: *const Function): !void {
        let i: usize = 0;
        while (i < _.post_order.items.len) {
            const block_index = @as(u32, @intCast(i));
            const block = _.post_order.items[i];
            _.succ_buf.clearRetainingCapacity();
            try func.collectBlockSuccessors(block, &_.succ_buf, _.allocator);
            let s: usize = 0;
            while (s < _.succ_buf.items.len) {
                const succ = _.succ_buf.items[s];
                const succ_index = _.block_to_index.at(succ);
                std.debug.assert(succ_index != std.math.maxInt(u32));
                try _.predecessors.items[@as(usize, succ_index)].append(_.allocator, block_index);
                s += 1;
            }
            i += 1;
        }
    }

    fn processDef(*_, func: *const Function, val: Value) {
        std.debug.assert(!func.dfg.valueIsAlias(val));
        * = _.currently_live.remove(val.asU32());
    }

    fn recordSafepoint(*_, func: *const Function, inst: Inst): !void {
        let live = std.ArrayListUnmanaged(Value).empty;
        let it = _.currently_live.keyIterator();
        while (k := it.next()) {
            const v = Value.fromU32(k.*);
            std.debug.assert(!func.dfg.valueIsAlias(v));
            try live.append(_.allocator, v);
        }
        std.mem.sort(Value, live.items, mkVoid(), valueLessThan);
        try _.live_across_any_safepoint.extendSlice(live.items);

        const key = inst.asU32();
        if (existing := _.safepoints.getPtr(key)) {
            existing.deinit(_.allocator);
            existing.* = live;
        } else {
            try _.safepoints.put(_.allocator, key, live);
        }
    }

    fn processUse(*_, func: *const Function, val: Value): !void {
        std.debug.assert(!func.dfg.valueIsAlias(val));
        try _.currently_live.put(_.allocator, val.asU32(), mkVoid());
    }

    fn processBlock(
        *_,
        func: *Function,
        stack_map_values: *const EntitySet(Value),
        block_index: usize,
        record_safepoints: RecordSafepoints,
    ): !void {
        const block = _.post_order.items[block_index];

        // Reset currently_live to this block's live-out set.
        _.currently_live.clearRetainingCapacity();
        let lo_it = _.live_outs.items[block_index].keyIterator();
        while (k := lo_it.next()) {
            try _.currently_live.put(_.allocator, k.*, mkVoid());
        }

        // Process instructions in reverse order.
        let opt_inst = func.layout.lastInst(block);
        while (inst := opt_inst) {
            // 1. Process needs-stack-map block-call args (logically occur after the instruction).
            const dests = func.dfg.instBranchDestinations(inst);
            let d: usize = 0;
            while (d < dests.len) {
                const bargs = func.dfg.blockCallArgs(dests[d]);
                let a: usize = 0;
                while (a < bargs.len) {
                    if (raw_val := bargs[a].asValue()) {
                        const val = func.dfg.resolveAliases(raw_val);
                        if (stack_map_values.contains(val)) {
                            try _.processUse(func, val);
                        }
                    }
                    a += 1;
                }
                d += 1;
            }

            // 2. Process needs-stack-map defs.
            const res = func.dfg.instResults(inst);
            let r: usize = 0;
            while (r < res.len) {
                _.processDef(func, res[r]);
                r += 1;
            }

            // 3. Record safepoint if requested.
            const op = func.dfg.insts.atRef(inst).opcode();
            if (record_safepoints == RecordSafepoints.Yes and op.isSafepoint()) {
                try _.recordSafepoint(func, inst);
            }

            // 4. Process direct operand uses.
            const iargs = func.dfg.instArgs(inst);
            let ia: usize = 0;
            while (ia < iargs.len) {
                const val = func.dfg.resolveAliases(iargs[ia]);
                if (stack_map_values.contains(val)) {
                    try _.processUse(func, val);
                }
                ia += 1;
            }

            // Reject GC refs as exception-table context values.
            if (et := func.dfg.insts.atRef(inst).exceptionTable()) {
                const items = func.dfg.exception_tables.atRef(et).items.items;
                let ei: usize = 0;
                while (ei < items.len) {
                    if (items[ei].kind == ExceptionTableItemKind.Context) {
                        const ctx = func.dfg.resolveAliases(items[ei].context_val);
                        if (stack_map_values.contains(ctx)) {
                            @panic("exception-table context must not be a needs-stack-map value");
                        }
                    }
                    ei += 1;
                }
            }

            opt_inst = func.layout.prevInst(inst);
        }

        // Remove block parameters from live set.
        const bparams = func.dfg.blockParams(block);
        let p: usize = 0;
        while (p < bparams.len) {
            _.processDef(func, bparams[p]);
            p += 1;
        }
    }

    /// Run backwards liveness analysis on `func` for the given `stack_map_values`.
    pub fn run(*_, func: *Function, stack_map_values: *const EntitySet(Value)): !void {
        _.clear();
        try _.dfs.postOrder(func, &_.post_order, _.allocator);
        try _.reserveCapacity(func);
        try _.initializeBlockToIndexMap();
        try _.initializePredecessorsMap(func);

        // Push blocks in reverse post-order so popping yields post-order.
        let i: usize = _.post_order.items.len;
        while (i > 0) {
            i -= 1;
            try _.worklist.push(@as(u32, @intCast(i)));
        }

        // Fixed-point worklist loop.
        while (bi_u32 := _.worklist.pop()) {
            const block_index = @as(usize, bi_u32);
            const initial_live_in_len = _.live_ins.items[block_index].count();

            // live_out = union(live_in(succ) for succ in successors(block))
            _.succ_buf.clearRetainingCapacity();
            try func.collectBlockSuccessors(_.post_order.items[block_index], &_.succ_buf, _.allocator);
            let s: usize = 0;
            while (s < _.succ_buf.items.len) {
                const succ_index = @as(usize, _.block_to_index.at(_.succ_buf.items[s]));
                let si = _.live_ins.items[succ_index].keyIterator();
                while (k := si.next()) {
                    try _.live_outs.items[block_index].put(_.allocator, k.*, mkVoid());
                }
                s += 1;
            }

            try _.processBlock(func, stack_map_values, block_index, RecordSafepoints.No);

            // live_in |= currently_live
            let cl_it = _.currently_live.keyIterator();
            while (k := cl_it.next()) {
                try _.live_ins.items[block_index].put(_.allocator, k.*, mkVoid());
            }

            if (_.live_ins.items[block_index].count() != initial_live_in_len) {
                const preds = _.predecessors.items[block_index].items;
                let p: usize = 0;
                while (p < preds.len) {
                    try _.worklist.push(preds[p]);
                    p += 1;
                }
            }
        }

        // Final pass: record exact live sets at each safepoint.
        let bi: usize = 0;
        while (bi < _.post_order.items.len) {
            try _.processBlock(func, stack_map_values, bi, RecordSafepoints.Yes);
            std.debug.assert(_.currently_live.count() == _.live_ins.items[bi].count());
            bi += 1;
        }
    }

    /// Return the sorted slice of values live across safepoint `inst`, or null if not a safepoint.
    pub fn safepointLiveValues(inst: Inst): ([]const Value)? {
        if (list := _.safepoints.get(inst.asU32())) {
            return list.items;
        }
        return null;
    }
}

// ---------------------------------------------------------------------------
// StackSlots (Slot Allocation & Free-list Reuse)
// ---------------------------------------------------------------------------

struct StackSlots {
    stack_slots: std.AutoHashMapUnmanaged(u32, StackSlot),
    free_stack_slots: [SLOT_SIZE_LEN]std.ArrayListUnmanaged(StackSlot),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): StackSlots {
        return StackSlots {
            stack_slots: std.AutoHashMapUnmanaged(u32, StackSlot).empty,
            free_stack_slots: .{
                std.ArrayListUnmanaged(StackSlot).empty,
                std.ArrayListUnmanaged(StackSlot).empty,
                std.ArrayListUnmanaged(StackSlot).empty,
                std.ArrayListUnmanaged(StackSlot).empty,
                std.ArrayListUnmanaged(StackSlot).empty,
            },
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.stack_slots.deinit(_.allocator);
        let i: usize = 0;
        while (i < SLOT_SIZE_LEN) {
            _.free_stack_slots[i].deinit(_.allocator);
            i += 1;
        }
    }

    pub fn clear(*_) {
        _.stack_slots.clearRetainingCapacity();
        let i: usize = 0;
        while (i < SLOT_SIZE_LEN) {
            _.free_stack_slots[i].clearRetainingCapacity();
            i += 1;
        }
    }

    pub fn get(val: Value): StackSlot? {
        return _.stack_slots.get(val.asU32());
    }

    pub fn getOrCreateStackSlot(*_, func: *Function, val: Value): !StackSlot {
        std.debug.assert(!func.dfg.valueIsAlias(val));
        const key = val.asU32();
        if (existing := _.stack_slots.get(key)) {
            return existing;
        }
        const ty = func.dfg.valueType(val);
        const size = ty.bytes();
        const slot_size = SlotSize.unwrapNew(size);
        let free_list = &_.free_stack_slots[slot_size.index()];
        let slot: StackSlot = undefined;
        if (free_list.items.len > 0) {
            slot = free_list.pop().?;
        } else {
            std.debug.assert(std.math.isPowerOfTwo(size));
            const log2_size: u8 = @intCast(std.math.log2_int(u32, size));
            slot = try func.createSizedStackSlot(StackSlotData.new(
                StackSlotKind.ExplicitSlot,
                size,
                log2_size,
            ));
        }
        try _.stack_slots.put(_.allocator, key, slot);
        return slot;
    }

    pub fn freeStackSlot(*_, size: SlotSize, slot: StackSlot): !void {
        try _.free_stack_slots[size.index()].append(_.allocator, slot);
    }
}

// ---------------------------------------------------------------------------
// SafepointSpiller
// ---------------------------------------------------------------------------

/// A pass to rewrite a function's instructions to spill and reload values that
/// are live across safepoints, and attach stack-map entries to safepoints.
pub struct SafepointSpiller {
    pub liveness: LivenessAnalysis,
    stack_slots: StackSlots,
    pub make_alias_region: MakeAliasRegionFn?,
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): SafepointSpiller {
        return SafepointSpiller {
            liveness: LivenessAnalysis.init(allocator),
            stack_slots: StackSlots.init(allocator),
            make_alias_region: null,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.liveness.deinit();
        _.stack_slots.deinit();
    }

    /// Clear and reset all internal state for reuse on a new function.
    pub fn clear(*_) {
        _.liveness.clear();
        _.stack_slots.clear();
    }

    /// Identify needs-stack-map values live across safepoints and rewrite `func`.
    pub fn run(*_, func: *Function, stack_map_values: *const EntitySet(Value), pointer_type: Type): !void {
        _.clear();
        try _.liveness.run(func, stack_map_values);
        try _.rewrite(func, pointer_type);
    }

    fn rewriteDef(*_, pos: *FuncCursor, val: Value, pointer_type: Type): !void {
        std.debug.assert(!pos.func.dfg.valueIsAlias(val));
        if (slot := _.stack_slots.get(val)) {
            const ty = pos.func.dfg.valueType(val);
            let flags = MemFlagsData.trusted();
            flags.setNotrap();
            if (_.make_alias_region != null) {
                const cb = _.make_alias_region.?;
                if (region := cb(&pos.func.dfg.alias_regions, ty, slot, 0)) {
                    flags.setAliasRegion(region);
                }
            }
            const addr = try pos.stackAddr(pointer_type, slot, 0);
            * = try pos.store(flags, val, addr, 0);

            const size = SlotSize.fromType(ty).?;
            try _.stack_slots.freeStackSlot(size, slot);
        }
    }

    fn rewriteSafepoint(*_, func: *Function, inst: Inst): !void {
        const live = _.liveness.safepoints.get(inst.asU32()) orelse @panic("rewriteSafepoint called on non-safepoint");
        let i: usize = 0;
        while (i < live.items.len) {
            const val = live.items[i];
            std.debug.assert(!func.dfg.valueIsAlias(val));
            const slot = try _.stack_slots.getOrCreateStackSlot(func, val);
            const ty = func.dfg.valueType(val);
            try func.dfg.appendUserStackMapEntry(inst, UserStackMapEntry {
                ty: ty,
                slot: slot,
                offset: 0,
            });
            i += 1;
        }
    }

    fn rewriteUse(*_, pos: *FuncCursor, val: *Value, pointer_type: Type): !bool {
        std.debug.assert(!pos.func.dfg.valueIsAlias(val.*));
        if (!_.liveness.live_across_any_safepoint.contains(val.*)) {
            return false;
        }
        const ty = pos.func.dfg.valueType(val.*);
        const slot = try _.stack_slots.getOrCreateStackSlot(pos.func, val.*);
        let flags = MemFlagsData.trusted();
        flags.setNotrap();
        if (_.make_alias_region != null) {
            const cb = _.make_alias_region.?;
            if (region := cb(&pos.func.dfg.alias_regions, ty, slot, 0)) {
                flags.setAliasRegion(region);
            }
        }
        const addr = try pos.stackAddr(pointer_type, slot, 0);
        val.* = try pos.load(ty, flags, addr, 0);
        return true;
    }

    /// Split outgoing edges of a safepoint branch (`try_call`) that pass spilled values.
    fn rewriteSafepointEdges(*_, func: *Function, block: Block, inst: Inst, pointer_type: Type): !void {
        const num_dests = func.dfg.instBranchDestinations(inst).len;
        let insert_after = block;

        let args_copy = std.ArrayListUnmanaged(BlockArg).empty;
        defer args_copy.deinit(_.allocator);
        let jump_args = std.ArrayListUnmanaged(BlockArg).empty;
        defer jump_args.deinit(_.allocator);
        let landing_args = std.ArrayListUnmanaged(BlockArg).empty;
        defer landing_args.deinit(_.allocator);

        let i: usize = 0;
        while (i < num_dests) {
            const bc = func.dfg.instBranchDestinations(inst)[i];
            const target = func.dfg.blockCallBlock(bc);
            args_copy.clearRetainingCapacity();
            try args_copy.appendSlice(_.allocator, func.dfg.blockCallArgs(bc));

            let needs_reload = false;
            let a: usize = 0;
            while (a < args_copy.items.len) {
                if (raw_v := args_copy.items[a].asValue()) {
                    const v = func.dfg.resolveAliases(raw_v);
                    if (_.liveness.live_across_any_safepoint.contains(v)) {
                        needs_reload = true;
                        break;
                    }
                }
                a += 1;
            }
            if (!needs_reload) {
                i += 1;
                continue;
            }

            const landing = try func.dfg.makeBlock();
            try func.layout.insertBlockAfter(landing, insert_after);
            if (func.layout.isCold(target)) {
                try func.layout.setCold(landing);
            }
            insert_after = landing;

            jump_args.clearRetainingCapacity();
            landing_args.clearRetainingCapacity();
            let j: usize = 0;
            while (j < args_copy.items.len) {
                const arg = args_copy.items[j];
                if (arg.kind == BlockArgKind.Value) {
                    let val = func.dfg.resolveAliases(arg.value);
                    let pos = FuncCursor.new(func);
                    * = pos.atBottom(landing);
                    * = try _.rewriteUse(&pos, &val, pointer_type);
                    try jump_args.append(_.allocator, BlockArg.fromValue(val));
                } else {
                    const ty = func.dfg.valueType(func.dfg.blockParams(target)[j]);
                    const param = try func.dfg.appendBlockParam(landing, ty);
                    try landing_args.append(_.allocator, arg);
                    try jump_args.append(_.allocator, BlockArg.fromValue(param));
                }
                j += 1;
            }

            let pos = FuncCursor.new(func);
            * = pos.atBottom(landing);
            * = try pos.jump(target, jump_args.items);

            const new_bc = try func.dfg.blockCall(landing, landing_args.items);
            let dests_mut = func.dfg.instBranchDestinationsMut(inst);
            dests_mut[i] = new_bc;
            i += 1;
        }
    }

    fn rewrite(*_, func: *Function, pointer_type: Type): !void {
        let vals = std.ArrayListUnmanaged(Value).empty;
        defer vals.deinit(_.allocator);

        let block_index: usize = 0;
        while (block_index < _.liveness.post_order.items.len) {
            const block = _.liveness.post_order.items[block_index];

            // Eagerly allocate stack slots for all live-out values across any safepoint.
            vals.clearRetainingCapacity();
            let lo_it = _.liveness.live_outs.items[block_index].keyIterator();
            while (k := lo_it.next()) {
                const v = Value.fromU32(k.*);
                if (_.liveness.live_across_any_safepoint.contains(v)) {
                    try vals.append(_.allocator, v);
                }
            }
            std.mem.sort(Value, vals.items, mkVoid(), valueLessThan);
            let vi: usize = 0;
            while (vi < vals.items.len) {
                * = try _.stack_slots.getOrCreateStackSlot(func, vals.items[vi]);
                vi += 1;
            }
            vals.clearRetainingCapacity();

            let opt_inst = func.layout.lastInst(block);
            while (inst := opt_inst) {
                // 1. Spill defs of this instruction.
                let pos_after = FuncCursor.new(func);
                * = pos_after.afterInst(inst);
                vals.clearRetainingCapacity();
                try vals.appendSlice(_.allocator, func.dfg.instResults(inst));
                let ri: usize = 0;
                while (ri < vals.items.len) {
                    try _.rewriteDef(&pos_after, vals.items[ri], pointer_type);
                    ri += 1;
                }

                // 2. Annotate safepoint & split edges if needed.
                if (_.liveness.safepoints.contains(inst.asU32())) {
                    try _.rewriteSafepoint(func, inst);
                    try _.rewriteSafepointEdges(func, block, inst, pointer_type);
                }

                // 3. Rewrite uses of spilled values with reloads.
                let pos_at = FuncCursor.new(func);
                * = pos_at.atInst(inst);
                vals.clearRetainingCapacity();
                try func.dfg.collectInstValues(inst, &vals, _.allocator);
                let replaced_any = false;
                let ui: usize = 0;
                while (ui < vals.items.len) {
                    vals.items[ui] = func.dfg.resolveAliases(vals.items[ui]);
                    if (try _.rewriteUse(&pos_at, &vals.items[ui], pointer_type)) {
                        replaced_any = true;
                    }
                    ui += 1;
                }
                if (replaced_any) {
                    func.dfg.overwriteInstValues(inst, vals.items);
                }
                vals.clearRetainingCapacity();

                opt_inst = func.layout.prevInst(inst);
            }

            // Spill block parameters that are live across any safepoint.
            let pos_top = FuncCursor.new(func);
            * = pos_top.atFirstInsertionPoint(block);
            vals.clearRetainingCapacity();
            try vals.appendSlice(_.allocator, func.dfg.blockParams(block));
            let pi: usize = 0;
            while (pi < vals.items.len) {
                try _.rewriteDef(&pos_top, vals.items[pi], pointer_type);
                pi += 1;
            }
            vals.clearRetainingCapacity();

            block_index += 1;
        }
    }
}
