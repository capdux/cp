// Core register allocator types, bit-packed encodings, MachineEnv, Output, and Function interface.
// Ported from `crates.io/regalloc2@0.15.4/src/lib.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Inst, Block, InstRange, INVALID_INDEX_U32 } from "./entity_index.cp";

/// Register classes.
///
/// Every value has a register class, which is disjoint from all other classes.
/// For tight bit-packing throughout our data structures, we support three
/// classes: `Int`, `Float`, and `Vector`.
pub enum RegClass: u8 {
    Int = 0,
    Float = 1,
    Vector = 2,

    pub fn index(): usize {
        return @as(usize, @intFromEnum(_));
    }

    pub static fn fromIndex(idx: usize): RegClass {
        return switch (idx) {
            0 => RegClass.Int,
            1 => RegClass.Float,
            2 => RegClass.Vector,
            else => unreachable,
        };
    }

    pub fn shortName(): []const u8 {
        return switch (_) {
            .Int => "i",
            .Float => "f",
            .Vector => "v",
        };
    }
}

/// Number of supported register classes.
pub const NUM_REG_CLASSES: usize = 3;

/// Void unit value for Zig 0.17 tagged union void payloads and void HashMap values.
pub const VOID_UNIT: void = undefined;

/// A physical register. Contains a physical register number (6 bits, 0..63) and a `RegClass` (2 bits).
///
/// `hwEnc()` is per-class; `index()` is in a single 8-bit index space shared by all classes
/// (0..63 for Int, 64..127 for Float, 128..191 for Vector).
pub struct PReg {
    pub bits: u8 = PReg.INVALID_BITS;

    pub const MAX_BITS: usize = 6;
    pub const MAX: usize = (1 << 6) - 1;
    pub const NUM_INDEX: usize = 1 << 8;
    pub const INVALID_BITS: u8 = 63;

    /// Create a new `PReg`. `hw_enc` must fit in 6 bits (`<= 63`).
    pub static fn new(hw_enc: usize, reg_class: RegClass): PReg {
        std.debug.assert(hw_enc <= PReg.MAX);
        const cls: u8 = @intFromEnum(reg_class);
        const enc: u8 = @intCast(hw_enc);
        return PReg {
            bits: (cls << PReg.MAX_BITS) | enc,
        };
    }

    /// Physical register hardware encoding within its class (0..63).
    pub fn hwEnc(): usize {
        return @as(usize, _.bits) & PReg.MAX;
    }

    /// Register class of this physical register.
    pub fn regClass(): RegClass {
        const cls = (_.bits >> PReg.MAX_BITS) & 0b11;
        return switch (cls) {
            0 => RegClass.Int,
            1 => RegClass.Float,
            2 => RegClass.Vector,
            else => unreachable,
        };
    }

    /// Unified index across all register classes (0..255).
    pub fn index(): usize {
        return @as(usize, _.bits);
    }

    /// Construct a `PReg` from its unified `.index()`.
    pub static fn fromIndex(idx: usize): PReg {
        return PReg {
            bits: @intCast(idx & (PReg.NUM_INDEX - 1)),
        };
    }

    /// Return the invalid `PReg` sentinel.
    pub static fn invalid(): PReg {
        return PReg { bits: PReg.INVALID_BITS };
    }

    /// Return whether this `PReg` is invalid.
    pub fn isInvalid(): bool {
        return _.bits == PReg.INVALID_BITS;
    }

    /// Return whether this `PReg` is valid.
    pub fn isValid(): bool {
        return _.bits != PReg.INVALID_BITS;
    }

    /// Return a valid `PReg` or `null` if invalid.
    pub fn asValid(): PReg? {
        if (_.bits == PReg.INVALID_BITS) {
            return null;
        }
        return _;
    }

    pub fn eql(other: PReg): bool {
        return _.bits == other.bits;
    }

    pub fn lt(other: PReg): bool {
        return _.bits < other.bits;
    }

    pub fn order(other: PReg): std.math.Order {
        return std.math.order(_.bits, other.bits);
    }

    pub fn format(writer: anytype): !void {
        try writer.print("p{d}{s}", .{ _.hwEnc(), _.regClass().shortName() });
    }
}

/// A physical register set backed by a fixed 256-bit bitset (4 x u64 words).
/// Used to represent clobbers, allocatable sets, and register masks efficiently.
pub struct PRegSet {
    pub bits: [4]u64 = [0, 0, 0, 0];

    pub const WORD_BITS: usize = 64;
    pub const LEN: usize = 4;

    pub static fn empty(): PRegSet {
        return PRegSet { bits: [0, 0, 0, 0] };
    }

    pub static fn fromMachineEnv(env: *const MachineEnv): PRegSet {
        let res = PRegSet.empty();
        for (c of env.preferred_regs_by_class) {
            res.unionFrom(c);
        }
        for (c of env.non_preferred_regs_by_class) {
            res.unionFrom(c);
        }
        return res;
    }

    pub static fn fromSlice(regs: []const PReg): PRegSet {
        let res = PRegSet.empty();
        for (r of regs) {
            res.add(r);
        }
        return res;
    }

