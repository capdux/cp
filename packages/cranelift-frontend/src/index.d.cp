// Type definitions for CP

export fn variableNew(idx: usize): Variable;
export fn variableFromU32(idx: u32): Variable;
export fn variableIndex(v: Variable): usize;
export fn variableAsU32(v: Variable): u32;
export fn variableEql(a: Variable, b: Variable): bool;
export fn formatVariable(v: Variable, buf: []u8): !&[]u8;
export enum TypeKind {
    Invalid = 0,
    Int = 1,
    Float = 2
}

export class TypeBounds {
    min: i128,
    max: u128,
}

export class Type {
    kind: TypeKind,
    lane_bits: u16,
    lane_count: u16,
    fn init(kind: TypeKind, lane_bits: u16, lane_count: u16): Type;
    fn int(total_bits: u16): Type?;
    fn intWithByteSize(byte_size: u16): Type?;
    fn eql(other: Type): bool;
    fn isInvalid(): bool;
    fn isInt(): bool;
    fn isFloat(): bool;
    fn isVector(): bool;
    fn laneType(): Type;
    fn bits(): u32;
    fn bytes(): u32;
    fn bounds(signed: bool): TypeBounds;
    fn name(): &[]u8;
}

export enum IntCC {
    Equal = 0,
    NotEqual = 1,
    SignedLessThan = 2,
    SignedGreaterThanOrEqual = 3,
    SignedGreaterThan = 4,
    SignedLessThanOrEqual = 5,
    UnsignedLessThan = 6,
    UnsignedGreaterThanOrEqual = 7,
    UnsignedGreaterThan = 8,
    UnsignedLessThanOrEqual = 9
}

export enum Opcode {
    Jump = 0,
    Brif = 1,
    BrTable = 2,
    Return = 3,
    Trap = 4,
    Call = 5,
    CallIndirect = 6,
    TryCall = 7,
    TryCallIndirect = 8,
    Iconst = 9,
    F16const = 10,
    F32const = 11,
    F64const = 12,
    F128const = 13,
    Vconst = 14,
    Splat = 15,
    Iadd = 16,
    Isub = 17,
    Imul = 18,
    IaddImm = 19,
    Icmp = 20,
    IcmpImm = 21,
    Iconcat = 22,
    Uextend = 23,
    Sextend = 24,
    Ireduce = 25,
    Load = 26,
    Store = 27,
    StackAddr = 28,
    StackLoad = 29,
    StackStore = 30,
    Nop = 31
}

export class SourceLoc {
    bits: u32,
    fn defaultValue(): SourceLoc;
    fn new(raw: u32): SourceLoc;
    fn isDefault(): bool;
    fn eql(other: SourceLoc): bool;
}

export class RelSourceLoc {
    offset: u32,
    fn fromBaseOffset(base: SourceLoc, loc: SourceLoc): RelSourceLoc;
}

export enum CallConv {
    Fast = 0,
    SystemV = 1,
    WindowsFastcall = 2,
    AppleAarch64 = 3,
    Tail = 4
}

export enum PointerWidth {
    U16 = 2,
    U32 = 4,
    U64 = 8
}

export class TargetFrontendConfig {
    default_call_conv: CallConv,
    pointer_width: PointerWidth,
    page_size_align_log2: u8,
    fn init(call_conv: CallConv, width: PointerWidth, page_log2: u8): TargetFrontendConfig;
    fn defaultX86_64(): TargetFrontendConfig;
    fn pointerType(): Type;
    fn pointerBits(): u8;
    fn pointerBytes(): u8;
}

export class AbiParam {
    value_type: Type,
    fn new(ty: Type): AbiParam;
}

export class Signature {
    params: std.ArrayListUnmanaged(AbiParam),
    returns: std.ArrayListUnmanaged(AbiParam),
    call_conv: CallConv,
    allocator: std.mem.Allocator,
    fn init(call_conv: CallConv, allocator: std.mem.Allocator): Signature;
    fn new(call_conv: CallConv): Signature;
    fn deinit(_: auto);
    fn pushParam(_: auto, param: AbiParam): !void;
    fn pushReturn(_: auto, ret: AbiParam): !void;
}

export enum LibCall {
    Memcpy = 0,
    Memset = 1,
    Memmove = 2,
    Memcmp = 3
}

export enum ExternalNameTag {
    User = 0,
    LibCall = 1,
    TestCase = 2
}

