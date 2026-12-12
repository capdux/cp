// Switch lowering for Cranelift IR.
//
// Unlike `br_table`, `Switch` cases may be sparse or non-0-based.
// Emits efficient code using binary search trees, linear search branches,
// jump tables (`br_table`), or a combination of all three.
//
// Ported faithfully from `cranelift-frontend@0.138.1/src/switch.rs`.

const std = @import("std");
import { FunctionBuilder } from "./frontend.cp";
import {
    Block,
    BlockArg,
    BlockCall,
    IntCC,
    JumpTableData,
    Value,
    I32,
    I64,
    I128,
} from "./ir.cp";

pub const EntryIndex = u128;

pub struct SwitchEntry {
    pub index: EntryIndex,
    pub block: Block,
}

fn switchEntryLessThan(_ctx: void, a: SwitchEntry, b: SwitchEntry): bool {
    * = _ctx;
    return a.index < b.index;
}

/// Represents a contiguous range of cases to switch on.
///
/// For example: `10 => block1, 11 => block2, 12 => block7` is represented as
/// `ContiguousCaseRange { first_index: 10, blocks: [block1, block2, block7] }`.
pub struct ContiguousCaseRange {
    /// Entry index of the first case in this range.
    pub first_index: EntryIndex,
    /// Blocks to jump to, sorted in ascending order of entry index.
    pub blocks: std.ArrayListUnmanaged(Block),
    pub allocator: std.mem.Allocator,

    pub static fn init(first_index: EntryIndex, allocator: std.mem.Allocator): ContiguousCaseRange {
        return ContiguousCaseRange {
            first_index: first_index,
            blocks: std.ArrayListUnmanaged(Block).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.blocks.deinit(_.allocator);
    }

    /// Returns `Some` block when there is only a single block in this range.
    pub fn singleBlock(): Block? {
        if (_.blocks.items.len == 1) {
            return _.blocks.items[0];
        }
        return null;
    }
}

struct SearchTask {
    pub block: Block?,
    pub ranges: []const ContiguousCaseRange,
}

/// Sparse / non-0-based multi-way branch builder.
pub struct Switch {
    cases: std.AutoHashMapUnmanaged(EntryIndex, Block),
    allocator: std.mem.Allocator,

    /// Create a new empty `Switch` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): Switch {
        return Switch {
            cases: std.AutoHashMapUnmanaged(EntryIndex, Block).empty,
            allocator: allocator,
        };
    }

    /// Create a new empty `Switch` using `std.heap.page_allocator`.
    pub static fn new(): Switch {
        return Switch.init(std.heap.page_allocator);
    }

    pub fn deinit(*_) {
        _.cases.deinit(_.allocator);
    }

    /// Set a switch entry mapping `index` to `block`.
    /// Panics if `index` has already been set.
    pub fn setEntry(*_, index: EntryIndex, block: Block): !void {
        const gop = try _.cases.getOrPut(_.allocator, index);
        if (gop.found_existing) {
            @panic("Tried to set the same switch entry twice");
        }
        gop.value_ptr.* = block;
    }

    /// Get a pointer to the underlying case map.
    pub fn entries(*_): *const std.AutoHashMapUnmanaged(EntryIndex, Block) {
        return &_.cases;
    }

    /// Number of cases currently registered.
    pub fn len(): usize {
        return _.cases.count();
    }

    /// Returns `true` if no cases have been registered.
    pub fn isEmpty(): bool {
        return _.cases.count() == 0;
    }

    /// Turn `cases` into a sorted list of non-overlapping, non-empty `ContiguousCaseRange`s.
    pub fn collectContiguousCaseRanges(*_): !std.ArrayListUnmanaged(ContiguousCaseRange) {
        let sorted = std.ArrayListUnmanaged(SwitchEntry).empty;
        defer sorted.deinit(_.allocator);

        let it = _.cases.iterator();
        while (entry := it.next()) {
            try sorted.append(_.allocator, SwitchEntry {
                index: entry.key_ptr.*,
                block: entry.value_ptr.*,
            });
        }
        std.mem.sort(SwitchEntry, sorted.items, {}, switchEntryLessThan);

        let ranges = std.ArrayListUnmanaged(ContiguousCaseRange).empty;
        let last_index: EntryIndex? = null;
        let i: usize = 0;
        while (i < sorted.items.len) {
            const se = sorted.items[i];
            if (prev := last_index) {
                if (se.index > prev + 1) {
                    try ranges.append(_.allocator, ContiguousCaseRange.init(se.index, _.allocator));
                }
            } else {
                try ranges.append(_.allocator, ContiguousCaseRange.init(se.index, _.allocator));
            }
            const last_range = &ranges.items[ranges.items.len - 1];
            try last_range.blocks.append(last_range.allocator, se.block);
            last_index = se.index;
            i += 1;
        }
        return ranges;
    }

