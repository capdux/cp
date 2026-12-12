// Self-contained Cranelift IR core types for `cranelift-frontend`.
//
// Provides entity handles, types, opcodes, instruction data, data-flow graph,
// control-flow layout, function container, cursor, and DFS post-order traversal.

const std = @import("std");
import {
    EntityType,
    EntityList,
    EntitySet,
    ListPool,
    PackedOption,
    PrimaryMap,
    SecondaryMap,
} from "cranelift-entity";

// ---------------------------------------------------------------------------
// Entity Handles
// ---------------------------------------------------------------------------

pub const Block = EntityType("block", 1);
pub const Value = EntityType("v", 2);
pub const Inst = EntityType("inst", 3);
pub const JumpTable = EntityType("jt", 4);
pub const ExceptionTable = EntityType("et", 5);
pub const StackSlot = EntityType("ss", 6);
pub const DynamicStackSlot = EntityType("dss", 7);
pub const SigRef = EntityType("sig", 8);
pub const FuncRef = EntityType("fn", 9);
pub const GlobalValue = EntityType("gv", 10);
pub const Constant = EntityType("const", 11);
pub const AliasRegion = EntityType("ar", 12);
pub const ValueLabel = EntityType("vl", 13);
pub const BlockCall = EntityType("bc", 14);

// ---------------------------------------------------------------------------
// IR Types
// ---------------------------------------------------------------------------

pub enum TypeKind: u8 { Invalid = 0, Int = 1, Float = 2 }

pub struct TypeBounds { pub min: i128, pub max: u128 }

pub struct Type {
    pub kind: TypeKind,
    pub lane_bits: u16,
    pub lane_count: u16,

    pub static fn init(kind: TypeKind, lane_bits: u16, lane_count: u16): Type {
        return Type { kind: kind, lane_bits: lane_bits, lane_count: lane_count };
    }

    pub static fn int(total_bits: u16): Type? {
        return switch (total_bits) {
            8 => I8,
            16 => I16,
            32 => I32,
            64 => I64,
            128 => I128,
            else => null,
        };
    }

    pub static fn intWithByteSize(byte_size: u16): Type? {
        return switch (byte_size) {
            1 => I8,
            2 => I16,
            4 => I32,
            8 => I64,
            16 => I128,
            else => null,
        };
    }

    pub fn eql(other: Type): bool {
        return _.kind == other.kind and _.lane_bits == other.lane_bits and _.lane_count == other.lane_count;
    }
    pub fn isInvalid(): bool { return _.kind == TypeKind.Invalid; }
    pub fn isInt(): bool { return _.kind == TypeKind.Int and _.lane_count == 1; }
    pub fn isFloat(): bool { return _.kind == TypeKind.Float and _.lane_count == 1; }
    pub fn isVector(): bool { return _.lane_count > 1; }
    pub fn laneType(): Type { return Type { kind: _.kind, lane_bits: _.lane_bits, lane_count: 1 }; }
    pub fn bits(): u32 { return @as(u32, _.lane_bits) * @as(u32, _.lane_count); }
    pub fn bytes(): u32 { return (_.bits() + 7) / 8; }

    pub fn bounds(signed: bool): TypeBounds {
        const b = _.bits();
        if (signed) {
            return switch (b) {
                8 => TypeBounds { min: -128, max: 127 },
                16 => TypeBounds { min: -32768, max: 32767 },
                32 => TypeBounds { min: -2147483648, max: 2147483647 },
                64 => TypeBounds { min: -9223372036854775808, max: 9223372036854775807 },
                else => TypeBounds { min: std.math.minInt(i128), max: @as(u128, std.math.maxInt(i128)) },
            };
        }
        return switch (b) {
            8 => TypeBounds { min: 0, max: 0xFF },
            16 => TypeBounds { min: 0, max: 0xFFFF },
            32 => TypeBounds { min: 0, max: 0xFFFFFFFF },
            64 => TypeBounds { min: 0, max: 0xFFFFFFFFFFFFFFFF },
            else => TypeBounds { min: 0, max: std.math.maxInt(u128) },
        };
    }

    pub fn name(): []const u8 {
        if (_.eql(I8)) { return "i8"; }
        if (_.eql(I16)) { return "i16"; }
        if (_.eql(I32)) { return "i32"; }
        if (_.eql(I64)) { return "i64"; }
        if (_.eql(I128)) { return "i128"; }
        if (_.eql(F16)) { return "f16"; }
        if (_.eql(F32)) { return "f32"; }
        if (_.eql(F64)) { return "f64"; }
        if (_.eql(F128)) { return "f128"; }
        if (_.eql(I8X16)) { return "i8x16"; }
        if (_.eql(I16X8)) { return "i16x8"; }
        if (_.eql(I32X4)) { return "i32x4"; }
        if (_.eql(I64X2)) { return "i64x2"; }
        if (_.eql(F32X4)) { return "f32x4"; }
        if (_.eql(F64X2)) { return "f64x2"; }
        return "invalid";
    }
}

pub const INVALID = Type { kind: TypeKind.Invalid, lane_bits: 0, lane_count: 0 };
pub const I8 = Type { kind: TypeKind.Int, lane_bits: 8, lane_count: 1 };
pub const I16 = Type { kind: TypeKind.Int, lane_bits: 16, lane_count: 1 };
pub const I32 = Type { kind: TypeKind.Int, lane_bits: 32, lane_count: 1 };
pub const I64 = Type { kind: TypeKind.Int, lane_bits: 64, lane_count: 1 };
pub const I128 = Type { kind: TypeKind.Int, lane_bits: 128, lane_count: 1 };
pub const F16 = Type { kind: TypeKind.Float, lane_bits: 16, lane_count: 1 };
pub const F32 = Type { kind: TypeKind.Float, lane_bits: 32, lane_count: 1 };
pub const F64 = Type { kind: TypeKind.Float, lane_bits: 64, lane_count: 1 };
pub const F128 = Type { kind: TypeKind.Float, lane_bits: 128, lane_count: 1 };
pub const I8X16 = Type { kind: TypeKind.Int, lane_bits: 8, lane_count: 16 };
pub const I16X8 = Type { kind: TypeKind.Int, lane_bits: 16, lane_count: 8 };
pub const I32X4 = Type { kind: TypeKind.Int, lane_bits: 32, lane_count: 4 };
pub const I64X2 = Type { kind: TypeKind.Int, lane_bits: 64, lane_count: 2 };
pub const F32X4 = Type { kind: TypeKind.Float, lane_bits: 32, lane_count: 4 };
pub const F64X2 = Type { kind: TypeKind.Float, lane_bits: 64, lane_count: 2 };

// ---------------------------------------------------------------------------
// Condition Codes, Opcodes, Calling Conventions & Target Config
// ---------------------------------------------------------------------------