export class ExternalName {
    tag: ExternalNameTag,
    user_ns: u32,
    user_idx: u32,
    libcall: LibCall,
    testcase: &[]u8,
    fn user(ns: u32, idx: u32): ExternalName;
    fn fromLibCall(lc: LibCall): ExternalName;
    fn fromTestCase(name: &[]u8): ExternalName;
}

export class ExtFuncData {
    name: ExternalName,
    signature: SigRef,
    colocated: bool,
    patchable: bool,
}

export class GlobalValueData {
    symbol_id: u32,
    offset: i64,
}

export enum StackSlotKind {
    ExplicitSlot = 0,
    ExplicitDynamicSlot = 1
}

export class StackSlotData {
    kind: StackSlotKind,
    size: u32,
    align_shift: u8,
    fn new(kind: StackSlotKind, size: u32, align_shift: u8): StackSlotData;
}

export class DynamicStackSlotData {
    kind: StackSlotKind,
    size: u32,
}

export class MemFlagsData {
    aligned: bool,
    notrap: bool,
    readonly: bool,
    alias_region: PackedOption(AliasRegion),
    fn new(): MemFlagsData;
    fn trusted(): MemFlagsData;
    fn setAligned(_: auto, v: bool);
    fn setNotrap(_: auto);
    fn setAliasRegion(_: auto, region: AliasRegion?);
}

export class AliasRegionSet {
    next_id: u32,
    fn init(): AliasRegionSet;
    fn alloc(_: auto): AliasRegion;
    fn clear(_: auto);
}

export class UserStackMapEntry {
    ty: Type,
    slot: StackSlot,
    offset: u32,
}

export class ValueLabelStart {
    from: RelSourceLoc,
    label: ValueLabel,
}

export enum BlockArgKind {
    Value = 0,
    TryCallRet = 1,
    TryCallExn = 2
}

export class BlockArg {
    kind: BlockArgKind,
    value: Value,
    index: u32,
    fn fromValue(v: Value): BlockArg;
    fn tryCallRet(idx: u32): BlockArg;
    fn tryCallExn(idx: u32): BlockArg;
    fn asValue(): Value?;
}

export class BlockCallData {
    block: Block,
    args: std.ArrayListUnmanaged(BlockArg),
    allocator: std.mem.Allocator,
    fn init(block: Block, allocator: std.mem.Allocator): BlockCallData;
    fn deinit(_: auto);
}

export class JumpTableData {
    default_block: BlockCall,
    table: std.ArrayListUnmanaged(BlockCall),
    allocator: std.mem.Allocator,
    fn init(default_block: BlockCall, entry_slice: &[]BlockCall, allocator: std.mem.Allocator): !JumpTableData;
    fn deinit(_: auto);
    fn allBranches(): &[]BlockCall;
    fn allBranchesMut(_: auto): []BlockCall;
    fn entries(): &[]BlockCall;
}

export enum ExceptionTableItemKind {
    Tag = 0,
    Default = 1,
    Context = 2
}

export class ExceptionTableItem {
    kind: ExceptionTableItemKind,
    tag: u32,
    block_call: BlockCall,
    context_val: Value,
    fn tagHandler(tag: u32, bc: BlockCall): ExceptionTableItem;
    fn defaultHandler(bc: BlockCall): ExceptionTableItem;
    fn context(val: Value): ExceptionTableItem;
}

export class ExceptionTableData {
    sig_ref: SigRef,
    branches: std.ArrayListUnmanaged(BlockCall),
    items: std.ArrayListUnmanaged(ExceptionTableItem),
    allocator: std.mem.Allocator,
    fn init(sig_ref: SigRef, normal_return: BlockCall, items_slice: &[]ExceptionTableItem, allocator: std.mem.Allocator): !ExceptionTableData;
    fn deinit(_: auto);
    fn allBranches(): &[]BlockCall;
    fn allBranchesMut(_: auto): []BlockCall;
}

export class ConstantPool {
    data: PrimaryMap(Constant, std.ArrayListUnmanaged(u8)),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ConstantPool;
    fn deinit(_: auto);
    fn insert(_: auto, bytes: &[]u8): !Constant;
    fn get(c: Constant): &[]u8;
}

export enum ValueDefKind {
    Param = 0,
    Result = 1,
    Alias = 2
}

export class ValueData {
    kind: ValueDefKind,
    ty: Type,
    block: Block,
    inst: Inst,
    num: u32,
    alias_target: Value,
}