    static fn splitWord(reg: PReg): usize {
        return reg.index() >> 6;
    }

    static fn splitBit(reg: PReg): u6 {
        return @intCast(reg.index() & 63);
    }

    pub fn contains(reg: PReg): bool {
        const w = PRegSet.splitWord(reg);
        const b = PRegSet.splitBit(reg);
        return (_.bits[w] & (@as(u64, 1) << b)) != 0;
    }

    pub fn with(reg: PReg): PRegSet {
        let out = PRegSet { bits: _.bits };
        out.add(reg);
        return out;
    }

    pub fn add(*_, reg: PReg) {
        const w = PRegSet.splitWord(reg);
        const b = PRegSet.splitBit(reg);
        _.bits[w] |= (@as(u64, 1) << b);
    }

    pub fn remove(*_, reg: PReg) {
        const w = PRegSet.splitWord(reg);
        const b = PRegSet.splitBit(reg);
        _.bits[w] &= ~(@as(u64, 1) << b);
    }

    pub fn unionFrom(*_, other: PRegSet) {
        let i: usize = 0;
        while (i < PRegSet.LEN) : (i += 1) {
            _.bits[i] |= other.bits[i];
        }
    }

    pub fn intersectFrom(*_, other: PRegSet) {
        let i: usize = 0;
        while (i < PRegSet.LEN) : (i += 1) {
            _.bits[i] &= other.bits[i];
        }
    }

    pub fn bitAnd(other: PRegSet): PRegSet {
        let out = PRegSet { bits: _.bits };
        out.intersectFrom(other);
        return out;
    }

    pub fn bitOr(other: PRegSet): PRegSet {
        let out = PRegSet { bits: _.bits };
        out.unionFrom(other);
        return out;
    }

    pub fn invert(): PRegSet {
        let out = PRegSet.empty();
        let i: usize = 0;
        while (i < PRegSet.LEN) : (i += 1) {
            out.bits[i] = ~_.bits[i];
        }
        return out;
    }

    pub fn isEmpty(regclass: RegClass): bool {
        return _.bits[regclass.index()] == 0;
    }

    pub fn isAllEmpty(): bool {
        return (_.bits[0] | _.bits[1] | _.bits[2] | _.bits[3]) == 0;
    }

    pub fn len(): u32 {
        let total: u32 = 0;
        for (w of _.bits) {
            total += @popCount(w);
        }
        return total;
    }

    pub fn maxPreg(): PReg? {
        let i: usize = PRegSet.LEN;
        while (i > 0) {
            i -= 1;
            const w = _.bits[i];
            if (w != 0) {
                const lz: usize = @clz(w);
                const bit: usize = 63 - lz;
                return PReg.fromIndex(i * PRegSet.WORD_BITS + bit);
            }
        }
        return null;
    }

    pub fn addUpTo(*_, reg: PReg) {
        const w = PRegSet.splitWord(reg);
        const b = PRegSet.splitBit(reg);
        let i: usize = 0;
        while (i < w) : (i += 1) {
            _.bits[i] = ~@as(u64, 0);
        }
        _.bits[w] = (@as(u64, 1) << b) - 1;
    }

    pub fn eql(other: PRegSet): bool {
        return _.bits[0] == other.bits[0] and
            _.bits[1] == other.bits[1] and
            _.bits[2] == other.bits[2] and
            _.bits[3] == other.bits[3];
    }

    pub fn iter(): PRegSetIter {
        return PRegSetIter {
            bits: _.bits,
            cur: 0,
        };
    }
}

/// Iterator over physical registers present in a `PRegSet`.
pub struct PRegSetIter {
    pub bits: [4]u64 = [0, 0, 0, 0];
    pub cur: usize = 0;

    pub fn next(*_): PReg? {
        while (_.cur < PRegSet.LEN) {
            const w = _.bits[_.cur];
            if (w != 0) {
                const tz: u6 = @intCast(@ctz(w));
                _.bits[_.cur] &= ~(@as(u64, 1) << tz);
                const idx = @as(usize, tz) + _.cur * PRegSet.WORD_BITS;
                return PReg.fromIndex(idx);
            }
            _.cur += 1;
        }
        return null;
    }
}

/// A virtual register (SSA value): 30-bit virtual register number + 2-bit `RegClass`.
pub struct VReg {
    pub bits: u32 = VReg.INVALID_BITS;

    pub const MAX_BITS: usize = 30;
    pub const MAX: usize = (1 << 30) - 1;
    pub const INVALID_BITS: u32 = 0xffff_fffc;

    pub static fn new(virt_reg: usize, reg_class: RegClass): VReg {
        std.debug.assert(virt_reg <= VReg.MAX);
        const v: u32 = @intCast(virt_reg);
        const c: u32 = @intFromEnum(reg_class);
        return VReg {
            bits: (v << 2) | c,
        };
    }

    pub fn vreg(): usize {
        return @as(usize, _.bits >> 2);
    }

    pub fn regClass(): RegClass {
        return switch (_.bits & 0b11) {
            0 => RegClass.Int,
            1 => RegClass.Float,
            2 => RegClass.Vector,
            else => unreachable,
        };
    }

