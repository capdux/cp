// LRU physical-register cache, doubly-linked VRegSet, and operand view helpers for Fastalloc.
// Ported from `crates.io/regalloc2@0.15.4/src/fastalloc/{lru.rs, vregset.rs, iter.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { INVALID_INDEX_U32 } from "./entity_index.cp";
import {
    Operand,
    OperandConstraintTag,
    OperandKind,
    OperandPos,
    PReg,
    PRegSet,
    RegClass,
    VReg,
} from "./types.cp";

pub const LRU_NONE: u8 = 0xff;

/// Node in the circular doubly-linked LRU list for a single register class.
pub struct LruNode {
    pub prev: u8 = LRU_NONE;
    pub next: u8 = LRU_NONE;
}

/// Least-recently-used physical register cache backed by a fixed 64-entry vector.
pub struct Lru {
    pub data: [64]LruNode = undefined;
    pub head: u8 = LRU_NONE;
    pub regclass: RegClass = RegClass.Int;

    pub static fn init(regclass: RegClass, regs: PRegSet): Lru {
        let out = Lru {
            data: undefined,
            head: LRU_NONE,
            regclass: regclass,
        };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            out.data[i] = LruNode { prev: LRU_NONE, next: LRU_NONE };
        }

        let reg_list: [64]PReg = undefined;
        let count: usize = 0;
        let it = regs.iter();
        while (r := it.next()) {
            if (r.regClass() == regclass) {
                reg_list[count] = r;
                count += 1;
            }
        }

        if (count == 0) {
            return out;
        }

        i = 0;
        while (i < count) : (i += 1) {
            const reg = reg_list[i];
            const prev_reg = if (i == 0) reg_list[count - 1] else reg_list[i - 1];
            const next_reg = if (i + 1 >= count) reg_list[0] else reg_list[i + 1];
            out.data[reg.hwEnc()].prev = @intCast(prev_reg.hwEnc());
            out.data[reg.hwEnc()].next = @intCast(next_reg.hwEnc());
        }
        out.head = @intCast(reg_list[0].hwEnc());
        return out;
    }

    pub fn isEmpty(): bool {
        return _.head == LRU_NONE;
    }

    fn removeNode(*_, hw_enc: usize) {
        const iprev: usize = @as(usize, _.data[hw_enc].prev);
        const inext: usize = @as(usize, _.data[hw_enc].next);
        _.data[iprev].next = _.data[hw_enc].next;
        _.data[inext].prev = _.data[hw_enc].prev;
        _.data[hw_enc].prev = LRU_NONE;
        _.data[hw_enc].next = LRU_NONE;
        if (hw_enc == @as(usize, _.head)) {
            if (hw_enc == inext) {
                _.head = LRU_NONE;
            } else {
                _.head = @intCast(inext);
            }
        }
    }

    fn insertBefore(*_, i: u8, j: u8) {
        const prev = _.data[@as(usize, j)].prev;
        _.data[@as(usize, prev)].next = i;
        _.data[@as(usize, j)].prev = i;
        _.data[@as(usize, i)] = LruNode { prev: prev, next: j };
    }

    /// Mark `preg` as the most recently used register in its class.
    pub fn poke(*_, preg: PReg) {
        if (_.isEmpty()) {
            return;
        }
        const prev_newest = _.head;
        const hw_enc: u8 = @intCast(preg.hwEnc());
        if (hw_enc == prev_newest) {
            return;
        }
        if (_.data[@as(usize, hw_enc)].prev == LRU_NONE) {
            return;
        }
        if (_.data[@as(usize, prev_newest)].prev != hw_enc) {
            _.removeNode(@as(usize, hw_enc));
            _.insertBefore(hw_enc, _.head);
        }
        _.head = hw_enc;
    }

    /// Return the least recently used register in this class.
    pub fn pop(): PReg {
        std.debug.assert(!_.isEmpty());
        const oldest = _.data[@as(usize, _.head)].prev;
        return PReg.new(@as(usize, oldest), _.regclass);
    }

    /// Return the least recently used register that is a member of `allowed`.
    pub fn last(allowed: PRegSet): PReg? {
        if (_.isEmpty()) {
            return null;
        }
        let cur = _.data[@as(usize, _.head)].prev;
        const init_last = cur;
        while (true) {
            const preg = PReg.new(@as(usize, cur), _.regclass);
            if (allowed.contains(preg)) {
                return preg;
            }
            cur = _.data[@as(usize, cur)].prev;
            if (cur == init_last) {
                return null;
            }
        }
    }
}