export class InstructionData {
    op: Opcode,
    args: EntityList(Value),
    imm: i64,
    cond: IntCC,
    flags: MemFlagsData,
    offset: i32,
    block_calls: [2]BlockCall,
    block_calls_len: u8,
    jump_table: PackedOption(JumpTable),
    exception_table: PackedOption(ExceptionTable),
    func_ref: PackedOption(FuncRef),
    sig_ref: PackedOption(SigRef),
    stack_slot: PackedOption(StackSlot),
    constant: PackedOption(Constant),
    result_ty: Type,
    fn empty(op: Opcode): InstructionData;
    fn opcode(): Opcode;
    fn exceptionTable(): ExceptionTable?;
    fn jumpTable(): JumpTable?;
}

export class Layout {
    blocks_map: SecondaryMap(Block, BlockNode),
    insts_map: SecondaryMap(Inst, InstNode),
    first_block: PackedOption(Block),
    last_block: PackedOption(Block),
    fn init(allocator: std.mem.Allocator): Layout;
    fn deinit(_: auto);
    fn entryBlock(): Block?;
    fn nextBlock(b: Block): Block?;
    fn prevBlock(b: Block): Block?;
    fn isBlockInserted(b: Block): bool;
    fn isCold(b: Block): bool;
    fn setCold(_: auto, b: Block): !void;
    fn firstInst(b: Block): Inst?;
    fn lastInst(b: Block): Inst?;
    fn prevInst(inst: Inst): Inst?;
    fn nextInst(inst: Inst): Inst?;
    fn instBlock(inst: Inst): Block?;
    fn appendBlock(_: auto, b: Block): !void;
    fn insertBlockAfter(_: auto, b: Block, after: Block): !void;
    fn appendInst(_: auto, inst: Inst, block: Block): !void;
    fn insertInstBefore(_: auto, inst: Inst, before: Inst): !void;
    fn insertInstAfter(_: auto, inst: Inst, after: Inst): !void;
}

export class DataFlowGraph {
    blocks: PrimaryMap(Block, BlockData),
    insts: PrimaryMap(Inst, InstructionData),
    results: SecondaryMap(Inst, EntityList(Value)),
    values: PrimaryMap(Value, ValueData),
    value_lists: ListPool(Value),
    block_calls: PrimaryMap(BlockCall, BlockCallData),
    jump_tables: PrimaryMap(JumpTable, JumpTableData),
    exception_tables: PrimaryMap(ExceptionTable, ExceptionTableData),
    signatures: PrimaryMap(SigRef, Signature),
    ext_funcs: PrimaryMap(FuncRef, ExtFuncData),
    constants: ConstantPool,
    alias_regions: AliasRegionSet,
    user_stack_maps: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(UserStackMapEntry)),
    collect_debug_info_enabled: bool,
    values_labels: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(ValueLabelStart)),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): DataFlowGraph;
    fn deinit(_: auto);
    fn collectDebugInfo(_: auto);
    fn numBlocks(): usize;
    fn makeBlock(_: auto): !Block;
    fn blockParams(_: auto, block: Block): &[]Value;
    fn appendBlockParam(_: auto, block: Block, ty: Type): !Value;
    fn removeBlockParam(_: auto, val: Value): !void;
    fn makeInst(_: auto, data: InstructionData): !Inst;
    fn makeInstResults(_: auto, inst: Inst, ctrl_typevar: Type): !usize;
    fn appendResult(_: auto, inst: Inst, ty: Type): !Value;
    fn instResults(_: auto, inst: Inst): &[]Value;
    fn firstResult(_: auto, inst: Inst): Value;
    fn instArgs(_: auto, inst: Inst): &[]Value;
    fn valueType(val: Value): Type;
    fn valueDef(val: Value): ValueData;
    fn valueIsAlias(val: Value): bool;
    fn resolveAliases(val: Value): Value;
    fn changeToAlias(_: auto, val: Value, target: Value);
    fn blockCall(_: auto, block: Block, args: &[]BlockArg): !BlockCall;
    fn blockCallBlock(bc: BlockCall): Block;
    fn blockCallSetBlock(_: auto, bc: BlockCall, new_block: Block);
    fn blockCallArgs(bc: BlockCall): &[]BlockArg;
    fn blockCallAppendArg(_: auto, bc: BlockCall, arg: BlockArg): !void;
    fn instBranchDestinations(inst: Inst): &[]BlockCall;
    fn instBranchDestinationsMut(_: auto, inst: Inst): []BlockCall;
    fn collectInstValues(_: auto, inst: Inst, out: &mut std.ArrayListUnmanaged(Value), alloc: std.mem.Allocator): !void;
    fn overwriteInstValues(_: auto, inst: Inst, new_vals: &[]Value);
    fn appendUserStackMapEntry(_: auto, inst: Inst, entry: UserStackMapEntry): !void;
    fn userStackMapEntries(inst: Inst): &[]UserStackMapEntry;
    fn appendValueLabel(_: auto, val: Value, start: ValueLabelStart): !void;
    fn valueLabels(val: Value): &[]ValueLabelStart;
}