pub enum IntCC: u8 {
    Equal = 0,
    NotEqual = 1,
    SignedLessThan = 2,
    SignedGreaterThanOrEqual = 3,
    SignedGreaterThan = 4,
    SignedLessThanOrEqual = 5,
    UnsignedLessThan = 6,
    UnsignedGreaterThanOrEqual = 7,
    UnsignedGreaterThan = 8,
    UnsignedLessThanOrEqual = 9,
}

pub enum Opcode: u8 {
    Jump = 0, Brif = 1, BrTable = 2, Return = 3, Trap = 4,
    Call = 5, CallIndirect = 6, TryCall = 7, TryCallIndirect = 8,
    Iconst = 9, F16const = 10, F32const = 11, F64const = 12, F128const = 13,
    Vconst = 14, Splat = 15, Iadd = 16, Isub = 17, Imul = 18, IaddImm = 19,
    Icmp = 20, IcmpImm = 21, Iconcat = 22, Uextend = 23, Sextend = 24,
    Ireduce = 25, Load = 26, Store = 27, StackAddr = 28, StackLoad = 29,
    StackStore = 30, Nop = 31,

    pub fn isBranch(): bool {
        return _ == Opcode.Jump or _ == Opcode.Brif or _ == Opcode.BrTable or _ == Opcode.TryCall or _ == Opcode.TryCallIndirect;
    }
    pub fn isTerminator(): bool { return _.isBranch() or _ == Opcode.Return or _ == Opcode.Trap; }
    pub fn isSafepoint(): bool {
        return _ == Opcode.Call or _ == Opcode.CallIndirect or _ == Opcode.TryCall or _ == Opcode.TryCallIndirect;
    }
    pub fn isCall(): bool { return _.isSafepoint(); }

    pub fn name(): []const u8 {
        return switch (_) {
            Opcode.Jump => "jump", Opcode.Brif => "brif", Opcode.BrTable => "br_table",
            Opcode.Return => "return", Opcode.Trap => "trap", Opcode.Call => "call",
            Opcode.CallIndirect => "call_indirect", Opcode.TryCall => "try_call",
            Opcode.TryCallIndirect => "try_call_indirect", Opcode.Iconst => "iconst",
            Opcode.F16const => "f16const", Opcode.F32const => "f32const",
            Opcode.F64const => "f64const", Opcode.F128const => "f128const",
            Opcode.Vconst => "vconst", Opcode.Splat => "splat", Opcode.Iadd => "iadd",
            Opcode.Isub => "isub", Opcode.Imul => "imul", Opcode.IaddImm => "iadd_imm",
            Opcode.Icmp => "icmp", Opcode.IcmpImm => "icmp_imm", Opcode.Iconcat => "iconcat",
            Opcode.Uextend => "uextend", Opcode.Sextend => "sextend", Opcode.Ireduce => "ireduce",
            Opcode.Load => "load", Opcode.Store => "store", Opcode.StackAddr => "stack_addr",
            Opcode.StackLoad => "stack_load", Opcode.StackStore => "stack_store", Opcode.Nop => "nop",
        };
    }
}

pub struct SourceLoc {
    pub bits: u32,
    pub static fn defaultValue(): SourceLoc { return SourceLoc { bits: std.math.maxInt(u32) }; }
    pub static fn new(raw: u32): SourceLoc { return SourceLoc { bits: raw }; }
    pub fn isDefault(): bool { return _.bits == std.math.maxInt(u32); }
    pub fn eql(other: SourceLoc): bool { return _.bits == other.bits; }
}

pub struct RelSourceLoc {
    pub offset: u32,
    pub static fn fromBaseOffset(base: SourceLoc, loc: SourceLoc): RelSourceLoc {
        if (loc.isDefault() or base.isDefault()) {
            return RelSourceLoc { offset: std.math.maxInt(u32) };
        }
        return RelSourceLoc { offset: loc.bits -% base.bits };
    }
}

pub enum CallConv: u8 { Fast = 0, SystemV = 1, WindowsFastcall = 2, AppleAarch64 = 3, Tail = 4 }
pub enum PointerWidth: u8 { U16 = 2, U32 = 4, U64 = 8 }

pub struct TargetFrontendConfig {
    pub default_call_conv: CallConv,
    pub pointer_width: PointerWidth,
    pub page_size_align_log2: u8,

    pub static fn init(call_conv: CallConv, width: PointerWidth, page_log2: u8): TargetFrontendConfig {
        return TargetFrontendConfig { default_call_conv: call_conv, pointer_width: width, page_size_align_log2: page_log2 };
    }
    pub static fn defaultX86_64(): TargetFrontendConfig {
        return TargetFrontendConfig { default_call_conv: CallConv.SystemV, pointer_width: PointerWidth.U64, page_size_align_log2: 12 };
    }
    pub fn pointerType(): Type {
        return switch (_.pointer_width) { PointerWidth.U16 => I16, PointerWidth.U32 => I32, PointerWidth.U64 => I64 };
    }
    pub fn pointerBits(): u8 { return @as(u8, @intFromEnum(_.pointer_width)) * 8; }
    pub fn pointerBytes(): u8 { return @intFromEnum(_.pointer_width); }
}

// ---------------------------------------------------------------------------
// Signatures, Functions, Stack Slots, MemFlags, Alias Regions, Debug Labels
// ---------------------------------------------------------------------------

pub struct AbiParam {
    pub value_type: Type,
    pub static fn new(ty: Type): AbiParam { return AbiParam { value_type: ty }; }
}

pub struct Signature {
    pub params: std.ArrayListUnmanaged(AbiParam),
    pub returns: std.ArrayListUnmanaged(AbiParam),
    pub call_conv: CallConv,
    pub allocator: std.mem.Allocator,

    pub static fn init(call_conv: CallConv, allocator: std.mem.Allocator): Signature {
        return Signature {
            params: std.ArrayListUnmanaged(AbiParam).empty,
            returns: std.ArrayListUnmanaged(AbiParam).empty,
            call_conv: call_conv,
            allocator: allocator,
        };
    }
    pub static fn new(call_conv: CallConv): Signature { return Signature.init(call_conv, std.heap.page_allocator); }
    pub fn deinit(*_) { _.params.deinit(_.allocator); _.returns.deinit(_.allocator); }
    pub fn pushParam(*_, param: AbiParam): !void { try _.params.append(_.allocator, param); }
    pub fn pushReturn(*_, ret: AbiParam): !void { try _.returns.append(_.allocator, ret); }
}

pub enum LibCall: u8 { Memcpy = 0, Memset = 1, Memmove = 2, Memcmp = 3 }
pub enum ExternalNameTag: u8 { User = 0, LibCall = 1, TestCase = 2 }

pub struct ExternalName {
    pub tag: ExternalNameTag,
    pub user_ns: u32,
    pub user_idx: u32,
    pub libcall: LibCall,
    pub testcase: []const u8,