    pub static fn invalid(): VReg {
        return VReg.new(VReg.MAX, RegClass.Int);
    }

    pub fn isInvalid(): bool {
        return _.vreg() == VReg.MAX;
    }

    pub fn isValid(): bool {
        return _.vreg() != VReg.MAX;
    }

    pub fn rawBits(): usize {
        return @as(usize, _.bits);
    }

    pub static fn fromBits(raw: u32): VReg {
        return VReg { bits: raw };
    }

    pub fn eql(other: VReg): bool {
        return _.bits == other.bits;
    }

    pub fn lt(other: VReg): bool {
        return _.bits < other.bits;
    }

    pub fn order(other: VReg): std.math.Order {
        return std.math.order(_.bits, other.bits);
    }

    pub fn format(writer: anytype): !void {
        try writer.print("v{d}", .{ _.vreg() });
    }
}

/// A spillslot in the stack frame used to temporarily store a value.
pub struct SpillSlot {
    pub bits: u32 = SpillSlot.INVALID_BITS;

    pub const MAX: usize = (1 << 24) - 1;
    pub const INVALID_BITS: u32 = 0xffff_ffff;

    pub static fn new(slot: usize): SpillSlot {
        std.debug.assert(slot <= SpillSlot.MAX);
        return SpillSlot { bits: @intCast(slot) };
    }

    pub fn index(): usize {
        return @as(usize, _.bits & 0x00ff_ffff);
    }

    pub fn plus(offset: usize): SpillSlot {
        return SpillSlot.new(_.index() + offset);
    }

    pub static fn invalid(): SpillSlot {
        return SpillSlot { bits: SpillSlot.INVALID_BITS };
    }

    pub fn isInvalid(): bool {
        return _.bits == SpillSlot.INVALID_BITS;
    }

    pub fn isValid(): bool {
        return _.bits != SpillSlot.INVALID_BITS;
    }

    pub fn eql(other: SpillSlot): bool {
        return _.bits == other.bits;
    }

    pub fn lt(other: SpillSlot): bool {
        return _.bits < other.bits;
    }

    pub fn format(writer: anytype): !void {
        try writer.print("stack{d}", .{ _.index() });
    }
}

/// Constraint on where a vreg's value must be placed at a given `Operand`.
pub enum OperandConstraintTag: u8 {
    Any = 0,
    Reg = 1,
    Stack = 2,
    FixedReg = 3,
    Reuse = 4,
    Limit = 5,
}

/// Tagged union representing an operand's location constraint.
pub const OperandConstraint = union(OperandConstraintTag) {
    Any: void,
    Reg: void,
    Stack: void,
    FixedReg: PReg,
    Reuse: usize,
    Limit: usize,

    pub fn eql(other: OperandConstraint): bool {
        const tag_a = std.meta.activeTag(_);
        const tag_b = std.meta.activeTag(other);
        if (tag_a != tag_b) return false;
        return switch (_) {
            .Any, .Reg, .Stack => true,
            .FixedReg => |p| p.eql(other.FixedReg),
            .Reuse => |idx| idx == other.Reuse,
            .Limit => |lim| lim == other.Limit,
        };
    }
};

/// Whether an operand writes a vreg (`Def`) or reads a vreg (`Use`).
pub enum OperandKind: u8 {
    Def = 0,
    Use = 1,
}

/// Position within an instruction where an operand's read/write effect occurs.
pub enum OperandPos: u8 {
    Early = 0,
    Late = 1,
}

/// Bit-packed 64-bit encoding of an instruction operand.
///
/// Layout: `unused:21 constraint:7 kind:1 pos:1 class:2 vreg:32`
pub struct Operand {
    pub bits: u64 = 0;

    pub const VREG_BITS: usize = 32;
    pub const VREG_SHIFT: u6 = 0;
    pub const VREG_MASK: u64 = 0xffff_ffff;

    pub const CLASS_BITS: usize = 2;
    pub const CLASS_SHIFT: u6 = 32;
    pub const CLASS_MASK: u64 = 0b11;

    pub const POS_BITS: usize = 1;
    pub const POS_SHIFT: u6 = 34;
    pub const POS_MASK: u64 = 1;

    pub const KIND_BITS: usize = 1;
    pub const KIND_SHIFT: u6 = 35;
    pub const KIND_MASK: u64 = 1;

    pub const CONSTRAINT_BITS: usize = 7;
    pub const CONSTRAINT_SHIFT: u6 = 36;
    pub const CONSTRAINT_MASK: u64 = 0x7f;

    pub const TOTAL_BITS: u6 = 43;