export class Function {
    name: ExternalName,
    signature: Signature,
    dfg: DataFlowGraph,
    layout: Layout,
    sized_stack_slots: PrimaryMap(StackSlot, StackSlotData),
    dynamic_stack_slots: PrimaryMap(DynamicStackSlot, DynamicStackSlotData),
    global_values: PrimaryMap(GlobalValue, GlobalValueData),
    srclocs: SecondaryMap(Inst, SourceLoc),
    base_srcloc: SourceLoc,
    allocator: std.mem.Allocator,
    fn init(name: ExternalName, signature: Signature, allocator: std.mem.Allocator): Function;
    fn withNameSignature(name: ExternalName, signature: Signature): Function;
    fn deinit(_: auto);
    fn createJumpTable(_: auto, data: JumpTableData): !JumpTable;
    fn createExceptionTable(_: auto, data: ExceptionTableData): !ExceptionTable;
    fn createSizedStackSlot(_: auto, data: StackSlotData): !StackSlot;
    fn createDynamicStackSlot(_: auto, data: DynamicStackSlotData): !DynamicStackSlot;
    fn importSignature(_: auto, sig: Signature): !SigRef;
    fn importFunction(_: auto, data: ExtFuncData): !FuncRef;
    fn createGlobalValue(_: auto, data: GlobalValueData): !GlobalValue;
    fn setSrcloc(_: auto, inst: Inst, loc: SourceLoc): !void;
    fn srcloc(inst: Inst): SourceLoc;
    fn collectBlockSuccessors(block: Block, out: &mut std.ArrayListUnmanaged(Block), alloc: std.mem.Allocator): !void;
    fn isBlockBasic(block: Block): bool;
}

export enum CursorPosKind {
    Nowhere = 0,
    AtInst = 1,
    AfterInst = 2,
    BeforeBlock = 3,
    BottomOfBlock = 4
}

export class FuncCursor {
    func: &mut Function,
    kind: CursorPosKind,
    block: PackedOption(Block),
    inst: PackedOption(Inst),
    srcloc: SourceLoc,
    fn new(func: &mut Function): FuncCursor;
    fn withSrcloc(_: auto, loc: SourceLoc): &mut FuncCursor;
    fn atBottom(_: auto, block: Block): &mut FuncCursor;
    fn atFirstInsertionPoint(_: auto, block: Block): &mut FuncCursor;
    fn atInst(_: auto, inst: Inst): &mut FuncCursor;
    fn afterInst(_: auto, inst: Inst): &mut FuncCursor;
    fn insertInst(_: auto, data: InstructionData, ctrl_typevar: Type): !Inst;
    fn emitImm(_: auto, op: Opcode, ty: Type, imm: i64): !Value;
    fn emitConst(_: auto, op: Opcode, ty: Type, c: Constant): !Value;
    fn emitUnary(_: auto, op: Opcode, ty: Type, x: Value): !Value;
    fn iconst(_: auto, ty: Type, imm: i64): !Value;
    fn f16const(_: auto, bits: u16): !Value;
    fn f32const(_: auto, bits: u32): !Value;
    fn f64const(_: auto, bits: u64): !Value;
    fn f128const(_: auto, c: Constant): !Value;
    fn vconst(_: auto, ty: Type, c: Constant): !Value;
    fn splat(_: auto, ty: Type, x: Value): !Value;
    fn uextend(_: auto, ty: Type, x: Value): !Value;
    fn stackAddr(_: auto, ty: Type, slot: StackSlot, offset: i32): !Value;
    fn load(_: auto, ty: Type, flags: MemFlagsData, addr: Value, offset: i32): !Value;
    fn store(_: auto, flags: MemFlagsData, val: Value, addr: Value, offset: i32): !Inst;
    fn jump(_: auto, target: Block, args: &[]BlockArg): !Inst;
}