    pub static fn user(ns: u32, idx: u32): ExternalName {
        return ExternalName { tag: ExternalNameTag.User, user_ns: ns, user_idx: idx, libcall: LibCall.Memcpy, testcase: "" };
    }
    pub static fn fromLibCall(lc: LibCall): ExternalName {
        return ExternalName { tag: ExternalNameTag.LibCall, user_ns: 0, user_idx: 0, libcall: lc, testcase: "" };
    }
    pub static fn fromTestCase(name: []const u8): ExternalName {
        return ExternalName { tag: ExternalNameTag.TestCase, user_ns: 0, user_idx: 0, libcall: LibCall.Memcpy, testcase: name };
    }
}

pub struct ExtFuncData {
    pub name: ExternalName,
    pub signature: SigRef,
    pub colocated: bool,
    pub patchable: bool,
}

pub struct GlobalValueData { pub symbol_id: u32, pub offset: i64 }

pub enum StackSlotKind: u8 { ExplicitSlot = 0, ExplicitDynamicSlot = 1 }

pub struct StackSlotData {
    pub kind: StackSlotKind,
    pub size: u32,
    pub align_shift: u8,
    pub static fn new(kind: StackSlotKind, size: u32, align_shift: u8): StackSlotData {
        return StackSlotData { kind: kind, size: size, align_shift: align_shift };
    }
}

pub struct DynamicStackSlotData { pub kind: StackSlotKind, pub size: u32 }

pub struct MemFlagsData {
    pub aligned: bool,
    pub notrap: bool,
    pub readonly: bool,
    pub alias_region: PackedOption(AliasRegion),

    pub static fn new(): MemFlagsData {
        return MemFlagsData { aligned: false, notrap: false, readonly: false, alias_region: PackedOption(AliasRegion).none() };
    }
    pub static fn trusted(): MemFlagsData {
        return MemFlagsData { aligned: true, notrap: true, readonly: false, alias_region: PackedOption(AliasRegion).none() };
    }
    pub fn setAligned(*_, v: bool) { _.aligned = v; }
    pub fn setNotrap(*_) { _.notrap = true; }
    pub fn setAliasRegion(*_, region: AliasRegion?) { _.alias_region = PackedOption(AliasRegion).fromOption(region); }
}

pub struct AliasRegionSet {
    pub next_id: u32,
    pub static fn init(): AliasRegionSet { return AliasRegionSet { next_id: 0 }; }
    pub fn alloc(*_): AliasRegion { const r = AliasRegion.fromU32(_.next_id); _.next_id += 1; return r; }
    pub fn clear(*_) { _.next_id = 0; }
}

pub struct UserStackMapEntry { pub ty: Type, pub slot: StackSlot, pub offset: u32 }
pub struct ValueLabelStart { pub from: RelSourceLoc, pub label: ValueLabel }

// ---------------------------------------------------------------------------
// BlockArg, BlockCall, JumpTableData, ExceptionTableData, Constants
// ---------------------------------------------------------------------------

pub enum BlockArgKind: u8 { Value = 0, TryCallRet = 1, TryCallExn = 2 }

pub struct BlockArg {
    pub kind: BlockArgKind,
    pub value: Value,
    pub index: u32,

    pub static fn fromValue(v: Value): BlockArg { return BlockArg { kind: BlockArgKind.Value, value: v, index: 0 }; }
    pub static fn tryCallRet(idx: u32): BlockArg { return BlockArg { kind: BlockArgKind.TryCallRet, value: Value.reservedValue(), index: idx }; }
    pub static fn tryCallExn(idx: u32): BlockArg { return BlockArg { kind: BlockArgKind.TryCallExn, value: Value.reservedValue(), index: idx }; }
    pub fn asValue(): Value? { return if (_.kind == BlockArgKind.Value) _.value else null; }
}

pub struct BlockCallData {
    pub block: Block,
    pub args: std.ArrayListUnmanaged(BlockArg),
    pub allocator: std.mem.Allocator,

    pub static fn init(block: Block, allocator: std.mem.Allocator): BlockCallData {
        return BlockCallData { block: block, args: std.ArrayListUnmanaged(BlockArg).empty, allocator: allocator };
    }
    pub fn deinit(*_) { _.args.deinit(_.allocator); }
}

pub struct JumpTableData {
    pub default_block: BlockCall,
    pub table: std.ArrayListUnmanaged(BlockCall),
    pub allocator: std.mem.Allocator,

    pub static fn init(default_block: BlockCall, entry_slice: []const BlockCall, allocator: std.mem.Allocator): !JumpTableData {
        let tbl = std.ArrayListUnmanaged(BlockCall).empty;
        try tbl.append(allocator, default_block);
        try tbl.appendSlice(allocator, entry_slice);
        return JumpTableData { default_block: default_block, table: tbl, allocator: allocator };
    }
    pub fn deinit(*_) { _.table.deinit(_.allocator); }
    pub fn allBranches(): []const BlockCall { return _.table.items; }
    pub fn allBranchesMut(*_): []BlockCall { return _.table.items; }
    pub fn entries(): []const BlockCall { return if (_.table.items.len <= 1) &.{} else _.table.items[1..]; }
}

pub enum ExceptionTableItemKind: u8 { Tag = 0, Default = 1, Context = 2 }

pub struct ExceptionTableItem {
    pub kind: ExceptionTableItemKind,
    pub tag: u32,
    pub block_call: BlockCall,
    pub context_val: Value,

    pub static fn tagHandler(tag: u32, bc: BlockCall): ExceptionTableItem {
        return ExceptionTableItem { kind: ExceptionTableItemKind.Tag, tag: tag, block_call: bc, context_val: Value.reservedValue() };
    }
    pub static fn defaultHandler(bc: BlockCall): ExceptionTableItem {
        return ExceptionTableItem { kind: ExceptionTableItemKind.Default, tag: 0, block_call: bc, context_val: Value.reservedValue() };
    }
    pub static fn context(val: Value): ExceptionTableItem {
        return ExceptionTableItem { kind: ExceptionTableItemKind.Context, tag: 0, block_call: BlockCall.reservedValue(), context_val: val };
    }
}

pub struct ExceptionTableData {
    pub sig_ref: SigRef,
    pub branches: std.ArrayListUnmanaged(BlockCall),
    pub items: std.ArrayListUnmanaged(ExceptionTableItem),
    pub allocator: std.mem.Allocator,