    pub static fn new(
        vr: VReg,
        c: OperandConstraint,
        k: OperandKind,
        p: OperandPos,
    ): Operand {
        const constraint_field: u64 = switch (c) {
            .Any => 0,
            .Reg => 1,
            .Stack => 2,
            .FixedReg => |preg| blk: {
                std.debug.assert(preg.regClass() == vr.regClass());
                break :blk 0b1000000 | @as(u64, preg.hwEnc());
            },
            .Reuse => |which| blk: {
                std.debug.assert(which <= 0b11111);
                break :blk 0b0100000 | @as(u64, which);
            },
            .Limit => |max| blk: {
                std.debug.assert(std.math.isPowerOfTwo(max));
                std.debug.assert(max <= PReg.MAX + 1);
                const log2: u64 = @intCast(std.math.log2_int(usize, max));
                std.debug.assert(log2 <= 0b1111);
                break :blk 0b0010000 | log2;
            },
        };
        const class_field: u64 = @intFromEnum(vr.regClass());
        const pos_field: u64 = @intFromEnum(p);
        const kind_field: u64 = @intFromEnum(k);
        return Operand {
            bits: (@as(u64, vr.vreg()) << Operand.VREG_SHIFT) |
                (class_field << Operand.CLASS_SHIFT) |
                (pos_field << Operand.POS_SHIFT) |
                (kind_field << Operand.KIND_SHIFT) |
                (constraint_field << Operand.CONSTRAINT_SHIFT),
        };
    }

    pub static fn regUse(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Reg = VOID_UNIT }, OperandKind.Use, OperandPos.Early);
    }

    pub static fn regUseAtEnd(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Reg = VOID_UNIT }, OperandKind.Use, OperandPos.Late);
    }

    pub static fn regDef(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Reg = VOID_UNIT }, OperandKind.Def, OperandPos.Late);
    }

    pub static fn regDefAtStart(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Reg = VOID_UNIT }, OperandKind.Def, OperandPos.Early);
    }

    pub static fn regTemp(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Reg = VOID_UNIT }, OperandKind.Def, OperandPos.Early);
    }

    pub static fn regReuseDef(vr: VReg, idx: usize): Operand {
        return Operand.new(vr, OperandConstraint { .Reuse = idx }, OperandKind.Def, OperandPos.Late);
    }

    pub static fn regFixedUse(vr: VReg, preg: PReg): Operand {
        return Operand.new(vr, OperandConstraint { .FixedReg = preg }, OperandKind.Use, OperandPos.Early);
    }

    pub static fn regFixedDef(vr: VReg, preg: PReg): Operand {
        return Operand.new(vr, OperandConstraint { .FixedReg = preg }, OperandKind.Def, OperandPos.Late);
    }

    pub static fn regFixedUseAtEnd(vr: VReg, preg: PReg): Operand {
        return Operand.new(vr, OperandConstraint { .FixedReg = preg }, OperandKind.Use, OperandPos.Late);
    }

    pub static fn regFixedDefAtStart(vr: VReg, preg: PReg): Operand {
        return Operand.new(vr, OperandConstraint { .FixedReg = preg }, OperandKind.Def, OperandPos.Early);
    }

    pub static fn anyUse(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Any = VOID_UNIT }, OperandKind.Use, OperandPos.Early);
    }

    pub static fn anyDef(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Any = VOID_UNIT }, OperandKind.Def, OperandPos.Late);
    }

    pub static fn stackUse(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Stack = VOID_UNIT }, OperandKind.Use, OperandPos.Early);
    }

    pub static fn stackDef(vr: VReg): Operand {
        return Operand.new(vr, OperandConstraint { .Stack = VOID_UNIT }, OperandKind.Def, OperandPos.Late);
    }

    pub static fn fixedNonallocatable(preg: PReg): Operand {
        return Operand.new(
            VReg.new(VReg.MAX, preg.regClass()),
            OperandConstraint { .FixedReg = preg },
            OperandKind.Use,
            OperandPos.Early,
        );
    }

    pub fn vreg(): VReg {
        const vreg_idx: usize = @intCast((_.bits >> Operand.VREG_SHIFT) & Operand.VREG_MASK);
        return VReg.new(vreg_idx, _.regClass());
    }

    pub fn regClass(): RegClass {
        const cls = (_.bits >> Operand.CLASS_SHIFT) & Operand.CLASS_MASK;
        return switch (cls) {
            0 => RegClass.Int,
            1 => RegClass.Float,
            2 => RegClass.Vector,
            else => unreachable,
        };
    }

    pub fn kind(): OperandKind {
        const k = (_.bits >> Operand.KIND_SHIFT) & Operand.KIND_MASK;
        return switch (k) {
            0 => OperandKind.Def,
            1 => OperandKind.Use,
            else => unreachable,
        };
    }

    pub fn pos(): OperandPos {
        const p = (_.bits >> Operand.POS_SHIFT) & Operand.POS_MASK;
        return switch (p) {
            0 => OperandPos.Early,
            1 => OperandPos.Late,
            else => unreachable,
        };
    }

    pub fn constraint(): OperandConstraint {
        const cf: usize = @intCast((_.bits >> Operand.CONSTRAINT_SHIFT) & Operand.CONSTRAINT_MASK);
        if ((cf & 0b1000000) != 0) {
            return OperandConstraint { .FixedReg = PReg.new(cf & 0b0111111, _.regClass()) };
        }
        if ((cf & 0b0100000) != 0) {
            return OperandConstraint { .Reuse = cf & 0b0011111 };
        }
        if ((cf & 0b0010000) != 0) {
            const shift: u6 = @intCast(cf & 0b0001111);
            return OperandConstraint { .Limit = @as(usize, 1) << shift };
        }
        return switch (cf) {
            0 => OperandConstraint { .Any = VOID_UNIT },
            1 => OperandConstraint { .Reg = VOID_UNIT },
            2 => OperandConstraint { .Stack = VOID_UNIT },
            else => unreachable,
        };
    }

    pub fn asFixedNonallocatable(): PReg? {
        switch (_.constraint()) {
            .FixedReg => |preg| {
                if (_.vreg().vreg() == VReg.MAX) {
                    return preg;
                }
                return null;
            },
            else => return null,
        }
    }

    pub fn rawBits(): u64 {
        return _.bits;
    }

    pub static fn fromBits(raw: u64): Operand {
        std.debug.assert((raw >> Operand.TOTAL_BITS) == 0);
        return Operand { bits: raw };
    }

    pub fn eql(other: Operand): bool {
        return _.bits == other.bits;
    }
}