/// Three-class array of LRU caches (`Int`, `Float`, `Vector`).
pub struct Lrus {
    pub items: [3]Lru = undefined;

    pub static fn init(int_regs: PRegSet, float_regs: PRegSet, vec_regs: PRegSet): Lrus {
        return Lrus {
            items: [
                Lru.init(RegClass.Int, int_regs),
                Lru.init(RegClass.Float, float_regs),
                Lru.init(RegClass.Vector, vec_regs),
            ],
        };
    }

    pub fn getMut(*_, rc: RegClass): *Lru {
        return &_.items[rc.index()];
    }

    pub fn get(*_, rc: RegClass): *const Lru {
        return &_.items[rc.index()];
    }
}

/// Doubly-linked node for `VRegSet`.
pub struct VRegNode {
    pub next: u32 = INVALID_INDEX_U32;
    pub prev: u32 = INVALID_INDEX_U32;
    pub vreg: VReg = VReg.invalid();
}

/// O(1) insertion, O(1) removal, and O(|live|) iteration set of virtual registers.
pub struct VRegSet {
    pub items: ManagedVec<VRegNode> = ManagedVec<VRegNode>.init(std.heap.page_allocator);
    pub head: u32 = 0;

    pub static fn withCapacity(alloc: std.mem.Allocator, num_vregs: usize): !VRegSet {
        const sentinel: u32 = @intCast(num_vregs);
        let items = ManagedVec<VRegNode>.init(alloc);
        try items.reserve(num_vregs + 1);
        items.len = num_vregs + 1;
        items.items = items.buf[0 .. num_vregs + 1];
        let i: usize = 0;
        while (i <= num_vregs) : (i += 1) {
            items.items[i] = VRegNode {
                prev: sentinel,
                next: sentinel,
                vreg: VReg.invalid(),
            };
        }
        return VRegSet {
            items: items,
            head: sentinel,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.items.deinit();
    }

    pub fn insert(*_, vr: VReg) {
        const idx = vr.vreg();
        std.debug.assert(_.items.items[idx].vreg.eql(VReg.invalid()));
        const head_idx: usize = @as(usize, _.head);
        const old_head_next = _.items.items[head_idx].next;
        _.items.items[idx] = VRegNode {
            next: old_head_next,
            prev: _.head,
            vreg: vr,
        };
        const idx_u32: u32 = @intCast(idx);
        _.items.items[head_idx].next = idx_u32;
        _.items.items[@as(usize, old_head_next)].prev = idx_u32;
    }

    pub fn remove(*_, vreg_num: usize) {
        if (_.items.items[vreg_num].vreg.isInvalid()) {
            return;
        }
        const prev = _.items.items[vreg_num].prev;
        const next = _.items.items[vreg_num].next;
        _.items.items[@as(usize, prev)].next = next;
        _.items.items[@as(usize, next)].prev = prev;
        _.items.items[vreg_num].vreg = VReg.invalid();
    }

    pub fn isEmpty(): bool {
        return _.items.items[@as(usize, _.head)].next == _.head;
    }

    pub fn iter(): VRegSetIter {
        return VRegSetIter {
            curr_item: _.items.items[@as(usize, _.head)].next,
            head: _.head,
            items: _.items.items,
        };
    }
}

/// Iterator over live `VReg`s in a `VRegSet`.
pub struct VRegSetIter {
    pub curr_item: u32 = 0;
    pub head: u32 = 0;
    pub items: []const VRegNode = &.{};

    pub fn next(*_): VReg? {
        if (_.curr_item != _.head) {
            const node = _.items[@as(usize, _.curr_item)];
            _.curr_item = node.next;
            return node.vreg;
        }
        return null;
    }
}

/// Exclusive lifetime phase of an operand within a single instruction.
pub enum ExclusiveOperandPos: u8 {
    EarlyOnly = 0,
    LateOnly = 1,
    Both = 2,

    pub fn index(): usize {
        return @as(usize, @intFromEnum(_));
    }

    pub static fn fromOperand(op: Operand): ExclusiveOperandPos {
        const k = op.kind();
        const p = op.pos();
        if ((k == OperandKind.Use and p == OperandPos.Late) or
            (k == OperandKind.Def and p == OperandPos.Early))
        {
            return ExclusiveOperandPos.Both;
        }
        if (std.meta.activeTag(op.constraint()) == OperandConstraintTag.Reuse) {
            return ExclusiveOperandPos.Both;
        }
        if (p == OperandPos.Early) {
            return ExclusiveOperandPos.EarlyOnly;
        }
        return ExclusiveOperandPos.LateOnly;
    }
}