export class Dfs {
    stack: std.ArrayListUnmanaged(DfsFrame),
    visited: EntitySet(Block),
    succ_buf: std.ArrayListUnmanaged(Block),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Dfs;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn postOrder(_: auto, func: &Function, out: &mut std.ArrayListUnmanaged(Block), out_alloc: std.mem.Allocator): !void;
}

export class SideEffects {
    instructions_added_to_blocks: std.ArrayListUnmanaged(Block),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): SideEffects;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn take(_: auto): SideEffects;
}

export class UseVarResult {
    value: Value,
    side_effects: SideEffects,
}

export fn emitZero(ty: Type, cur: &mut FuncCursor): !Value;
export class SSABuilder {
    variables: std.ArrayListUnmanaged(SecondaryMap(Block, PackedOption(Value))),
    stack_map_vars: EntitySet(Variable),
    stack_map_values: EntitySet(Value),
    ssa_blocks: SecondaryMap(Block, SSABlockData),
    calls: std.ArrayListUnmanaged(Call),
    results: std.ArrayListUnmanaged(Value),
    side_effects: SideEffects,
    visited: EntitySet(Block),
    variable_pool: ListPool(Variable),
    inst_pool: ListPool(Inst),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): SSABuilder;
    fn new(): SSABuilder;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn ensureVarMap(_: auto, v: Variable): !&mut SecondaryMap(Block, PackedOption(Value));
    fn defVar(_: auto, v: Variable, val: Value, block: Block): !void;
    fn markVarNeedsStackMap(_: auto, v: Variable): !void;
    fn stackMapValues(_: auto): &EntitySet(Value);
    fn stackMapValuesMut(_: auto): &mut EntitySet(Value);
    fn recordStackMapBinding(_: auto, v: Variable, val: Value): !void;
    fn useVar(_: auto, func: &mut Function, v: Variable, ty: Type, block: Block): !UseVarResult;
    fn useVarNonlocal(_: auto, func: &mut Function, v: Variable, ty: Type, start_block: Block): !void;
    fn findVar(_: auto, func: &mut Function, v: Variable, ty: Type, start_block: Block): !FindVarResult;
    fn declareBlock(_: auto, block: Block): !void;
    fn declareBlockPredecessor(_: auto, block: Block, inst: Inst): !void;
    fn removeBlockPredecessor(_: auto, block: Block, inst: Inst): !void;
    fn sealBlock(_: auto, block: Block, func: &mut Function): !SideEffects;
    fn sealAllBlocks(_: auto, func: &mut Function): !SideEffects;
    fn sealOneBlock(_: auto, block: Block, func: &mut Function): !void;
    fn beginPredecessorsLookup(_: auto, sentinel: Value, dest_block: Block): !void;
    fn finishPredecessorsLookup(_: auto, func: &mut Function, sentinel: Value, dest_block: Block): !Value;
    fn predecessors(_: auto, block: Block): &[]Inst;
    fn hasAnyPredecessors(_: auto, block: Block): bool;
    fn isSealed(block: Block): bool;
    fn runStateMachine(_: auto, func: &mut Function, v: Variable, ty: Type): !Value;
}

export enum SlotSize {
    Size8 = 0,
    Size16 = 1,
    Size32 = 2,
    Size64 = 3,
    Size128 = 4
}

export class Worklist {
    stack: std.ArrayListUnmanaged(u32),
    need_updates: std.AutoHashMapUnmanaged(u32, void),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Worklist;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn reserve(_: auto, cap: usize): !void;
    fn push(_: auto, block_index: u32): !void;
    fn pop(_: auto): u32?;
}