    pub static fn init(
        sig_ref: SigRef,
        normal_return: BlockCall,
        items_slice: []const ExceptionTableItem,
        allocator: std.mem.Allocator,
    ): !ExceptionTableData {
        let branches = std.ArrayListUnmanaged(BlockCall).empty;
        let items = std.ArrayListUnmanaged(ExceptionTableItem).empty;
        try branches.append(allocator, normal_return);
        let i: usize = 0;
        while (i < items_slice.len) {
            const it = items_slice[i];
            try items.append(allocator, it);
            if (it.kind == ExceptionTableItemKind.Tag or it.kind == ExceptionTableItemKind.Default) {
                try branches.append(allocator, it.block_call);
            }
            i += 1;
        }
        return ExceptionTableData { sig_ref: sig_ref, branches: branches, items: items, allocator: allocator };
    }
    pub fn deinit(*_) { _.branches.deinit(_.allocator); _.items.deinit(_.allocator); }
    pub fn allBranches(): []const BlockCall { return _.branches.items; }
    pub fn allBranchesMut(*_): []BlockCall { return _.branches.items; }
}

pub struct ConstantPool {
    pub data: PrimaryMap(Constant, std.ArrayListUnmanaged(u8)),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ConstantPool {
        return ConstantPool { data: PrimaryMap(Constant, std.ArrayListUnmanaged(u8)).init(allocator), allocator: allocator };
    }
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.data.len()) { _.data.atMut(Constant.new(i)).deinit(_.allocator); i += 1; }
        _.data.deinit();
    }
    pub fn insert(*_, bytes: []const u8): !Constant {
        let buf = std.ArrayListUnmanaged(u8).empty;
        try buf.appendSlice(_.allocator, bytes);
        return _.data.push(buf);
    }
    pub fn get(c: Constant): []const u8 { return _.data.atRef(c).items; }
}

// ---------------------------------------------------------------------------
// ValueData & InstructionData
// ---------------------------------------------------------------------------

pub enum ValueDefKind: u8 { Param = 0, Result = 1, Alias = 2 }

pub struct ValueData {
    pub kind: ValueDefKind,
    pub ty: Type,
    pub block: Block,
    pub inst: Inst,
    pub num: u32,
    pub alias_target: Value,
}

pub struct InstructionData {
    pub op: Opcode,
    pub args: EntityList(Value),
    pub imm: i64,
    pub cond: IntCC,
    pub flags: MemFlagsData,
    pub offset: i32,
    pub block_calls: [2]BlockCall,
    pub block_calls_len: u8,
    pub jump_table: PackedOption(JumpTable),
    pub exception_table: PackedOption(ExceptionTable),
    pub func_ref: PackedOption(FuncRef),
    pub sig_ref: PackedOption(SigRef),
    pub stack_slot: PackedOption(StackSlot),
    pub constant: PackedOption(Constant),
    pub result_ty: Type,

    pub static fn empty(op: Opcode): InstructionData {
        return InstructionData {
            op: op, args: EntityList(Value).new(), imm: 0, cond: IntCC.Equal,
            flags: MemFlagsData.new(), offset: 0,
            block_calls: .{ BlockCall.reservedValue(), BlockCall.reservedValue() },
            block_calls_len: 0,
            jump_table: PackedOption(JumpTable).none(),
            exception_table: PackedOption(ExceptionTable).none(),
            func_ref: PackedOption(FuncRef).none(),
            sig_ref: PackedOption(SigRef).none(),
            stack_slot: PackedOption(StackSlot).none(),
            constant: PackedOption(Constant).none(),
            result_ty: INVALID,
        };
    }
    pub fn opcode(): Opcode { return _.op; }
    pub fn exceptionTable(): ExceptionTable? { return _.exception_table.expand(); }
    pub fn jumpTable(): JumpTable? { return _.jump_table.expand(); }
}

// ---------------------------------------------------------------------------
// Layout (Doubly-linked Blocks & Instructions)
// ---------------------------------------------------------------------------

struct BlockNode {
    pub inserted: bool,
    pub cold: bool,
    pub prev: PackedOption(Block),
    pub next: PackedOption(Block),
    pub first_inst: PackedOption(Inst),
    pub last_inst: PackedOption(Inst),

    pub static fn defaultValue(): BlockNode {
        return BlockNode {
            inserted: false, cold: false,
            prev: PackedOption(Block).none(), next: PackedOption(Block).none(),
            first_inst: PackedOption(Inst).none(), last_inst: PackedOption(Inst).none(),
        };
    }
}

struct InstNode {
    pub block: PackedOption(Block),
    pub prev: PackedOption(Inst),
    pub next: PackedOption(Inst),

    pub static fn defaultValue(): InstNode {
        return InstNode {
            block: PackedOption(Block).none(),
            prev: PackedOption(Inst).none(),
            next: PackedOption(Inst).none(),
        };
    }
}

pub struct Layout {
    blocks_map: SecondaryMap(Block, BlockNode),
    insts_map: SecondaryMap(Inst, InstNode),
    first_block: PackedOption(Block),
    last_block: PackedOption(Block),

    pub static fn init(allocator: std.mem.Allocator): Layout {
        return Layout {
            blocks_map: SecondaryMap(Block, BlockNode).withDefault(BlockNode.defaultValue(), allocator),
            insts_map: SecondaryMap(Inst, InstNode).withDefault(InstNode.defaultValue(), allocator),
            first_block: PackedOption(Block).none(),
            last_block: PackedOption(Block).none(),
        };
    }
    pub fn deinit(*_) { _.blocks_map.deinit(); _.insts_map.deinit(); }
    pub fn entryBlock(): Block? { return _.first_block.expand(); }
    pub fn nextBlock(b: Block): Block? { return _.blocks_map.atRef(b).next.expand(); }
    pub fn prevBlock(b: Block): Block? { return _.blocks_map.atRef(b).prev.expand(); }
    pub fn isBlockInserted(b: Block): bool { return _.blocks_map.atRef(b).inserted; }
    pub fn isCold(b: Block): bool { return _.blocks_map.atRef(b).cold; }
    pub fn setCold(*_, b: Block): !void { let bn = try _.blocks_map.atMut(b); bn.cold = true; }
    pub fn firstInst(b: Block): Inst? { return _.blocks_map.atRef(b).first_inst.expand(); }
    pub fn lastInst(b: Block): Inst? { return _.blocks_map.atRef(b).last_inst.expand(); }
    pub fn prevInst(inst: Inst): Inst? { return _.insts_map.atRef(inst).prev.expand(); }
    pub fn nextInst(inst: Inst): Inst? { return _.insts_map.atRef(inst).next.expand(); }
    pub fn instBlock(inst: Inst): Block? { return _.insts_map.atRef(inst).block.expand(); }

    pub fn appendBlock(*_, b: Block): !void {
        if (_.isBlockInserted(b)) { return; }
        const prev = _.last_block;
        let node = try _.blocks_map.atMut(b);
        node.inserted = true;
        node.prev = prev;
        node.next = PackedOption(Block).none();
        if (p := prev.expand()) {
            let pnode = try _.blocks_map.atMut(p);
            pnode.next = PackedOption(Block).some(b);
        } else {
            _.first_block = PackedOption(Block).some(b);
        }
        _.last_block = PackedOption(Block).some(b);
    }