    /// Binary search for the right `ContiguousCaseRange`.
    static fn buildSearchTree(
        bx: *FunctionBuilder,
        val: Value,
        otherwise: Block,
        ranges: []const ContiguousCaseRange,
        allocator: std.mem.Allocator,
    ): !void {
        if (ranges.len == 0) {
            let ib = bx.ins();
            * = try ib.jump(otherwise, &.{});
            return;
        }

        if (ranges.len <= 3) {
            try Switch.buildSearchBranches(bx, val, otherwise, ranges, allocator);
            return;
        }

        let stack = std.ArrayListUnmanaged(SearchTask).empty;
        defer stack.deinit(allocator);
        try stack.append(allocator, SearchTask { block: null, ranges: ranges });

        while (stack.items.len > 0) {
            const task = stack.pop().?;
            if (b := task.block) {
                bx.switchToBlock(b);
            }

            if (task.ranges.len <= 3) {
                try Switch.buildSearchBranches(bx, val, otherwise, task.ranges, allocator);
            } else {
                const split_point = task.ranges.len / 2;
                const left = task.ranges[0..split_point];
                const right = task.ranges[split_point..];

                const left_block = try bx.createBlock();
                const right_block = try bx.createBlock();

                const first_index = right[0].first_index;
                const should_take_right = try icmpImmU128(
                    bx,
                    IntCC.UnsignedGreaterThanOrEqual,
                    val,
                    first_index,
                );
                let ib = bx.ins();
                * = try ib.brif(should_take_right, right_block, &.{}, left_block, &.{});

                try bx.sealBlock(left_block);
                try bx.sealBlock(right_block);

                try stack.append(allocator, SearchTask { block: left_block, ranges: left });
                try stack.append(allocator, SearchTask { block: right_block, ranges: right });
            }
        }
    }

    /// Linear search for the right `ContiguousCaseRange` (for <= 3 ranges).
    static fn buildSearchBranches(
        bx: *FunctionBuilder,
        val: Value,
        otherwise: Block,
        ranges: []const ContiguousCaseRange,
        allocator: std.mem.Allocator,
    ): !void {
        let ix: usize = ranges.len;
        while (ix > 0) {
            ix -= 1;
            const range = &ranges[ix];
            const alternate = if (ix == 0) otherwise else try bx.createBlock();

            if (range.first_index == 0) {
                std.debug.assert(alternate.eql(otherwise));
                if (single := range.singleBlock()) {
                    let ib = bx.ins();
                    * = try ib.brif(val, otherwise, &.{}, single, &.{});
                } else {
                    try Switch.buildJumpTable(bx, val, otherwise, 0, range.blocks.items, allocator);
                }
            } else {
                if (single := range.singleBlock()) {
                    const is_good = try icmpImmU128(bx, IntCC.Equal, val, range.first_index);
                    let ib = bx.ins();
                    * = try ib.brif(is_good, single, &.{}, alternate, &.{});
                } else {
                    const is_good = try icmpImmU128(
                        bx,
                        IntCC.UnsignedGreaterThanOrEqual,
                        val,
                        range.first_index,
                    );
                    const jt_block = try bx.createBlock();
                    let ib = bx.ins();
                    * = try ib.brif(is_good, jt_block, &.{}, alternate, &.{});
                    try bx.sealBlock(jt_block);
                    bx.switchToBlock(jt_block);
                    try Switch.buildJumpTable(
                        bx,
                        val,
                        otherwise,
                        range.first_index,
                        range.blocks.items,
                        allocator,
                    );
                }
            }

            if (!alternate.eql(otherwise)) {
                try bx.sealBlock(alternate);
                bx.switchToBlock(alternate);
            }
        }
    }