/// Kind of an `Allocation`: `None`, `Reg`, or `Stack`.
pub enum AllocationKind: u8 {
    None = 0,
    Reg = 1,
    Stack = 2,
}

/// Bit-packed 32-bit allocation result for an `Operand`.
/// Layout: `kind:3 unused:1 index:28`
pub struct Allocation {
    pub bits: u32 = 0;

    pub static fn new(k: AllocationKind, idx: usize): Allocation {
        std.debug.assert(idx < (@as(usize, 1) << 28));
        const kv: u32 = @intFromEnum(k);
        return Allocation {
            bits: (kv << 29) | @as(u32, @intCast(idx)),
        };
    }

    pub static fn none(): Allocation {
        return Allocation.new(AllocationKind.None, 0);
    }

    pub static fn reg(preg: PReg): Allocation {
        return Allocation.new(AllocationKind.Reg, preg.index());
    }

    pub static fn stack(slot: SpillSlot): Allocation {
        return Allocation.new(AllocationKind.Stack, @as(usize, slot.bits));
    }

    pub fn kind(): AllocationKind {
        return switch ((_.bits >> 29) & 7) {
            0 => AllocationKind.None,
            1 => AllocationKind.Reg,
            2 => AllocationKind.Stack,
            else => unreachable,
        };
    }

    pub fn isNone(): bool {
        return _.kind() == AllocationKind.None;
    }

    pub fn isSome(): bool {
        return _.kind() != AllocationKind.None;
    }

    pub fn isReg(): bool {
        return _.kind() == AllocationKind.Reg;
    }

    pub fn isStack(): bool {
        return _.kind() == AllocationKind.Stack;
    }

    pub fn index(): usize {
        return @as(usize, _.bits & ((@as(u32, 1) << 28) - 1));
    }

    pub fn asReg(): PReg? {
        if (_.kind() == AllocationKind.Reg) {
            return PReg.fromIndex(_.index());
        }
        return null;
    }

    pub fn asStack(): SpillSlot? {
        if (_.kind() == AllocationKind.Stack) {
            return SpillSlot { bits: @intCast(_.index()) };
        }
        return null;
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub static fn fromBits(raw: u32): Allocation {
        return Allocation { bits: raw };
    }

    pub fn eql(other: Allocation): bool {
        return _.bits == other.bits;
    }

    pub fn lt(other: Allocation): bool {
        return _.bits < other.bits;
    }

    pub fn order(other: Allocation): std.math.Order {
        return std.math.order(_.bits, other.bits);
    }
}

/// Position before or after an instruction where an edit can be inserted.
pub enum InstPosition: u8 {
    Before = 0,
    After = 1,
}

/// Program point: a point `Before` or `After` a given `Inst`.
pub struct ProgPoint {
    pub bits: u32 = ProgPoint.INVALID_BITS;

    pub const INVALID_BITS: u32 = INVALID_INDEX_U32 << 1;

    pub static fn new(i: Inst, p: InstPosition): ProgPoint {
        const pv: u32 = @intFromEnum(p);
        return ProgPoint {
            bits: (i.raw << 1) | pv,
        };
    }

    pub static fn before(i: Inst): ProgPoint {
        return ProgPoint.new(i, InstPosition.Before);
    }

    pub static fn after(i: Inst): ProgPoint {
        return ProgPoint.new(i, InstPosition.After);
    }

    pub fn inst(): Inst {
        const signed: i32 = @bitCast(_.bits);
        const shifted: i32 = signed >> 1;
        return Inst.fromRaw(@bitCast(shifted));
    }

    pub fn pos(): InstPosition {
        return switch (_.bits & 1) {
            0 => InstPosition.Before,
            1 => InstPosition.After,
            else => unreachable,
        };
    }

    pub fn next(): ProgPoint {
        return ProgPoint { bits: _.bits + 1 };
    }

    pub fn prev(): ProgPoint {
        return ProgPoint { bits: _.bits - 1 };
    }

    pub fn toIndex(): u32 {
        return _.bits;
    }

    pub static fn fromIndex(idx: u32): ProgPoint {
        return ProgPoint { bits: idx };
    }

    pub static fn invalid(): ProgPoint {
        return ProgPoint.before(Inst.invalid());
    }