    pub fn insertBlockAfter(*_, b: Block, after: Block): !void {
        if (_.isBlockInserted(b)) { return; }
        const after_next = _.blocks_map.atRef(after).next;
        let bnode = try _.blocks_map.atMut(b);
        bnode.inserted = true;
        bnode.prev = PackedOption(Block).some(after);
        bnode.next = after_next;
        let anode = try _.blocks_map.atMut(after);
        anode.next = PackedOption(Block).some(b);
        if (nxt := after_next.expand()) {
            let nnode = try _.blocks_map.atMut(nxt);
            nnode.prev = PackedOption(Block).some(b);
        } else {
            _.last_block = PackedOption(Block).some(b);
        }
    }

    pub fn appendInst(*_, inst: Inst, block: Block): !void {
        const last = _.blocks_map.atRef(block).last_inst;
        let inode = try _.insts_map.atMut(inst);
        inode.block = PackedOption(Block).some(block);
        inode.prev = last;
        inode.next = PackedOption(Inst).none();
        if (l := last.expand()) {
            let lnode = try _.insts_map.atMut(l);
            lnode.next = PackedOption(Inst).some(inst);
        } else {
            let bnode = try _.blocks_map.atMut(block);
            bnode.first_inst = PackedOption(Inst).some(inst);
        }
        let bnode = try _.blocks_map.atMut(block);
        bnode.last_inst = PackedOption(Inst).some(inst);
    }

    pub fn insertInstBefore(*_, inst: Inst, before: Inst): !void {
        const block = _.insts_map.atRef(before).block.unwrap();
        const before_prev = _.insts_map.atRef(before).prev;
        let inode = try _.insts_map.atMut(inst);
        inode.block = PackedOption(Block).some(block);
        inode.prev = before_prev;
        inode.next = PackedOption(Inst).some(before);
        let bf = try _.insts_map.atMut(before);
        bf.prev = PackedOption(Inst).some(inst);
        if (p := before_prev.expand()) {
            let pn = try _.insts_map.atMut(p);
            pn.next = PackedOption(Inst).some(inst);
        } else {
            let bn = try _.blocks_map.atMut(block);
            bn.first_inst = PackedOption(Inst).some(inst);
        }
    }

    pub fn insertInstAfter(*_, inst: Inst, after: Inst): !void {
        const block = _.insts_map.atRef(after).block.unwrap();
        const after_next = _.insts_map.atRef(after).next;
        let inode = try _.insts_map.atMut(inst);
        inode.block = PackedOption(Block).some(block);
        inode.prev = PackedOption(Inst).some(after);
        inode.next = after_next;
        let af = try _.insts_map.atMut(after);
        af.next = PackedOption(Inst).some(inst);
        if (nxt := after_next.expand()) {
            let nn = try _.insts_map.atMut(nxt);
            nn.prev = PackedOption(Inst).some(inst);
        } else {
            let bn = try _.blocks_map.atMut(block);
            bn.last_inst = PackedOption(Inst).some(inst);
        }
    }
}

// ---------------------------------------------------------------------------
// DataFlowGraph
// ---------------------------------------------------------------------------

struct BlockData {
    pub params: EntityList(Value),
    pub static fn defaultValue(): BlockData { return BlockData { params: EntityList(Value).new() }; }
}