    static fn buildJumpTable(
        bx: *FunctionBuilder,
        val: Value,
        otherwise: Block,
        first_index: EntryIndex,
        blocks: []const Block,
        allocator: std.mem.Allocator,
    ): !void {
        std.debug.assert(blocks.len <= std.math.maxInt(u32));

        const default_bc = try bx.func.dfg.blockCall(otherwise, &.{});
        let entry_bcs = std.ArrayListUnmanaged(BlockCall).empty;
        defer entry_bcs.deinit(allocator);
        let i: usize = 0;
        while (i < blocks.len) {
            try entry_bcs.append(allocator, try bx.func.dfg.blockCall(blocks[i], &.{}));
            i += 1;
        }
        const jt_data = try JumpTableData.init(default_bc, entry_bcs.items, bx.func.allocator);
        const jump_table = try bx.createJumpTable(jt_data);

        let discr = val;
        if (first_index != 0) {
            if (first_index <= std.math.maxInt(u64)) {
                const fi_u64: u64 = @intCast(first_index);
                const fi_i64: i64 = @bitCast(fi_u64);
                let ib = bx.ins();
                discr = try ib.iaddImmS(val, 0 -% fi_i64);
            } else {
                const lsb_u64: u64 = @truncate(first_index);
                const msb_u64: u64 = @truncate(first_index >> 64);
                let ib = bx.ins();
                const lsb = try ib.iconst(I64, @bitCast(lsb_u64));
                const msb = try ib.iconst(I64, @bitCast(msb_u64));
                const index_val = try ib.iconcat(lsb, msb);
                discr = try ib.isub(val, index_val);
            }
        }

        const discr_bits = bx.func.dfg.valueType(discr).bits();
        if (discr_bits > 32) {
            const new_block = try bx.createBlock();
            let ib = bx.ins();
            const bigger_than_u32 = try ib.icmpImmU(
                IntCC.UnsignedGreaterThan,
                discr,
                @as(i64, std.math.maxInt(u32)),
            );
            * = try ib.brif(bigger_than_u32, otherwise, &.{}, new_block, &.{});
            try bx.sealBlock(new_block);
            bx.switchToBlock(new_block);
            let ib2 = bx.ins();
            discr = try ib2.ireduce(I32, discr);
        } else if (discr_bits < 32) {
            let ib = bx.ins();
            discr = try ib.uextend(I32, discr);
        }

        let ib_end = bx.ins();
        * = try ib_end.brTable(discr, jump_table);
    }

    /// Emit the switch instructions into `bx`, branching on `val` with default block `otherwise`.
    pub fn emit(*_, bx: *FunctionBuilder, val: Value, otherwise: Block): !void {
        // Validate that the type of `val` is wide enough to address all cases.
        let max_key: EntryIndex = 0;
        let kit = _.cases.keyIterator();
        while (k := kit.next()) {
            if (k.* > max_key) {
                max_key = k.*;
            }
        }
        const val_ty = bx.func.dfg.valueType(val);
        const val_ty_max = val_ty.bounds(false).max;
        if (max_key > val_ty_max) {
            @panic("The switch index type does not fit the maximum switch entry");
        }

        let ranges = try _.collectContiguousCaseRanges();
        defer {
            let i: usize = 0;
            while (i < ranges.items.len) {
                ranges.items[i].deinit();
                i += 1;
            }
            ranges.deinit(_.allocator);
        }
        try Switch.buildSearchTree(bx, val, otherwise, ranges.items, _.allocator);
    }
}

/// Emit an unsigned integer comparison against a `u128` immediate.
pub fn icmpImmU128(bx: *FunctionBuilder, cond: IntCC, x: Value, y: u128): !Value {
    if (y <= std.math.maxInt(u64)) {
        const y_u64: u64 = @intCast(y);
        let ib = bx.ins();
        return ib.icmpImmU(cond, x, @bitCast(y_u64));
    }
    std.debug.assert(bx.func.dfg.valueType(x).eql(I128));
    const lsb_u64: u64 = @truncate(y);
    const msb_u64: u64 = @truncate(y >> 64);
    let ib = bx.ins();
    const lsb = try ib.iconst(I64, @bitCast(lsb_u64));
    const msb = try ib.iconst(I64, @bitCast(msb_u64));
    const index_val = try ib.iconcat(lsb, msb);
    return ib.icmp(cond, x, index_val);
}
