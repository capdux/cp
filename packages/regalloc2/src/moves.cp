// Parallel move resolution and scratch / stack-to-stack move lowering.
// Ported from `crates.io/regalloc2@0.15.4/src/moves.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { u64Key } from "./entity_index.cp";
import { Allocation, PReg, VOID_UNIT } from "./types.cp";

/// A single move `(src -> dst)` with auxiliary metadata `data: u32`.
pub struct MoveElem {
    pub src: Allocation = Allocation.none();
    pub dst: Allocation = Allocation.none();
    pub data: u32 = 0;

    pub static fn init(src: Allocation, dst: Allocation, data: u32): MoveElem {
        return MoveElem { src: src, dst: dst, data: data };
    }

    pub fn eql(other: MoveElem): bool {
        return _.src.eql(other.src) and _.dst.eql(other.dst) and _.data == other.data;
    }
}

/// Resolved sequential move list, recording whether a scratch allocation (`Allocation.none()`) was used.
pub struct MoveVecWithScratch {
    pub moves: ManagedVec<MoveElem> = ManagedVec<MoveElem>.init(std.heap.page_allocator);
    pub scratch_used: bool = false;

    pub static fn init(): MoveVecWithScratch {
        return MoveVecWithScratch {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.moves.deinit();
    }

    pub fn needsScratch(): bool {
        return _.scratch_used;
    }

    /// Replace any `Allocation.none()` placeholder with `scratch` in-place.
    pub fn applyScratch(*_, scratch: Allocation) {
        if (!_.scratch_used) {
            return;
        }
        for (m of _.moves.items) {
            std.debug.assert(!m.src.eql(scratch) and !m.dst.eql(scratch));
            std.debug.assert(!(m.src.isNone() and m.dst.isNone()));
        }
        let i: usize = 0;
        while (i < _.moves.items.len) : (i += 1) {
            if (_.moves.items[i].src.isNone()) {
                _.moves.items[i].src = scratch;
            }
            if (_.moves.items[i].dst.isNone()) {
                _.moves.items[i].dst = scratch;
            }
        }
        _.scratch_used = false;
    }
}

enum DfsState: u8 {
    ToDo = 0,
    Pending = 1,
    Done = 2,
}

fn moveElemLessThan(_ctx: void, a: MoveElem, b: MoveElem): bool {
    * = _ctx;
    const ka = u64Key(a.dst.rawBits(), a.src.rawBits());
    const kb = u64Key(b.dst.rawBits(), b.src.rawBits());
    if (ka != kb) {
        return ka < kb;
    }
    return a.data < b.data;
}

fn binarySearchByDst(items: []const MoveElem, target: Allocation): usize? {
    let lo: usize = 0;
    let hi: usize = items.len;
    const key = target.rawBits();
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const mid_key = items[mid].dst.rawBits();
        if (mid_key == key) {
            return mid;
        } else if (mid_key < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

/// Resolves a set of simultaneous parallel moves into an equivalent sequence of sequential moves.
pub struct ParallelMoves {
    pub parallel_moves: ManagedVec<MoveElem> = ManagedVec<MoveElem>.init(std.heap.page_allocator);

    pub static fn init(): ParallelMoves {
        return ParallelMoves {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.parallel_moves.deinit();
    }

    pub fn clear(*_) {
        _.parallel_moves.clearRetainingCapacity();
    }

    pub fn add(*_, alloc: std.mem.Allocator, src: Allocation, dst: Allocation, data: u32): !void {
        if (_.parallel_moves.buf.len == 0) {
            _.parallel_moves.alloc = alloc;
        }
        try _.parallel_moves.push(MoveElem.init(src, dst, data));
    }

    pub fn isEmpty(): bool {
        return _.parallel_moves.items.len == 0;
    }

    fn sourcesOverlapDests(): bool {
        for (m of _.parallel_moves.items) {
            if (binarySearchByDst(_.parallel_moves.items, m.src) != null) {
                return true;
            }
        }
        return false;
    }

    /// Resolve parallel moves into a sequential `MoveVecWithScratch`.
    /// Consumes/drains `_.parallel_moves` into the returned `MoveVecWithScratch`.
    pub fn resolve(*_, alloc: std.mem.Allocator): !MoveVecWithScratch {
        if (_.parallel_moves.items.len <= 1) {
            let out = MoveVecWithScratch {
                moves: ManagedVec<MoveElem>.init(alloc),
                scratch_used: false,
            };
            try out.moves.appendSlice(_.parallel_moves.items);
            return out;
        }

        // Sort by (dst, src, data) so we can dedup and binary search by dst.
        std.mem.sort(MoveElem, _.parallel_moves.items, VOID_UNIT, moveElemLessThan);

        // Deduplicate identical moves.
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.parallel_moves.items.len) : (read_idx += 1) {
            if (write_idx == 0 or !_.parallel_moves.items[read_idx].eql(_.parallel_moves.items[write_idx - 1])) {
                _.parallel_moves.items[write_idx] = _.parallel_moves.items[read_idx];
                write_idx += 1;
            }
        }
        _.parallel_moves.truncate(write_idx);

        // Filter out self-moves (src == dst).
        write_idx = 0;
        read_idx = 0;
        while (read_idx < _.parallel_moves.items.len) : (read_idx += 1) {
            const m = _.parallel_moves.items[read_idx];
            if (!m.src.eql(m.dst)) {
                _.parallel_moves.items[write_idx] = m;
                write_idx += 1;
            }
        }
        _.parallel_moves.truncate(write_idx);

        if (_.parallel_moves.items.len <= 1 or !_.sourcesOverlapDests()) {
            let out = MoveVecWithScratch {
                moves: ManagedVec<MoveElem>.init(alloc),
                scratch_used: false,
            };
            try out.moves.appendSlice(_.parallel_moves.items);
            return out;
        }

        const n = _.parallel_moves.items.len;
        const NONE_IDX: usize = std.math.maxInt(usize);

        let must_come_before = ManagedVec<usize>.init(alloc);
        try must_come_before.reserve(n);
        for (m of _.parallel_moves.items) {
            const found = binarySearchByDst(_.parallel_moves.items, m.src);
            must_come_before.appendAssumeCapacity(found orelse NONE_IDX);
        }

        let ret = MoveVecWithScratch {
            moves: ManagedVec<MoveElem>.init(alloc),
            scratch_used: false,
        };
        errdefer ret.deinit(alloc);
        try ret.moves.reserve(n + 4);

        let stack = ManagedVec<usize>.init(alloc);

        let state = ManagedVec<DfsState>.init(alloc);
        try state.reserve(n);
        state.len = n;
        state.items = state.buf[0..n];
        @memset(state.items, DfsState.ToDo);

        let scratch_used = false;
        let scan_start: usize = 0;

        while (true) {
            let next_todo: usize? = null;
            while (scan_start < n) : (scan_start += 1) {
                if (state.items[scan_start] == DfsState.ToDo) {
                    next_todo = scan_start;
                    break;
                }
            }
            const start_node = next_todo orelse break;

            try stack.push(start_node);
            state.items[start_node] = DfsState.Pending;

            while (stack.items.len > 0) {
                const top = stack.items[stack.items.len - 1];
                std.debug.assert(state.items[top] == DfsState.Pending);
                const next = must_come_before.items[top];
                if (next == NONE_IDX or state.items[next] == DfsState.Done) {
                    try ret.moves.push(_.parallel_moves.items[top]);
                    state.items[top] = DfsState.Done;
                    * = stack.pop();
                    while (stack.items.len > 0) {
                        const popped = stack.pop().?;
                        try ret.moves.push(_.parallel_moves.items[popped]);
                        state.items[popped] = DfsState.Done;
                    }
                } else if (state.items[next] == DfsState.ToDo) {
                    try stack.push(next);
                    state.items[next] = DfsState.Pending;
                } else {
                    // Found a cycle: break it using `Allocation.none()` as scratch placeholder.
                    std.debug.assert(top != next);
                    state.items[top] = DfsState.Done;
                    * = stack.pop();

                    const top_move = _.parallel_moves.items[top];
                    scratch_used = true;

                    try ret.moves.push(MoveElem.init(Allocation.none(), top_move.dst, top_move.data));
                    while (stack.items.len > 0) {
                        const move_idx = stack.pop().?;
                        state.items[move_idx] = DfsState.Done;
                        try ret.moves.push(_.parallel_moves.items[move_idx]);
                        if (move_idx == next) {
                            break;
                        }
                    }
                    try ret.moves.push(MoveElem.init(top_move.src, Allocation.none(), 0));
                }
            }
        }

        // Reverse postorder to get execution order.
        std.mem.reverse(MoveElem, ret.moves.items);
        ret.scratch_used = scratch_used;
        return ret;
    }
}

/// Callbacks provided to `MoveAndScratchResolver` to locate scratch regs, stack slots,
/// and identify stack-like allocations (including fixed stack PRegs).
pub struct ScratchResolverCallbacks {
    pub ctx: *anyopaque;
    pub find_free_reg: *const fn (ctx: *anyopaque) Allocation?;
    pub get_stackslot: *const fn (ctx: *anyopaque) Allocation;
    pub is_stack_alloc: *const fn (ctx: *anyopaque, a: Allocation) bool;
    pub borrowed_scratch_reg: PReg;
}

/// Final stage of move resolution: fills scratch placeholders and eliminates stack-to-stack moves.
pub struct MoveAndScratchResolver {
    pub cb: ScratchResolverCallbacks;

    pub static fn init(cb: ScratchResolverCallbacks): MoveAndScratchResolver {
        return MoveAndScratchResolver { cb: cb };
    }

    fn isStackToStack(src: Allocation, dst: Allocation): bool {
        return _.cb.is_stack_alloc(_.cb.ctx, src) and _.cb.is_stack_alloc(_.cb.ctx, dst);
    }

    pub fn compute(
        *_,
        alloc: std.mem.Allocator,
        resolved: *MoveVecWithScratch,
    ): !ManagedVec<MoveElem> {
        if (resolved.needsScratch()) {
            const scratch = _.cb.find_free_reg(_.cb.ctx) orelse _.cb.get_stackslot(_.cb.ctx);
            resolved.applyScratch(scratch);
        }

        let has_stack_to_stack = false;
        for (m of resolved.moves.items) {
            if (_.isStackToStack(m.src, m.dst)) {
                has_stack_to_stack = true;
                break;
            }
        }
        if (!has_stack_to_stack) {
            let out = ManagedVec<MoveElem>.init(alloc);
            try out.appendSlice(resolved.moves.items);
            return out;
        }

        let scratch_reg = Allocation.none();
        let save_slot: Allocation? = null;
        if (free_reg := _.cb.find_free_reg(_.cb.ctx)) {
            scratch_reg = free_reg;
            save_slot = null;
        } else {
            scratch_reg = Allocation.reg(_.cb.borrowed_scratch_reg);
            save_slot = _.cb.get_stackslot(_.cb.ctx);
        }

        let scratch_dirty = false;
        let save_dirty = true;

        let result = ManagedVec<MoveElem>.init(alloc);

        for (m of resolved.moves.items) {
            if (_.isStackToStack(m.src, m.dst)) {
                if (slot := save_slot) {
                    if (save_dirty) {
                        std.debug.assert(!scratch_dirty);
                        try result.push(MoveElem.init(scratch_reg, slot, 0));
                        save_dirty = false;
                    }
                }
                try result.push(MoveElem.init(m.src, scratch_reg, m.data));
                try result.push(MoveElem.init(scratch_reg, m.dst, m.data));
                scratch_dirty = true;
            } else {
                if (m.src.eql(scratch_reg) and scratch_dirty) {
                    std.debug.assert(!save_dirty);
                    const slot = save_slot.?;
                    try result.push(MoveElem.init(slot, scratch_reg, 0));
                    scratch_dirty = false;
                }
                if (m.dst.eql(scratch_reg)) {
                    scratch_dirty = false;
                    save_dirty = true;
                }
                try result.push(m);
            }
        }

        if (slot := save_slot) {
            if (scratch_dirty) {
                std.debug.assert(!save_dirty);
                try result.push(MoveElem.init(slot, scratch_reg, 0));
            }
        }

        return result;
    }
}