pub struct DataFlowGraph {
    pub blocks: PrimaryMap(Block, BlockData),
    pub insts: PrimaryMap(Inst, InstructionData),
    pub results: SecondaryMap(Inst, EntityList(Value)),
    pub values: PrimaryMap(Value, ValueData),
    pub value_lists: ListPool(Value),
    pub block_calls: PrimaryMap(BlockCall, BlockCallData),
    pub jump_tables: PrimaryMap(JumpTable, JumpTableData),
    pub exception_tables: PrimaryMap(ExceptionTable, ExceptionTableData),
    pub signatures: PrimaryMap(SigRef, Signature),
    pub ext_funcs: PrimaryMap(FuncRef, ExtFuncData),
    pub constants: ConstantPool,
    pub alias_regions: AliasRegionSet,
    pub user_stack_maps: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(UserStackMapEntry)),
    pub collect_debug_info_enabled: bool,
    pub values_labels: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(ValueLabelStart)),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): DataFlowGraph {
        return DataFlowGraph {
            blocks: PrimaryMap(Block, BlockData).init(allocator),
            insts: PrimaryMap(Inst, InstructionData).init(allocator),
            results: SecondaryMap(Inst, EntityList(Value)).withDefault(EntityList(Value).new(), allocator),
            values: PrimaryMap(Value, ValueData).init(allocator),
            value_lists: ListPool(Value).init(allocator),
            block_calls: PrimaryMap(BlockCall, BlockCallData).init(allocator),
            jump_tables: PrimaryMap(JumpTable, JumpTableData).init(allocator),
            exception_tables: PrimaryMap(ExceptionTable, ExceptionTableData).init(allocator),
            signatures: PrimaryMap(SigRef, Signature).init(allocator),
            ext_funcs: PrimaryMap(FuncRef, ExtFuncData).init(allocator),
            constants: ConstantPool.init(allocator),
            alias_regions: AliasRegionSet.init(),
            user_stack_maps: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(UserStackMapEntry)).empty,
            collect_debug_info_enabled: false,
            values_labels: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(ValueLabelStart)).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.blocks.deinit();
        _.insts.deinit();
        _.results.deinit();
        _.values.deinit();
        _.value_lists.deinit();
        let i: usize = 0;
        while (i < _.block_calls.len()) { _.block_calls.atMut(BlockCall.new(i)).deinit(); i += 1; }
        _.block_calls.deinit();
        i = 0;
        while (i < _.jump_tables.len()) { _.jump_tables.atMut(JumpTable.new(i)).deinit(); i += 1; }
        _.jump_tables.deinit();
        i = 0;
        while (i < _.exception_tables.len()) { _.exception_tables.atMut(ExceptionTable.new(i)).deinit(); i += 1; }
        _.exception_tables.deinit();
        i = 0;
        while (i < _.signatures.len()) { _.signatures.atMut(SigRef.new(i)).deinit(); i += 1; }
        _.signatures.deinit();
        _.ext_funcs.deinit();
        _.constants.deinit();
        let sm_it = _.user_stack_maps.valueIterator();
        while (list := sm_it.next()) { list.deinit(_.allocator); }
        _.user_stack_maps.deinit(_.allocator);
        let vl_it = _.values_labels.valueIterator();
        while (list := vl_it.next()) { list.deinit(_.allocator); }
        _.values_labels.deinit(_.allocator);
    }

    pub fn collectDebugInfo(*_) { _.collect_debug_info_enabled = true; }
    pub fn numBlocks(): usize { return _.blocks.len(); }
    pub fn makeBlock(*_): !Block { return _.blocks.push(BlockData.defaultValue()); }
    pub fn blockParams(*_, block: Block): []const Value { return _.blocks.atRef(block).params.asSlice(&_.value_lists); }

    pub fn appendBlockParam(*_, block: Block, ty: Type): !Value {
        let param_idx = @as(u32, @intCast(_.blocks.atRef(block).params.len(&_.value_lists)));
        const val = try _.values.push(ValueData {
            kind: ValueDefKind.Param, ty: ty, block: block,
            inst: Inst.reservedValue(), num: param_idx, alias_target: Value.reservedValue(),
        });
        * = try _.blocks.atMut(block).params.push(val, &_.value_lists);
        return val;
    }

    pub fn removeBlockParam(*_, val: Value): !void {
        const vd = _.values.atRef(val);
        if (vd.kind != ValueDefKind.Param) { return; }
        let params = &_.blocks.atMut(vd.block).params;
        let slice = params.asSlice(&_.value_lists);
        let i: usize = 0;
        while (i < slice.len) {
            if (slice[i].eql(val)) {
                try params.remove(i, &_.value_lists);
                let updated = params.asSlice(&_.value_lists);
                let j: usize = i;
                while (j < updated.len) { _.values.atMut(updated[j]).num = @as(u32, @intCast(j)); j += 1; }
                return;
            }
            i += 1;
        }
    }

    pub fn makeInst(*_, data: InstructionData): !Inst { return _.insts.push(data); }

    pub fn makeInstResults(*_, inst: Inst, ctrl_typevar: Type): !usize {
        const data = _.insts.atRef(inst);
        const op = data.op;
        if (op == Opcode.Call or op == Opcode.CallIndirect) {
            const sig_ref = if (op == Opcode.Call)
                _.ext_funcs.atRef(data.func_ref.unwrap()).signature
            else
                data.sig_ref.unwrap();
            const rets = _.signatures.atRef(sig_ref).returns.items;
            let i: usize = 0;
            while (i < rets.len) { * = try _.appendResult(inst, rets[i].value_type); i += 1; }
            return rets.len;
        }
        if (op.isTerminator() or op == Opcode.Store or op == Opcode.StackStore or op == Opcode.Nop) { return 0; }
        if (op == Opcode.Icmp or op == Opcode.IcmpImm) { * = try _.appendResult(inst, I8); return 1; }
        if (!ctrl_typevar.isInvalid()) { * = try _.appendResult(inst, ctrl_typevar); return 1; }
        return 0;
    }

    pub fn appendResult(*_, inst: Inst, ty: Type): !Value {
        let res_list = try _.results.atMut(inst);
        let idx = @as(u32, @intCast(res_list.len(&_.value_lists)));
        const val = try _.values.push(ValueData {
            kind: ValueDefKind.Result, ty: ty, block: Block.reservedValue(),
            inst: inst, num: idx, alias_target: Value.reservedValue(),
        });
        * = try res_list.push(val, &_.value_lists);
        return val;
    }

    pub fn instResults(*_, inst: Inst): []const Value { return _.results.atRef(inst).asSlice(&_.value_lists); }
    pub fn firstResult(*_, inst: Inst): Value { return _.instResults(inst)[0]; }
    pub fn instArgs(*_, inst: Inst): []const Value { return _.insts.atRef(inst).args.asSlice(&_.value_lists); }
    pub fn valueType(val: Value): Type { return _.values.atRef(_.resolveAliases(val)).ty; }
    pub fn valueDef(val: Value): ValueData { return _.values.at(val); }
    pub fn valueIsAlias(val: Value): bool { return _.values.atRef(val).kind == ValueDefKind.Alias; }

    pub fn resolveAliases(val: Value): Value {
        let cur = val;
        while (_.values.atRef(cur).kind == ValueDefKind.Alias) { cur = _.values.atRef(cur).alias_target; }
        return cur;
    }

    pub fn changeToAlias(*_, val: Value, target: Value) {
        const resolved = _.resolveAliases(target);
        let vd = _.values.atMut(val);
        vd.kind = ValueDefKind.Alias;
        vd.alias_target = resolved;
    }

    pub fn blockCall(*_, block: Block, args: []const BlockArg): !BlockCall {
        let bcd = BlockCallData.init(block, _.allocator);
        try bcd.args.appendSlice(_.allocator, args);
        return _.block_calls.push(bcd);
    }
    pub fn blockCallBlock(bc: BlockCall): Block { return _.block_calls.atRef(bc).block; }
    pub fn blockCallSetBlock(*_, bc: BlockCall, new_block: Block) { _.block_calls.atMut(bc).block = new_block; }
    pub fn blockCallArgs(bc: BlockCall): []const BlockArg { return _.block_calls.atRef(bc).args.items; }
    pub fn blockCallAppendArg(*_, bc: BlockCall, arg: BlockArg): !void {
        let bcd = _.block_calls.atMut(bc);
        try bcd.args.append(bcd.allocator, arg);
    }

    pub fn instBranchDestinations(inst: Inst): []const BlockCall {
        const data = _.insts.atRef(inst);
        if (data.op == Opcode.Jump or data.op == Opcode.Brif) { return data.block_calls[0..data.block_calls_len]; }
        if (jt := data.jump_table.expand()) { return _.jump_tables.atRef(jt).allBranches(); }
        if (et := data.exception_table.expand()) { return _.exception_tables.atRef(et).allBranches(); }
        return &.{};
    }

    pub fn instBranchDestinationsMut(*_, inst: Inst): []BlockCall {
        let data = _.insts.atMut(inst);
        if (data.op == Opcode.Jump or data.op == Opcode.Brif) { return data.block_calls[0..data.block_calls_len]; }
        if (jt := data.jump_table.expand()) { return _.jump_tables.atMut(jt).allBranchesMut(); }
        if (et := data.exception_table.expand()) { return _.exception_tables.atMut(et).allBranchesMut(); }
        return &.{};
    }

    pub fn collectInstValues(*_, inst: Inst, out: *std.ArrayListUnmanaged(Value), alloc: std.mem.Allocator): !void {
        try out.appendSlice(alloc, _.instArgs(inst));
        const dests = _.instBranchDestinations(inst);
        let i: usize = 0;
        while (i < dests.len) {
            const bargs = _.blockCallArgs(dests[i]);
            let j: usize = 0;
            while (j < bargs.len) {
                if (v := bargs[j].asValue()) { try out.append(alloc, v); }
                j += 1;
            }
            i += 1;
        }
    }

    pub fn overwriteInstValues(*_, inst: Inst, new_vals: []const Value) {
        let idx: usize = 0;
        let direct = _.insts.atMut(inst).args.asMutSlice(&_.value_lists);
        let i: usize = 0;
        while (i < direct.len) { direct[i] = new_vals[idx]; idx += 1; i += 1; }
        const dests = _.instBranchDestinations(inst);
        i = 0;
        while (i < dests.len) {
            let bcd = _.block_calls.atMut(dests[i]);
            let j: usize = 0;
            while (j < bcd.args.items.len) {
                if (bcd.args.items[j].kind == BlockArgKind.Value) {
                    bcd.args.items[j].value = new_vals[idx];
                    idx += 1;
                }
                j += 1;
            }
            i += 1;
        }
    }

    pub fn appendUserStackMapEntry(*_, inst: Inst, entry: UserStackMapEntry): !void {
        const gop = try _.user_stack_maps.getOrPut(_.allocator, inst.asU32());
        if (!gop.found_existing) { gop.value_ptr.* = std.ArrayListUnmanaged(UserStackMapEntry).empty; }
        try gop.value_ptr.append(_.allocator, entry);
    }
    pub fn userStackMapEntries(inst: Inst): []const UserStackMapEntry {
        return if (list := _.user_stack_maps.get(inst.asU32())) list.items else &.{};
    }

    pub fn appendValueLabel(*_, val: Value, start: ValueLabelStart): !void {
        if (!_.collect_debug_info_enabled) { return; }
        const gop = try _.values_labels.getOrPut(_.allocator, val.asU32());
        if (!gop.found_existing) { gop.value_ptr.* = std.ArrayListUnmanaged(ValueLabelStart).empty; }
        try gop.value_ptr.append(_.allocator, start);
    }
    pub fn valueLabels(val: Value): []const ValueLabelStart {
        return if (list := _.values_labels.get(val.asU32())) list.items else &.{};
    }
}