export class LivenessAnalysis {
    dfs: Dfs,
    post_order: std.ArrayListUnmanaged(Block),
    block_to_index: SecondaryMap(Block, u32),
    predecessors: std.ArrayListUnmanaged(std.ArrayListUnmanaged(u32)),
    worklist: Worklist,
    live_ins: std.ArrayListUnmanaged(std.AutoHashMapUnmanaged(u32, void)),
    live_outs: std.ArrayListUnmanaged(std.AutoHashMapUnmanaged(u32, void)),
    currently_live: std.AutoHashMapUnmanaged(u32, void),
    safepoints: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(Value)),
    live_across_any_safepoint: EntitySet(Value),
    succ_buf: std.ArrayListUnmanaged(Block),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): LivenessAnalysis;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn reserveCapacity(_: auto, func: &Function): !void;
    fn initializeBlockToIndexMap(_: auto): !void;
    fn initializePredecessorsMap(_: auto, func: &Function): !void;
    fn processDef(_: auto, func: &Function, val: Value);
    fn recordSafepoint(_: auto, func: &Function, inst: Inst): !void;
    fn processUse(_: auto, func: &Function, val: Value): !void;
    fn processBlock(_: auto, func: &mut Function, stack_map_values: &EntitySet(Value), block_index: usize, record_safepoints: RecordSafepoints): !void;
    fn run(_: auto, func: &mut Function, stack_map_values: &EntitySet(Value)): !void;
    fn safepointLiveValues(inst: Inst): (&[]Value)?;
}

export class SafepointSpiller {
    liveness: LivenessAnalysis,
    stack_slots: StackSlots,
    make_alias_region: MakeAliasRegionFn?,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): SafepointSpiller;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn run(_: auto, func: &mut Function, stack_map_values: &EntitySet(Value), pointer_type: Type): !void;
    fn rewriteDef(_: auto, pos: &mut FuncCursor, val: Value, pointer_type: Type): !void;
    fn rewriteSafepoint(_: auto, func: &mut Function, inst: Inst): !void;
    fn rewriteUse(_: auto, pos: &mut FuncCursor, val: &mut Value, pointer_type: Type): !bool;
    fn rewriteSafepointEdges(_: auto, func: &mut Function, block: Block, inst: Inst, pointer_type: Type): !void;
    fn rewrite(_: auto, func: &mut Function, pointer_type: Type): !void;
}

export enum BlockStatus {
    Empty = 0,
    Partial = 1,
    Filled = 2
}

export enum UseVariableErrorKind {
    UsedBeforeDeclared = 0
}

export class UseVariableError {
    kind: UseVariableErrorKind,
    variable: Variable,
    fn usedBeforeDeclared(v: Variable): UseVariableError;
}

export class TryUseVarResult {
    ok: bool,
    value: Value,
    err: UseVariableError,
}

export enum DefVariableErrorKind {
    TypeMismatch = 0,
    DefinedBeforeDeclared = 1
}

export class DefVariableError {
    kind: DefVariableErrorKind,
    variable: Variable,
    value: Value,
    fn typeMismatch(v: Variable, val: Value): DefVariableError;
    fn definedBeforeDeclared(v: Variable): DefVariableError;
}

export class TryDefVarResult {
    ok: bool,
    err: DefVariableError,
}

export class FunctionBuilderContext {
    ssa: SSABuilder,
    status: SecondaryMap(Block, BlockStatus),
    variables: PrimaryMap(Variable, Type),
    safepoints: SafepointSpiller,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): FunctionBuilderContext;
    fn new(): FunctionBuilderContext;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
}