    pub fn eql(other: ProgPoint): bool {
        return _.bits == other.bits;
    }

    pub fn lt(other: ProgPoint): bool {
        return _.bits < other.bits;
    }

    pub fn le(other: ProgPoint): bool {
        return _.bits <= other.bits;
    }

    pub fn gt(other: ProgPoint): bool {
        return _.bits > other.bits;
    }

    pub fn ge(other: ProgPoint): bool {
        return _.bits >= other.bits;
    }

    pub fn order(other: ProgPoint): std.math.Order {
        return std.math.order(_.bits, other.bits);
    }
}

/// An edit inserted into the program to move data between allocations.
pub struct Edit {
    pub src: Allocation = Allocation.none();
    pub dst: Allocation = Allocation.none();

    pub static fn move(src: Allocation, dst: Allocation): Edit {
        return Edit { src: src, dst: dst };
    }

    pub fn eql(other: Edit): bool {
        return _.src.eql(other.src) and _.dst.eql(other.dst);
    }
}

/// A `(ProgPoint, Edit)` pair stored in `Output.edits`.
pub struct ProgPointEdit {
    pub pos: ProgPoint = ProgPoint.invalid();
    pub edit: Edit = Edit {};
}

/// Wrapper around either an original `Inst` or an inserted `Edit`.
pub enum InstOrEditTag: u8 {
    Inst = 0,
    Edit = 1,
}

pub const InstOrEdit = union(InstOrEditTag) {
    Inst: Inst,
    Edit: Edit,
};

/// Iterator over instructions and inserted edits within a basic block.
pub struct OutputIter {
    pub edits: []const ProgPointEdit = &.{};
    pub edit_idx: usize = 0;
    pub inst_range: InstRange = InstRange.empty();

    pub fn next(*_): InstOrEdit? {
        if (_.inst_range.len() == 0) {
            return null;
        }
        const next_inst = _.inst_range.first();
        if (_.edit_idx < _.edits.len) {
            const pe = _.edits[_.edit_idx];
            if (pe.pos.le(ProgPoint.before(next_inst))) {
                _.edit_idx += 1;
                return InstOrEdit { .Edit = pe.edit };
            }
        }
        _.inst_range = _.inst_range.rest();
        return InstOrEdit { .Inst = next_inst };
    }
}

/// Debug value label input tuple: `(vreg, start_inst, end_inst, label)`.
pub struct DebugValueLabel {
    pub vreg: VReg = VReg.invalid();
    pub start: Inst = Inst.invalid();
    pub end: Inst = Inst.invalid();
    pub label: u32 = 0;
}

/// Debug value location output tuple: `(label, start_pp, end_pp, alloc)`.
pub struct DebugLocation {
    pub label: u32 = 0;
    pub start: ProgPoint = ProgPoint.invalid();
    pub end: ProgPoint = ProgPoint.invalid();
    pub alloc: Allocation = Allocation.none();
}

/// Machine environment describing allocatable registers, scratch registers, and fixed stack slots.
pub struct MachineEnv {
    pub preferred_regs_by_class: [3]PRegSet = [PRegSet.empty(), PRegSet.empty(), PRegSet.empty()];
    pub non_preferred_regs_by_class: [3]PRegSet = [PRegSet.empty(), PRegSet.empty(), PRegSet.empty()];
    pub scratch_by_class: [3]PReg? = [null, null, null];
    pub fixed_stack_slots: ManagedVec<PReg> = ManagedVec<PReg>.init(std.heap.page_allocator);