// ---------------------------------------------------------------------------
// Function
// ---------------------------------------------------------------------------

pub struct Function {
    pub name: ExternalName,
    pub signature: Signature,
    pub dfg: DataFlowGraph,
    pub layout: Layout,
    pub sized_stack_slots: PrimaryMap(StackSlot, StackSlotData),
    pub dynamic_stack_slots: PrimaryMap(DynamicStackSlot, DynamicStackSlotData),
    pub global_values: PrimaryMap(GlobalValue, GlobalValueData),
    pub srclocs: SecondaryMap(Inst, SourceLoc),
    pub base_srcloc: SourceLoc,
    pub allocator: std.mem.Allocator,

    pub static fn init(name: ExternalName, signature: Signature, allocator: std.mem.Allocator): Function {
        return Function {
            name: name, signature: signature,
            dfg: DataFlowGraph.init(allocator),
            layout: Layout.init(allocator),
            sized_stack_slots: PrimaryMap(StackSlot, StackSlotData).init(allocator),
            dynamic_stack_slots: PrimaryMap(DynamicStackSlot, DynamicStackSlotData).init(allocator),
            global_values: PrimaryMap(GlobalValue, GlobalValueData).init(allocator),
            srclocs: SecondaryMap(Inst, SourceLoc).withDefault(SourceLoc.defaultValue(), allocator),
            base_srcloc: SourceLoc.defaultValue(),
            allocator: allocator,
        };
    }
    pub static fn withNameSignature(name: ExternalName, signature: Signature): Function {
        return Function.init(name, signature, std.heap.page_allocator);
    }
    pub fn deinit(*_) {
        _.signature.deinit();
        _.dfg.deinit();
        _.layout.deinit();
        _.sized_stack_slots.deinit();
        _.dynamic_stack_slots.deinit();
        _.global_values.deinit();
        _.srclocs.deinit();
    }

    pub fn createJumpTable(*_, data: JumpTableData): !JumpTable { return _.dfg.jump_tables.push(data); }
    pub fn createExceptionTable(*_, data: ExceptionTableData): !ExceptionTable { return _.dfg.exception_tables.push(data); }
    pub fn createSizedStackSlot(*_, data: StackSlotData): !StackSlot { return _.sized_stack_slots.push(data); }
    pub fn createDynamicStackSlot(*_, data: DynamicStackSlotData): !DynamicStackSlot { return _.dynamic_stack_slots.push(data); }
    pub fn importSignature(*_, sig: Signature): !SigRef { return _.dfg.signatures.push(sig); }
    pub fn importFunction(*_, data: ExtFuncData): !FuncRef { return _.dfg.ext_funcs.push(data); }
    pub fn createGlobalValue(*_, data: GlobalValueData): !GlobalValue { return _.global_values.push(data); }
    pub fn setSrcloc(*_, inst: Inst, loc: SourceLoc): !void { try _.srclocs.set(inst, loc); }
    pub fn srcloc(inst: Inst): SourceLoc { return _.srclocs.at(inst); }

    pub fn collectBlockSuccessors(block: Block, out: *std.ArrayListUnmanaged(Block), alloc: std.mem.Allocator): !void {
        if (last := _.layout.lastInst(block)) {
            const dests = _.dfg.instBranchDestinations(last);
            let i: usize = 0;
            while (i < dests.len) { try out.append(alloc, _.dfg.blockCallBlock(dests[i])); i += 1; }
        }
    }

    pub fn isBlockBasic(block: Block): bool {
        if (!_.layout.isBlockInserted(block)) { return true; }
        let cur = _.layout.firstInst(block);
        let saw_terminator = false;
        while (inst := cur) {
            if (saw_terminator) { return false; }
            if (_.dfg.insts.atRef(inst).op.isTerminator()) { saw_terminator = true; }
            cur = _.layout.nextInst(inst);
        }
        return saw_terminator;
    }
}

// ---------------------------------------------------------------------------
// FuncCursor & DFS Post-Order Traversal
// ---------------------------------------------------------------------------

pub enum CursorPosKind: u8 { Nowhere = 0, AtInst = 1, AfterInst = 2, BeforeBlock = 3, BottomOfBlock = 4 }

pub struct FuncCursor {
    pub func: *Function,
    pub kind: CursorPosKind,
    pub block: PackedOption(Block),
    pub inst: PackedOption(Inst),
    pub srcloc: SourceLoc,

    pub static fn new(func: *Function): FuncCursor {
        return FuncCursor {
            func: func, kind: CursorPosKind.Nowhere,
            block: PackedOption(Block).none(), inst: PackedOption(Inst).none(),
            srcloc: SourceLoc.defaultValue(),
        };
    }
    pub fn withSrcloc(*_, loc: SourceLoc): *FuncCursor { _.srcloc = loc; return _; }
    pub fn atBottom(*_, block: Block): *FuncCursor {
        _.kind = CursorPosKind.BottomOfBlock;
        _.block = PackedOption(Block).some(block);
        _.inst = PackedOption(Inst).none();
        return _;
    }
    pub fn atFirstInsertionPoint(*_, block: Block): *FuncCursor {
        _.block = PackedOption(Block).some(block);
        if (first := _.func.layout.firstInst(block)) {
            _.kind = CursorPosKind.AtInst;
            _.inst = PackedOption(Inst).some(first);
        } else {
            _.kind = CursorPosKind.BottomOfBlock;
            _.inst = PackedOption(Inst).none();
        }
        return _;
    }
    pub fn atInst(*_, inst: Inst): *FuncCursor {
        _.kind = CursorPosKind.AtInst;
        _.block = PackedOption(Block).fromOption(_.func.layout.instBlock(inst));
        _.inst = PackedOption(Inst).some(inst);
        return _;
    }
    pub fn afterInst(*_, inst: Inst): *FuncCursor {
        _.kind = CursorPosKind.AfterInst;
        _.block = PackedOption(Block).fromOption(_.func.layout.instBlock(inst));
        _.inst = PackedOption(Inst).some(inst);
        return _;
    }