export class FuncInstBuilder {
    builder: &mut FunctionBuilder,
    block: Block,
    fn new(builder: &mut FunctionBuilder, block: Block): FuncInstBuilder;
    fn dataFlowGraph(_: auto): &mut DataFlowGraph;
    fn build(_: auto, data: InstructionData, ctrl_typevar: Type): !Inst;
    fn buildAuxInst(_: auto, data: InstructionData, ctrl_typevar: Type): !Inst;
    fn buildImm(_: auto, op: Opcode, ty: Type, imm: i64): !Value;
    fn buildConst(_: auto, op: Opcode, ty: Type, c: Constant): !Value;
    fn buildUnary(_: auto, op: Opcode, ty: Type, x: Value): !Value;
    fn buildBinary(_: auto, op: Opcode, ty: Type, x: Value, y: Value): !Value;
    fn jump(_: auto, target: Block, args: &[]BlockArg): !Inst;
    fn brif(_: auto, cond: Value, b_then: Block, a_then: &[]BlockArg, b_else: Block, a_else: &[]BlockArg): !Inst;
    fn brTable(_: auto, x: Value, table: JumpTable): !Inst;
    fn return_(_: auto, rvals: &[]Value): !Inst;
    fn trap(_: auto, code: u16): !Inst;
    fn call(_: auto, func_ref: FuncRef, args: &[]Value): !Inst;
    fn callIndirect(_: auto, sig_ref: SigRef, callee: Value, args: &[]Value): !Inst;
    fn tryCall(_: auto, func_ref: FuncRef, args: &[]Value, exception: ExceptionTable): !Inst;
    fn tryCallIndirect(_: auto, callee: Value, args: &[]Value, exception: ExceptionTable): !Inst;
    fn iconst(_: auto, ty: Type, imm: i64): !Value;
    fn f16const(_: auto, bits: u16): !Value;
    fn f32const(_: auto, bits: u32): !Value;
    fn f64const(_: auto, bits: u64): !Value;
    fn f128const(_: auto, c: Constant): !Value;
    fn vconst(_: auto, ty: Type, c: Constant): !Value;
    fn splat(_: auto, ty: Type, x: Value): !Value;
    fn iadd(_: auto, x: Value, y: Value): !Value;
    fn isub(_: auto, x: Value, y: Value): !Value;
    fn imul(_: auto, x: Value, y: Value): !Value;
    fn iconcat(_: auto, lo: Value, hi: Value): !Value;
    fn uextend(_: auto, ty: Type, x: Value): !Value;
    fn sextend(_: auto, ty: Type, x: Value): !Value;
    fn ireduce(_: auto, ty: Type, x: Value): !Value;
    fn iaddImm(_: auto, x: Value, imm: i64): !Value;
    fn iaddImmS(_: auto, x: Value, imm: i64): !Value;
    fn icmp(_: auto, cond: IntCC, x: Value, y: Value): !Value;
    fn icmpImm(_: auto, cond: IntCC, x: Value, imm: i64): !Value;
    fn icmpImmU(_: auto, cond: IntCC, x: Value, imm: i64): !Value;
    fn icmpImmS(_: auto, cond: IntCC, x: Value, imm: i64): !Value;
    fn load(_: auto, ty: Type, flags: MemFlagsData, addr: Value, offset: i32): !Value;
    fn store(_: auto, flags: MemFlagsData, val: Value, addr: Value, offset: i32): !Inst;
    fn stackAddr(_: auto, ty: Type, slot: StackSlot, offset: i32): !Value;
    fn stackLoad(_: auto, ty: Type, slot: StackSlot, offset: i32): !Value;
    fn stackStore(_: auto, val: Value, slot: StackSlot, offset: i32): !Inst;
    fn nop(_: auto): !Inst;
}