    pub static fn empty(): MachineEnv {
        return MachineEnv {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fixed_stack_slots.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !MachineEnv {
        let out = MachineEnv {
            preferred_regs_by_class: _.preferred_regs_by_class,
            non_preferred_regs_by_class: _.non_preferred_regs_by_class,
            scratch_by_class: _.scratch_by_class,
            fixed_stack_slots: ManagedVec<PReg>.init(alloc),
        };
        try out.fixed_stack_slots.appendSlice(_.fixed_stack_slots.items);
        return out;
    }

    pub fn isFixedStackSlot(preg: PReg): bool {
        for (slot of _.fixed_stack_slots.items) {
            if (slot.eql(preg)) {
                return true;
            }
        }
        return false;
    }
}

/// Internal statistics collected during Ion allocation.
pub struct IonStats {
    pub livein_blocks: usize = 0;
    pub livein_iterations: usize = 0;
    pub initial_liverange_count: usize = 0;
    pub merged_bundle_count: usize = 0;
    pub process_bundle_count: usize = 0;
    pub process_bundle_reg_probes: usize = 0;
    pub process_bundle_reg_success: usize = 0;
    pub evict_bundle_event: usize = 0;
    pub evict_bundle_count: usize = 0;
    pub splits: usize = 0;
    pub splits_clobbers: usize = 0;
    pub splits_hot_cold: usize = 0;
    pub splits_conflicts: usize = 0;
    pub splits_all: usize = 0;
    pub final_liverange_count: usize = 0;
    pub spill_bundle_count: usize = 0;
    pub spill_bundle_reg_probes: usize = 0;
    pub spill_bundle_reg_success: usize = 0;
    pub blockparam_ins_count: usize = 0;
    pub blockparam_outs_count: usize = 0;
    pub halfmoves_count: usize = 0;
    pub edits_count: usize = 0;
}

/// Output of the register allocator.
pub struct Output {
    pub num_spillslots: usize = 0;
    pub edits: ManagedVec<ProgPointEdit> = ManagedVec<ProgPointEdit>.init(std.heap.page_allocator);
    pub allocs: ManagedVec<Allocation> = ManagedVec<Allocation>.init(std.heap.page_allocator);
    pub inst_alloc_offsets: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator);
    pub debug_locations: ManagedVec<DebugLocation> = ManagedVec<DebugLocation>.init(std.heap.page_allocator);
    pub stats: IonStats = IonStats {};

    pub static fn empty(): Output {
        return Output {};
    }

    pub fn clear(*_) {
        _.num_spillslots = 0;
        _.edits.clearRetainingCapacity();
        _.allocs.clearRetainingCapacity();
        _.inst_alloc_offsets.clearRetainingCapacity();
        _.debug_locations.clearRetainingCapacity();
        _.stats = IonStats {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.edits.deinit();
        _.allocs.deinit();
        _.inst_alloc_offsets.deinit();
        _.debug_locations.deinit();
    }

    /// Return the slice of allocations assigned to `inst`.
    pub fn instAllocs(inst: Inst): []const Allocation {
        const idx = inst.index();
        const start: usize = @as(usize, _.inst_alloc_offsets.items[idx]);
        const end: usize = if (idx + 1 == _.inst_alloc_offsets.items.len)
            _.allocs.items.len
        else
            @as(usize, _.inst_alloc_offsets.items[idx + 1]);
        return _.allocs.items[start..end];
    }

    /// Return an iterator over instructions and inserted edits in `block`.
    pub fn blockInstsAndEdits(func: Function, block: Block): OutputIter {
        const inst_range = func.blockInsns(block);
        if (inst_range.len() == 0) {
            return OutputIter {
                edits: _.edits.items,
                edit_idx: _.edits.items.len,
                inst_range: inst_range,
            };
        }
        const first_pp = ProgPoint.before(inst_range.first());
        let lo: usize = 0;
        let hi: usize = _.edits.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.edits.items[mid].pos.lt(first_pp)) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return OutputIter {
            edits: _.edits.items,
            edit_idx: lo,
            inst_range: inst_range,
        };
    }
}

/// Discriminant for `RegAllocError`.
pub enum RegAllocErrorKind: u8 {
    None = 0,
    CritEdge = 1,
    SSA = 2,
    BB = 3,
    Branch = 4,
    EntryLivein = 5,
    DisallowedBranchArg = 6,
    TooManyLiveRegs = 7,
    TooManyOperands = 8,
    OutOfMemory = 9,
}

/// Detailed error preventing register allocation.
pub struct RegAllocError {
    pub kind: RegAllocErrorKind = RegAllocErrorKind.None;
    pub block_a: Block = Block.invalid();
    pub block_b: Block = Block.invalid();
    pub vreg: VReg = VReg.invalid();
    pub inst: Inst = Inst.invalid();

    pub static fn ok(): RegAllocError {
        return RegAllocError { kind: RegAllocErrorKind.None };
    }

    pub fn isOk(): bool {
        return _.kind == RegAllocErrorKind.None;
    }

    pub static fn critEdge(pred: Block, succ: Block): RegAllocError {
        return RegAllocError {
            kind: RegAllocErrorKind.CritEdge,
            block_a: pred,
            block_b: succ,
        };
    }

    pub static fn ssa(vreg: VReg, inst: Inst): RegAllocError {
        return RegAllocError {
            kind: RegAllocErrorKind.SSA,
            vreg: vreg,
            inst: inst,
        };
    }

    pub static fn bb(block: Block): RegAllocError {
        return RegAllocError {
            kind: RegAllocErrorKind.BB,
            block_a: block,
        };
    }

    pub static fn branch(inst: Inst): RegAllocError {
        return RegAllocError {
            kind: RegAllocErrorKind.Branch,
            inst: inst,
        };
    }

    pub static fn entryLivein(): RegAllocError {
        return RegAllocError { kind: RegAllocErrorKind.EntryLivein };
    }

    pub static fn disallowedBranchArg(inst: Inst): RegAllocError {
        return RegAllocError {
            kind: RegAllocErrorKind.DisallowedBranchArg,
            inst: inst,
        };
    }

    pub static fn tooManyLiveRegs(): RegAllocError {
        return RegAllocError { kind: RegAllocErrorKind.TooManyLiveRegs };
    }

    pub static fn tooManyOperands(): RegAllocError {
        return RegAllocError { kind: RegAllocErrorKind.TooManyOperands };
    }

    pub static fn outOfMemory(): RegAllocError {
        return RegAllocError { kind: RegAllocErrorKind.OutOfMemory };
    }
}

/// Result of running register allocation.
pub struct RegAllocResult {
    pub output: Output = Output.empty(),
    pub err: RegAllocError = RegAllocError.ok(),

    pub static fn ok(output: Output): RegAllocResult {
        return RegAllocResult { output: output, err: RegAllocError.ok() };
    }