    pub fn insertInst(*_, data: InstructionData, ctrl_typevar: Type): !Inst {
        const new_inst = try _.func.dfg.makeInst(data);
        * = try _.func.dfg.makeInstResults(new_inst, ctrl_typevar);
        if (_.kind == CursorPosKind.AtInst) {
            try _.func.layout.insertInstBefore(new_inst, _.inst.unwrap());
        } else if (_.kind == CursorPosKind.AfterInst) {
            try _.func.layout.insertInstAfter(new_inst, _.inst.unwrap());
            _.inst = PackedOption(Inst).some(new_inst);
        } else if (_.kind == CursorPosKind.BottomOfBlock) {
            try _.func.layout.appendInst(new_inst, _.block.unwrap());
        } else if (_.kind == CursorPosKind.BeforeBlock) {
            const b = _.block.unwrap();
            if (first := _.func.layout.firstInst(b)) {
                try _.func.layout.insertInstBefore(new_inst, first);
            } else {
                try _.func.layout.appendInst(new_inst, b);
            }
        }
        if (!_.srcloc.isDefault()) { try _.func.setSrcloc(new_inst, _.srcloc); }
        return new_inst;
    }

    fn emitImm(*_, op: Opcode, ty: Type, imm: i64): !Value {
        let d = InstructionData.empty(op); d.imm = imm;
        return _.func.dfg.firstResult(try _.insertInst(d, ty));
    }
    fn emitConst(*_, op: Opcode, ty: Type, c: Constant): !Value {
        let d = InstructionData.empty(op); d.constant = PackedOption(Constant).some(c);
        return _.func.dfg.firstResult(try _.insertInst(d, ty));
    }
    fn emitUnary(*_, op: Opcode, ty: Type, x: Value): !Value {
        let d = InstructionData.empty(op);
        * = try d.args.push(x, &_.func.dfg.value_lists);
        return _.func.dfg.firstResult(try _.insertInst(d, ty));
    }

    pub fn iconst(*_, ty: Type, imm: i64): !Value { return _.emitImm(Opcode.Iconst, ty, imm); }
    pub fn f16const(*_, bits: u16): !Value { return _.emitImm(Opcode.F16const, F16, @as(i64, bits)); }
    pub fn f32const(*_, bits: u32): !Value { return _.emitImm(Opcode.F32const, F32, @as(i64, bits)); }
    pub fn f64const(*_, bits: u64): !Value { return _.emitImm(Opcode.F64const, F64, @bitCast(bits)); }
    pub fn f128const(*_, c: Constant): !Value { return _.emitConst(Opcode.F128const, F128, c); }
    pub fn vconst(*_, ty: Type, c: Constant): !Value { return _.emitConst(Opcode.Vconst, ty, c); }
    pub fn splat(*_, ty: Type, x: Value): !Value { return _.emitUnary(Opcode.Splat, ty, x); }
    pub fn uextend(*_, ty: Type, x: Value): !Value { return _.emitUnary(Opcode.Uextend, ty, x); }

    pub fn stackAddr(*_, ty: Type, slot: StackSlot, offset: i32): !Value {
        let d = InstructionData.empty(Opcode.StackAddr);
        d.stack_slot = PackedOption(StackSlot).some(slot);
        d.offset = offset;
        return _.func.dfg.firstResult(try _.insertInst(d, ty));
    }
    pub fn load(*_, ty: Type, flags: MemFlagsData, addr: Value, offset: i32): !Value {
        let d = InstructionData.empty(Opcode.Load);
        d.flags = flags; d.offset = offset;
        * = try d.args.push(addr, &_.func.dfg.value_lists);
        return _.func.dfg.firstResult(try _.insertInst(d, ty));
    }
    pub fn store(*_, flags: MemFlagsData, val: Value, addr: Value, offset: i32): !Inst {
        let d = InstructionData.empty(Opcode.Store);
        d.flags = flags; d.offset = offset;
        * = try d.args.push(val, &_.func.dfg.value_lists);
        * = try d.args.push(addr, &_.func.dfg.value_lists);
        return _.insertInst(d, INVALID);
    }
    pub fn jump(*_, target: Block, args: []const BlockArg): !Inst {
        let d = InstructionData.empty(Opcode.Jump);
        d.block_calls[0] = try _.func.dfg.blockCall(target, args);
        d.block_calls_len = 1;
        return _.insertInst(d, INVALID);
    }
}

struct DfsFrame { pub block: Block, pub expanded: bool }

pub struct Dfs {
    stack: std.ArrayListUnmanaged(DfsFrame),
    visited: EntitySet(Block),
    succ_buf: std.ArrayListUnmanaged(Block),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Dfs {
        return Dfs {
            stack: std.ArrayListUnmanaged(DfsFrame).empty,
            visited: EntitySet(Block).init(allocator),
            succ_buf: std.ArrayListUnmanaged(Block).empty,
            allocator: allocator,
        };
    }
    pub fn deinit(*_) { _.stack.deinit(_.allocator); _.visited.deinit(); _.succ_buf.deinit(_.allocator); }
    pub fn clear(*_) { _.stack.clearRetainingCapacity(); _.visited.clear(); _.succ_buf.clearRetainingCapacity(); }

    pub fn postOrder(*_, func: *const Function, out: *std.ArrayListUnmanaged(Block), out_alloc: std.mem.Allocator): !void {
        _.clear();
        const entry = func.layout.entryBlock() orelse return;
        try _.stack.append(_.allocator, DfsFrame { block: entry, expanded: false });
        while (_.stack.items.len > 0) {
            const frame = _.stack.pop().?;
            if (frame.expanded) { try out.append(out_alloc, frame.block); continue; }
            if (!try _.visited.insert(frame.block)) { continue; }
            try _.stack.append(_.allocator, DfsFrame { block: frame.block, expanded: true });
            _.succ_buf.clearRetainingCapacity();
            try func.collectBlockSuccessors(frame.block, &_.succ_buf, _.allocator);
            let i: usize = _.succ_buf.items.len;
            while (i > 0) {
                i -= 1;
                const succ = _.succ_buf.items[i];
                if (!_.visited.contains(succ)) {
                    try _.stack.append(_.allocator, DfsFrame { block: succ, expanded: false });
                }
            }
        }
    }
}