export class FunctionBuilder {
    func: &mut Function,
    srcloc_val: SourceLoc,
    func_ctx: &mut FunctionBuilderContext,
    position: PackedOption(Block),
    fn new(func: &mut Function, func_ctx: &mut FunctionBuilderContext): FunctionBuilder;
    fn currentBlock(): Block?;
    fn setSrcloc(_: auto, loc: SourceLoc);
    fn srcloc(): SourceLoc;
    fn createBlock(_: auto): !Block;
    fn setColdBlock(_: auto, block: Block): !void;
    fn insertBlockAfter(_: auto, block: Block, after: Block): !void;
    fn switchToBlock(_: auto, block: Block);
    fn sealBlock(_: auto, block: Block): !void;
    fn sealAllBlocks(_: auto): !void;
    fn declareVar(_: auto, ty: Type): !Variable;
    fn declareVarNeedsStackMap(_: auto, v: Variable): !void;
    fn tryUseVar(_: auto, v: Variable): !TryUseVarResult;
    fn useVar(_: auto, v: Variable): !Value;
    fn tryDefVar(_: auto, v: Variable, val: Value): !TryDefVarResult;
    fn defVar(_: auto, v: Variable, val: Value): !void;
    fn setValLabel(_: auto, val: Value, label: ValueLabel): !void;
    fn declareValueNeedsStackMap(_: auto, val: Value): !void;
    fn createJumpTable(_: auto, data: JumpTableData): !JumpTable;
    fn createExceptionTable(_: auto, data: ExceptionTableData): !ExceptionTable;
    fn createSizedStackSlot(_: auto, data: StackSlotData): !StackSlot;
    fn createDynamicStackSlot(_: auto, data: DynamicStackSlotData): !DynamicStackSlot;
    fn importSignature(_: auto, sig: Signature): !SigRef;
    fn importFunction(_: auto, data: ExtFuncData): !FuncRef;
    fn createGlobalValue(_: auto, data: GlobalValueData): !GlobalValue;
    fn ins(_: auto): FuncInstBuilder;
    fn ensureInsertedBlock(_: auto): !void;
    fn cursor(_: auto): !FuncCursor;
    fn appendBlockParamsForFunctionParams(_: auto, block: Block): !void;
    fn appendBlockParamsForFunctionReturns(_: auto, block: Block): !void;
    fn makeStackMapAliasRegion(_: auto, cb: MakeAliasRegionFn);
    fn finalize(_: auto, frontend_config: TargetFrontendConfig): !void;
    fn blockParams(_: auto, block: Block): &[]Value;
    fn signature(_: auto, sigref: SigRef): (&Signature)?;
    fn appendBlockParam(_: auto, block: Block, ty: Type): !Value;
    fn instResults(_: auto, inst: Inst): &[]Value;
    fn changeJumpDestination(_: auto, inst: Inst, old_block: Block, new_block: Block): !void;
    fn isUnreachable(_: auto): bool;
    fn isPristine(block: Block): bool;
    fn isFilled(block: Block): bool;
    fn importLibCall3(_: auto, config: TargetFrontendConfig, lc: LibCall, p1: Type, ret_ty: Type): !FuncRef;
    fn callMemcpy(_: auto, config: TargetFrontendConfig, dest: Value, src: Value, size: Value): !void;
    fn callMemmove(_: auto, config: TargetFrontendConfig, dest: Value, source: Value, size: Value): !void;
    fn callMemset(_: auto, config: TargetFrontendConfig, buffer: Value, ch: Value, size: Value): !void;
    fn callMemcmp(_: auto, config: TargetFrontendConfig, left: Value, right: Value, size: Value): !Value;
    fn emitSmallMemoryCopy(_: auto, config: TargetFrontendConfig, dest: Value, src: Value, size: u64, dest_align: u8, src_align: u8, non_overlapping: bool, in_flags: MemFlagsData): !void;
    fn emitSmallMemset(_: auto, config: TargetFrontendConfig, buffer: Value, ch: u8, size: u64, buffer_align: u8, in_flags: MemFlagsData): !void;
    fn emitSmallMemoryCompare(_: auto, config: TargetFrontendConfig, int_cc: IntCC, left: Value, right: Value, size: u64, left_align: u8, right_align: u8, flags: MemFlagsData): !Value;
    fn fillCurrentBlock(_: auto): !void;
    fn declareSuccessor(_: auto, dest_block: Block, jump_inst: Inst): !void;
    fn handleSsaSideEffects(_: auto, side_effects: &SideEffects): !void;
}

export fn greatestDivisiblePowerOfTwo(size: u64): u64;
export class SwitchEntry {
    index: EntryIndex,
    block: Block,
}

export class ContiguousCaseRange {
    first_index: EntryIndex,
    blocks: std.ArrayListUnmanaged(Block),
    allocator: std.mem.Allocator,
    fn init(first_index: EntryIndex, allocator: std.mem.Allocator): ContiguousCaseRange;
    fn deinit(_: auto);
    fn singleBlock(): Block?;
}

export class Switch {
    cases: std.AutoHashMapUnmanaged(EntryIndex, Block),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Switch;
    fn new(): Switch;
    fn deinit(_: auto);
    fn setEntry(_: auto, index: EntryIndex, block: Block): !void;
    fn entries(_: auto): &std.AutoHashMapUnmanaged(EntryIndex, Block);
    fn len(): usize;
    fn isEmpty(): bool;
    fn collectContiguousCaseRanges(_: auto): !std.ArrayListUnmanaged(ContiguousCaseRange);
    fn buildSearchTree(bx: &mut FunctionBuilder, val: Value, otherwise: Block, ranges: &[]ContiguousCaseRange, allocator: std.mem.Allocator): !void;
    fn buildSearchBranches(bx: &mut FunctionBuilder, val: Value, otherwise: Block, ranges: &[]ContiguousCaseRange, allocator: std.mem.Allocator): !void;
    fn buildJumpTable(bx: &mut FunctionBuilder, val: Value, otherwise: Block, first_index: EntryIndex, blocks: &[]Block, allocator: std.mem.Allocator): !void;
    fn emit(_: auto, bx: &mut FunctionBuilder, val: Value, otherwise: Block): !void;
}

export fn icmpImmU128(bx: &mut FunctionBuilder, cond: IntCC, x: Value, y: u128): !Value;