    pub static fn fail(err: RegAllocError): RegAllocResult {
        return RegAllocResult { output: Output.empty(), err: err };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.output.deinit(alloc);
    }
}

/// Register allocation algorithm selector.
pub enum Algorithm: u8 {
    Ion = 0,
    Fastalloc = 1,
}

/// Options controlling register allocation.
pub struct RegallocOptions {
    pub verbose_log: bool = false;
    pub validate_ssa: bool = false;
    pub algorithm: Algorithm = Algorithm.Ion;

    pub static fn default(): RegallocOptions {
        return RegallocOptions {};
    }

    pub static fn ion(): RegallocOptions {
        return RegallocOptions { algorithm: Algorithm.Ion };
    }

    pub static fn fastalloc(): RegallocOptions {
        return RegallocOptions { algorithm: Algorithm.Fastalloc };
    }
}

/// Virtual table for client-defined `Function` implementations.
pub struct FunctionVTable {
    pub num_insts: *const fn (ctx: *const anyopaque) usize;
    pub num_blocks: *const fn (ctx: *const anyopaque) usize;
    pub entry_block: *const fn (ctx: *const anyopaque) Block;
    pub block_insns: *const fn (ctx: *const anyopaque, block: Block) InstRange;
    pub block_succs: *const fn (ctx: *const anyopaque, block: Block) []const Block;
    pub block_preds: *const fn (ctx: *const anyopaque, block: Block) []const Block;
    pub block_params: *const fn (ctx: *const anyopaque, block: Block) []const VReg;
    pub is_ret: *const fn (ctx: *const anyopaque, insn: Inst) bool;
    pub is_branch: *const fn (ctx: *const anyopaque, insn: Inst) bool;
    pub branch_blockparams: *const fn (ctx: *const anyopaque, block: Block, insn: Inst, succ_idx: usize) []const VReg;
    pub inst_operands: *const fn (ctx: *const anyopaque, insn: Inst) []const Operand;
    pub inst_clobbers: *const fn (ctx: *const anyopaque, insn: Inst) PRegSet;
    pub num_vregs: *const fn (ctx: *const anyopaque) usize;
    pub debug_value_labels: *const fn (ctx: *const anyopaque) []const DebugValueLabel;
    pub spillslot_size: *const fn (ctx: *const anyopaque, regclass: RegClass) usize;
    pub multi_spillslot_named_by_last_slot: *const fn (ctx: *const anyopaque) bool;
    pub allow_multiple_vreg_defs: *const fn (ctx: *const anyopaque) bool;
    pub is_block_cold: *const fn (ctx: *const anyopaque, block: Block) bool;
}

/// Type-erased `Function` interface passed to `run`, `validateSsa`, `CFGInfo`, and `Checker`.
pub struct Function {
    pub ctx: *const anyopaque;
    pub vtable: *const FunctionVTable;

    pub fn numInsts(): usize {
        return _.vtable.num_insts(_.ctx);
    }

    pub fn numBlocks(): usize {
        return _.vtable.num_blocks(_.ctx);
    }

    pub fn entryBlock(): Block {
        return _.vtable.entry_block(_.ctx);
    }

    pub fn blockInsns(block: Block): InstRange {
        return _.vtable.block_insns(_.ctx, block);
    }

    pub fn blockSuccs(block: Block): []const Block {
        return _.vtable.block_succs(_.ctx, block);
    }

    pub fn blockPreds(block: Block): []const Block {
        return _.vtable.block_preds(_.ctx, block);
    }

    pub fn blockParams(block: Block): []const VReg {
        return _.vtable.block_params(_.ctx, block);
    }

    pub fn isRet(insn: Inst): bool {
        return _.vtable.is_ret(_.ctx, insn);
    }

    pub fn isBranch(insn: Inst): bool {
        return _.vtable.is_branch(_.ctx, insn);
    }

    pub fn branchBlockparams(block: Block, insn: Inst, succ_idx: usize): []const VReg {
        return _.vtable.branch_blockparams(_.ctx, block, insn, succ_idx);
    }

    pub fn instOperands(insn: Inst): []const Operand {
        return _.vtable.inst_operands(_.ctx, insn);
    }

    pub fn instClobbers(insn: Inst): PRegSet {
        return _.vtable.inst_clobbers(_.ctx, insn);
    }

    pub fn numVregs(): usize {
        return _.vtable.num_vregs(_.ctx);
    }

    pub fn debugValueLabels(): []const DebugValueLabel {
        return _.vtable.debug_value_labels(_.ctx);
    }

    pub fn spillslotSize(regclass: RegClass): usize {
        return _.vtable.spillslot_size(_.ctx, regclass);
    }

    pub fn multiSpillslotNamedByLastSlot(): bool {
        return _.vtable.multi_spillslot_named_by_last_slot(_.ctx);
    }

    pub fn allowMultipleVregDefs(): bool {
        return _.vtable.allow_multiple_vreg_defs(_.ctx);
    }

    pub fn isBlockCold(block: Block): bool {
        return _.vtable.is_block_cold(_.ctx, block);
    }
}
