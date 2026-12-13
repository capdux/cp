// Type definitions for CP

export class Inst {
    raw: u32,
    fn new(i: usize): Inst;
    fn fromRaw(raw: u32): Inst;
    fn invalid(): Inst;
    fn index(): usize;
    fn isInvalid(): bool;
    fn isValid(): bool;
    fn next(): Inst;
    fn prev(): Inst;
    fn rawU32(): u32;
    fn eql(other: Inst): bool;
    fn lt(other: Inst): bool;
    fn le(other: Inst): bool;
    fn gt(other: Inst): bool;
    fn ge(other: Inst): bool;
    fn order(other: Inst): std.math.Order;
}

export class Block {
    raw: u32,
    fn new(i: usize): Block;
    fn fromRaw(raw: u32): Block;
    fn invalid(): Block;
    fn index(): usize;
    fn isInvalid(): bool;
    fn isValid(): bool;
    fn next(): Block;
    fn prev(): Block;
    fn rawU32(): u32;
    fn eql(other: Block): bool;
    fn lt(other: Block): bool;
    fn le(other: Block): bool;
    fn order(other: Block): std.math.Order;
}

export class InstRange {
    start: Inst,
    end: Inst,
    fn new(start: Inst, end: Inst): InstRange;
    fn empty(): InstRange;
    fn first(): Inst;
    fn last(): Inst;
    fn rest(): InstRange;
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(inst: Inst): bool;
    fn iter(): InstRangeIter;
    fn revIter(): InstRangeRevIter;
}

export class InstRangeIter {
    cur: u32,
    end: u32,
    fn next(_: auto): Inst?;
}

export class InstRangeRevIter {
    start: u32,
    cur: u32,
    fn next(_: auto): Inst?;
}

export fn TypedIndex(comptime Tag: type): type;
export fn u64Key(hi: u32, lo: u32): u64;
export fn repopulateList(comptime T: type, list: &mut std.ArrayListUnmanaged(T), alloc: std.mem.Allocator, len: usize, value: T): ![]T;
export enum RegClass {
    Int = 0,
    Float = 1,
    Vector = 2
}

export class PReg {
    bits: u8,
    fn new(hw_enc: usize, reg_class: RegClass): PReg;
    fn hwEnc(): usize;
    fn regClass(): RegClass;
    fn index(): usize;
    fn fromIndex(idx: usize): PReg;
    fn invalid(): PReg;
    fn isInvalid(): bool;
    fn isValid(): bool;
    fn asValid(): PReg?;
    fn eql(other: PReg): bool;
    fn lt(other: PReg): bool;
    fn order(other: PReg): std.math.Order;
    fn format(writer: auto): !void;
}

export class PRegSet {
    bits: [4]u64,
    fn empty(): PRegSet;
    fn fromMachineEnv(env: &MachineEnv): PRegSet;
    fn fromSlice(regs: &[]PReg): PRegSet;
    fn splitWord(reg: PReg): usize;
    fn splitBit(reg: PReg): u6;
    fn contains(reg: PReg): bool;
    fn with(reg: PReg): PRegSet;
    fn add(_: auto, reg: PReg);
    fn remove(_: auto, reg: PReg);
    fn unionFrom(_: auto, other: PRegSet);
    fn intersectFrom(_: auto, other: PRegSet);
    fn bitAnd(other: PRegSet): PRegSet;
    fn bitOr(other: PRegSet): PRegSet;
    fn invert(): PRegSet;
    fn isEmpty(regclass: RegClass): bool;
    fn isAllEmpty(): bool;
    fn len(): u32;
    fn maxPreg(): PReg?;
    fn addUpTo(_: auto, reg: PReg);
    fn eql(other: PRegSet): bool;
    fn iter(): PRegSetIter;
}

export class PRegSetIter {
    bits: [4]u64,
    cur: usize,
    fn next(_: auto): PReg?;
}

export class VReg {
    bits: u32,
    fn new(virt_reg: usize, reg_class: RegClass): VReg;
    fn vreg(): usize;
    fn regClass(): RegClass;
    fn invalid(): VReg;
    fn isInvalid(): bool;
    fn isValid(): bool;
    fn rawBits(): usize;
    fn fromBits(raw: u32): VReg;
    fn eql(other: VReg): bool;
    fn lt(other: VReg): bool;
    fn order(other: VReg): std.math.Order;
    fn format(writer: auto): !void;
}

export class SpillSlot {
    bits: u32,
    fn new(slot: usize): SpillSlot;
    fn index(): usize;
    fn plus(offset: usize): SpillSlot;
    fn invalid(): SpillSlot;
    fn isInvalid(): bool;
    fn isValid(): bool;
    fn eql(other: SpillSlot): bool;
    fn lt(other: SpillSlot): bool;
    fn format(writer: auto): !void;
}

export enum OperandConstraintTag {
    Any = 0,
    Reg = 1,
    Stack = 2,
    FixedReg = 3,
    Reuse = 4,
    Limit = 5
}

export enum OperandKind {
    Def = 0,
    Use = 1
}

export enum OperandPos {
    Early = 0,
    Late = 1
}

export class Operand {
    bits: u64,
    fn new(vr: VReg, c: OperandConstraint, k: OperandKind, p: OperandPos): Operand;
    fn regUse(vr: VReg): Operand;
    fn regUseAtEnd(vr: VReg): Operand;
    fn regDef(vr: VReg): Operand;
    fn regDefAtStart(vr: VReg): Operand;
    fn regTemp(vr: VReg): Operand;
    fn regReuseDef(vr: VReg, idx: usize): Operand;
    fn regFixedUse(vr: VReg, preg: PReg): Operand;
    fn regFixedDef(vr: VReg, preg: PReg): Operand;
    fn regFixedUseAtEnd(vr: VReg, preg: PReg): Operand;
    fn regFixedDefAtStart(vr: VReg, preg: PReg): Operand;
    fn anyUse(vr: VReg): Operand;
    fn anyDef(vr: VReg): Operand;
    fn stackUse(vr: VReg): Operand;
    fn stackDef(vr: VReg): Operand;
    fn fixedNonallocatable(preg: PReg): Operand;
    fn vreg(): VReg;
    fn regClass(): RegClass;
    fn kind(): OperandKind;
    fn pos(): OperandPos;
    fn constraint(): OperandConstraint;
    fn asFixedNonallocatable(): PReg?;
    fn rawBits(): u64;
    fn fromBits(raw: u64): Operand;
    fn eql(other: Operand): bool;
}

export enum AllocationKind {
    None = 0,
    Reg = 1,
    Stack = 2
}

export class Allocation {
    bits: u32,
    fn new(k: AllocationKind, idx: usize): Allocation;
    fn none(): Allocation;
    fn reg(preg: PReg): Allocation;
    fn stack(slot: SpillSlot): Allocation;
    fn kind(): AllocationKind;
    fn isNone(): bool;
    fn isSome(): bool;
    fn isReg(): bool;
    fn isStack(): bool;
    fn index(): usize;
    fn asReg(): PReg?;
    fn asStack(): SpillSlot?;
    fn rawBits(): u32;
    fn fromBits(raw: u32): Allocation;
    fn eql(other: Allocation): bool;
    fn lt(other: Allocation): bool;
    fn order(other: Allocation): std.math.Order;
}

export enum InstPosition {
    Before = 0,
    After = 1
}

export class ProgPoint {
    bits: u32,
    fn new(i: Inst, p: InstPosition): ProgPoint;
    fn before(i: Inst): ProgPoint;
    fn after(i: Inst): ProgPoint;
    fn inst(): Inst;
    fn pos(): InstPosition;
    fn next(): ProgPoint;
    fn prev(): ProgPoint;
    fn toIndex(): u32;
    fn fromIndex(idx: u32): ProgPoint;
    fn invalid(): ProgPoint;
    fn eql(other: ProgPoint): bool;
    fn lt(other: ProgPoint): bool;
    fn le(other: ProgPoint): bool;
    fn gt(other: ProgPoint): bool;
    fn ge(other: ProgPoint): bool;
    fn order(other: ProgPoint): std.math.Order;
}

export class Edit {
    src: Allocation,
    dst: Allocation,
    fn move(src: Allocation, dst: Allocation): Edit;
    fn eql(other: Edit): bool;
}

export class ProgPointEdit {
    pos: ProgPoint,
    edit: Edit,
}

export enum InstOrEditTag {
    Inst = 0,
    Edit = 1
}

export class OutputIter {
    edits: &[]ProgPointEdit,
    edit_idx: usize,
    inst_range: InstRange,
    fn next(_: auto): InstOrEdit?;
}

export class DebugValueLabel {
    vreg: VReg,
    start: Inst,
    end: Inst,
    label: u32,
}

export class DebugLocation {
    label: u32,
    start: ProgPoint,
    end: ProgPoint,
    alloc: Allocation,
}

export class MachineEnv {
    preferred_regs_by_class: [3]PRegSet,
    non_preferred_regs_by_class: [3]PRegSet,
    scratch_by_class: [3]PReg?,
    fixed_stack_slots: std.ArrayListUnmanaged(PReg),
    fn empty(): MachineEnv;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MachineEnv;
    fn isFixedStackSlot(preg: PReg): bool;
}

export class IonStats {
    livein_blocks: usize,
    livein_iterations: usize,
    initial_liverange_count: usize,
    merged_bundle_count: usize,
    process_bundle_count: usize,
    process_bundle_reg_probes: usize,
    process_bundle_reg_success: usize,
    evict_bundle_event: usize,
    evict_bundle_count: usize,
    splits: usize,
    splits_clobbers: usize,
    splits_hot_cold: usize,
    splits_conflicts: usize,
    splits_all: usize,
    final_liverange_count: usize,
    spill_bundle_count: usize,
    spill_bundle_reg_probes: usize,
    spill_bundle_reg_success: usize,
    blockparam_ins_count: usize,
    blockparam_outs_count: usize,
    halfmoves_count: usize,
    edits_count: usize,
}

export class Output {
    num_spillslots: usize,
    edits: std.ArrayListUnmanaged(ProgPointEdit),
    allocs: std.ArrayListUnmanaged(Allocation),
    inst_alloc_offsets: std.ArrayListUnmanaged(u32),
    debug_locations: std.ArrayListUnmanaged(DebugLocation),
    stats: IonStats,
    fn empty(): Output;
    fn clear(_: auto);
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn instAllocs(inst: Inst): &[]Allocation;
    fn blockInstsAndEdits(func: Function, block: Block): OutputIter;
}

export enum RegAllocErrorKind {
    None = 0,
    CritEdge = 1,
    SSA = 2,
    BB = 3,
    Branch = 4,
    EntryLivein = 5,
    DisallowedBranchArg = 6,
    TooManyLiveRegs = 7,
    TooManyOperands = 8,
    OutOfMemory = 9
}

export class RegAllocError {
    kind: RegAllocErrorKind,
    block_a: Block,
    block_b: Block,
    vreg: VReg,
    inst: Inst,
    fn ok(): RegAllocError;
    fn isOk(): bool;
    fn critEdge(pred: Block, succ: Block): RegAllocError;
    fn ssa(vreg: VReg, inst: Inst): RegAllocError;
    fn bb(block: Block): RegAllocError;
    fn branch(inst: Inst): RegAllocError;
    fn entryLivein(): RegAllocError;
    fn disallowedBranchArg(inst: Inst): RegAllocError;
    fn tooManyLiveRegs(): RegAllocError;
    fn tooManyOperands(): RegAllocError;
    fn outOfMemory(): RegAllocError;
}

export class RegAllocResult {
    output: Output,
    err: RegAllocError,
    fn ok(output: Output): RegAllocResult;
    fn fail(err: RegAllocError): RegAllocResult;
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum Algorithm {
    Ion = 0,
    Fastalloc = 1
}

export class RegallocOptions {
    verbose_log: bool,
    validate_ssa: bool,
    algorithm: Algorithm,
    fn default(): RegallocOptions;
    fn ion(): RegallocOptions;
    fn fastalloc(): RegallocOptions;
}

export class FunctionVTable {
    num_insts: &(&anyopaque) => usize,
    num_blocks: &(&anyopaque) => usize,
    entry_block: &(&anyopaque) => Block,
    block_insns: &(&anyopaque, Block) => InstRange,
    block_succs: &(&anyopaque, Block) => &[]Block,
    block_preds: &(&anyopaque, Block) => &[]Block,
    block_params: &(&anyopaque, Block) => &[]VReg,
    is_ret: &(&anyopaque, Inst) => bool,
    is_branch: &(&anyopaque, Inst) => bool,
    branch_blockparams: &(&anyopaque, Block, Inst, usize) => &[]VReg,
    inst_operands: &(&anyopaque, Inst) => &[]Operand,
    inst_clobbers: &(&anyopaque, Inst) => PRegSet,
    num_vregs: &(&anyopaque) => usize,
    debug_value_labels: &(&anyopaque) => &[]DebugValueLabel,
    spillslot_size: &(&anyopaque, RegClass) => usize,
    multi_spillslot_named_by_last_slot: &(&anyopaque) => bool,
    allow_multiple_vreg_defs: &(&anyopaque) => bool,
    is_block_cold: &(&anyopaque, Block) => bool,
}

export class Function {
    ctx: &anyopaque,
    vtable: &FunctionVTable,
    fn numInsts(): usize;
    fn numBlocks(): usize;
    fn entryBlock(): Block;
    fn blockInsns(block: Block): InstRange;
    fn blockSuccs(block: Block): &[]Block;
    fn blockPreds(block: Block): &[]Block;
    fn blockParams(block: Block): &[]VReg;
    fn isRet(insn: Inst): bool;
    fn isBranch(insn: Inst): bool;
    fn branchBlockparams(block: Block, insn: Inst, succ_idx: usize): &[]VReg;
    fn instOperands(insn: Inst): &[]Operand;
    fn instClobbers(insn: Inst): PRegSet;
    fn numVregs(): usize;
    fn debugValueLabels(): &[]DebugValueLabel;
    fn spillslotSize(regclass: RegClass): usize;
    fn multiSpillslotNamedByLastSlot(): bool;
    fn allowMultipleVregDefs(): bool;
    fn isBlockCold(block: Block): bool;
}

export enum AdaptiveMapMode {
    Small = 0,
    Large = 1
}

export class AdaptiveMap {
    mode: AdaptiveMapMode,
    small_len: u32,
    small_keys: [12]u32,
    small_values: [12]u64,
    large: std.AutoHashMapUnmanaged(u32, u64),
    fn init(): AdaptiveMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn clone(alloc: std.mem.Allocator): !AdaptiveMap;
    fn assignFrom(_: auto, alloc: std.mem.Allocator, other: &AdaptiveMap): !void;
    fn expandToLarge(_: auto, alloc: std.mem.Allocator): !void;
    fn getOrInsert(_: auto, alloc: std.mem.Allocator, key: u32): !&mut u64;
    fn getMut(_: auto, key: u32): (&mut u64)?;
    fn get(key: u32): u64?;
    fn isEmpty(): bool;
    fn isSmall(): bool;
}

export class WordEntry {
    word_idx: u32,
    bits: u64,
}

export class AdaptiveMapWordIter {
    map: &AdaptiveMap,
    small_pos: usize,
    large_iter: std.AutoHashMapUnmanaged(u32, u64).Iterator,
    is_large: bool,
    fn init(map: &AdaptiveMap): AdaptiveMapWordIter;
    fn next(_: auto): WordEntry?;
}

export class SetBitsIter {
    word: u64,
    fn init(word: u64): SetBitsIter;
    fn next(_: auto): usize?;
}

export class IndexSetIter {
    word_iter: AdaptiveMapWordIter,
    cur_word_idx: usize,
    cur_bits: SetBitsIter,
    fn init(set: &IndexSet): IndexSetIter;
    fn next(_: auto): usize?;
}

export class IndexSet {
    elems: AdaptiveMap,
    fn init(): IndexSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn clone(alloc: std.mem.Allocator): !IndexSet;
    fn assign(_: auto, alloc: std.mem.Allocator, other: &IndexSet): !void;
    fn set(_: auto, alloc: std.mem.Allocator, idx: usize, val: bool): !void;
    fn get(idx: usize): bool;
    fn unionWith(_: auto, alloc: std.mem.Allocator, other: &IndexSet): !bool;
    fn count(): usize;
    fn iter(_: auto): IndexSetIter;
    fn isSmall(): bool;
    fn isEmpty(): bool;
}

export fn calculatePostorder(alloc: std.mem.Allocator, func: Function, visited_scratch: &mut std.ArrayListUnmanaged(bool), out: &mut std.ArrayListUnmanaged(Block)): !RegAllocError;
export fn calculateDomTree(alloc: std.mem.Allocator, func: Function, post_ord: &[]Block, block_to_rpo_scratch: &mut std.ArrayListUnmanaged(u32?), out: &mut std.ArrayListUnmanaged(Block)): !void;
export fn dominates(idom: &[]Block, a: Block, b_in: Block): bool;
export class DomTree {
    idom: std.ArrayListUnmanaged(Block),
    rpo_scratch: std.ArrayListUnmanaged(u32?),
    fn init(): DomTree;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn compute(_: auto, alloc: std.mem.Allocator, func: Function, post_ord: &[]Block): !void;
    fn immediateDominator(block: Block): Block;
    fn dominatesBlock(a: Block, b: Block): bool;
}

export class CFGInfoCtx {
    visited: std.ArrayListUnmanaged(bool),
    backedge: std.ArrayListUnmanaged(u32),
    fn init(): CFGInfoCtx;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CFGInfo {
    postorder: std.ArrayListUnmanaged(Block),
    insn_block: std.ArrayListUnmanaged(Block),
    block_entry: std.ArrayListUnmanaged(ProgPoint),
    block_exit: std.ArrayListUnmanaged(ProgPoint),
    approx_loop_depth: std.ArrayListUnmanaged(u32),
    cold: std.ArrayListUnmanaged(bool),
    any_cold: bool,
    fn empty(): CFGInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn initFrom(_: auto, alloc: std.mem.Allocator, func: Function, ctx: &mut CFGInfoCtx): !RegAllocError;
    fn spillWeightLoopDepth(block: Block): u32;
}

export class MoveElem {
    src: Allocation,
    dst: Allocation,
    data: u32,
    fn init(src: Allocation, dst: Allocation, data: u32): MoveElem;
    fn eql(other: MoveElem): bool;
}

export class MoveVecWithScratch {
    moves: std.ArrayListUnmanaged(MoveElem),
    scratch_used: bool,
    fn init(): MoveVecWithScratch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn needsScratch(): bool;
    fn applyScratch(_: auto, scratch: Allocation);
}

export class ParallelMoves {
    parallel_moves: std.ArrayListUnmanaged(MoveElem),
    fn init(): ParallelMoves;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn add(_: auto, alloc: std.mem.Allocator, src: Allocation, dst: Allocation, data: u32): !void;
    fn isEmpty(): bool;
    fn sourcesOverlapDests(): bool;
    fn resolve(_: auto, alloc: std.mem.Allocator): !MoveVecWithScratch;
}

export class ScratchResolverCallbacks {
    ctx: &mut anyopaque,
    find_free_reg: &(&mut anyopaque) => Allocation?,
    get_stackslot: &(&mut anyopaque) => Allocation,
    is_stack_alloc: &(&mut anyopaque, Allocation) => bool,
    borrowed_scratch_reg: PReg,
}

export class MoveAndScratchResolver {
    cb: ScratchResolverCallbacks,
    fn init(cb: ScratchResolverCallbacks): MoveAndScratchResolver;
    fn isStackToStack(src: Allocation, dst: Allocation): bool;
    fn compute(_: auto, alloc: std.mem.Allocator, resolved: &mut MoveVecWithScratch): !std.ArrayListUnmanaged(MoveElem);
}

export fn validateSsa(alloc: std.mem.Allocator, func: Function, cfginfo: &CFGInfo): !RegAllocError;
export class LruNode {
    prev: u8,
    next: u8,
}

export class Lru {
    data: [64]LruNode,
    head: u8,
    regclass: RegClass,
    fn init(regclass: RegClass, regs: PRegSet): Lru;
    fn isEmpty(): bool;
    fn removeNode(_: auto, hw_enc: usize);
    fn insertBefore(_: auto, i: u8, j: u8);
    fn poke(_: auto, preg: PReg);
    fn pop(): PReg;
    fn last(allowed: PRegSet): PReg?;
}

export class Lrus {
    items: [3]Lru,
    fn init(int_regs: PRegSet, float_regs: PRegSet, vec_regs: PRegSet): Lrus;
    fn getMut(_: auto, rc: RegClass): &mut Lru;
    fn get(_: auto, rc: RegClass): &Lru;
}

export class VRegNode {
    next: u32,
    prev: u32,
    vreg: VReg,
}

export class VRegSet {
    items: std.ArrayListUnmanaged(VRegNode),
    head: u32,
    fn withCapacity(alloc: std.mem.Allocator, num_vregs: usize): !VRegSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, vr: VReg);
    fn remove(_: auto, vreg_num: usize);
    fn isEmpty(): bool;
    fn iter(): VRegSetIter;
}

export class VRegSetIter {
    curr_item: u32,
    head: u32,
    items: &[]VRegNode,
    fn next(_: auto): VReg?;
}

export enum ExclusiveOperandPos {
    EarlyOnly = 0,
    LateOnly = 1,
    Both = 2
}

export class FastEnv {
    alloc: std.mem.Allocator,
    func: Function,
    live_vregs: VRegSet,
    reused_input_to_reuse_op: std.ArrayListUnmanaged(usize),
    num_any_reg_ops: [3][3]i16,
    init_num_available_pregs: [3]i16,
    num_available_pregs: [3][3]i16,
    init_available_pregs: PRegSet,
    available_pregs: [2]PRegSet,
    allocatable_regs: PRegSet,
    preferred_victim: [3]PReg,
    vreg_to_live_inst_range: std.ArrayListUnmanaged(LiveRangeRecord),
    fixed_stack_slots: PRegSet,
    scratch_regs: [3]PReg?,
    dedicated_scratch_regs: [3]PReg?,
    vreg_allocs: std.ArrayListUnmanaged(Allocation),
    vreg_spillslots: std.ArrayListUnmanaged(SpillSlot),
    vreg_in_preg: [256]VReg,
    stack: FastStack,
    lrus: Lrus,
    allocs: FastAllocs,
    edits: std.ArrayListUnmanaged(ProgPointEdit),
    debug_locations: std.ArrayListUnmanaged(DebugLocation),
    stats: IonStats,
    fn init(alloc: std.mem.Allocator, func: Function, mach_env: &MachineEnv): !FastEnv;
    fn deinit(_: auto);
    fn isStack(a: Allocation): bool;
    fn getSpillSlot(_: auto, vr: VReg): SpillSlot;
    fn resetAvailablePregsAndScratchRegs(_: auto);
    fn evictVregInPreg(_: auto, inst: Inst, preg: PReg, pos: InstPosition): !RegAllocError;
    fn allocScratchReg(_: auto, inst: Inst, rc: RegClass, pos: InstPosition): !RegAllocError;
    fn addMove(_: auto, inst: Inst, src: Allocation, dst: Allocation, rc: RegClass, pos: InstPosition): !RegAllocError;
    fn moveIfDefPredBranch(_: auto, block: Block, pred: Block, vr: VReg, slot: SpillSlot): !RegAllocError;
    fn reserveRegForOperand(_: auto, op: Operand, op_idx: usize, preg: PReg): RegAllocError;
    fn allocdWithinConstraint(op: Operand, inst: Inst): bool;
    fn freeAlloc(_: auto, vr: VReg);
    fn selectSuitableRegInLru(op: Operand): PReg?;
    fn allocRegForOperand(_: auto, inst: Inst, op: Operand): !AllocOpResult;
    fn allocOperand(_: auto, inst: Inst, op: Operand, op_idx: usize): !AllocOpResult;
    fn processOperandAllocation(_: auto, inst: Inst, op: Operand, op_idx: usize): !RegAllocError;
    fn removeClobbersFromAvailablePregs(_: auto, clobbers: PRegSet);
    fn processBranch(_: auto, block: Block, inst: Inst): !RegAllocError;
    fn allocDefOp(_: auto, op_idx: usize, op: Operand, operands: &[]Operand, block: Block, inst: Inst): !RegAllocError;
    fn allocUse(_: auto, op_idx: usize, op: Operand, inst: Inst): !RegAllocError;
    fn allocInst(_: auto, block: Block, inst: Inst): !RegAllocError;
    fn reloadAtBegin(_: auto, block: Block): !RegAllocError;
    fn allocBlock(_: auto, block: Block): !RegAllocError;
    fn buildDebugInfo(_: auto): !void;
    fn run(_: auto): !RegAllocError;
    fn takeOutput(_: auto): Output;
}

export fn runFastalloc(alloc: std.mem.Allocator, func: Function, mach_env: &MachineEnv, verbose_log: bool, enable_ssa_checker: bool): !RegAllocResult;
export fn u128Key(d: u32, c: u32, b: u32, a: u32): u128;
export class CodeRange {
    start: ProgPoint,
    end: ProgPoint,
    fn init(s: ProgPoint, e: ProgPoint): CodeRange;
    fn singleton(pos: ProgPoint): CodeRange;
    fn isEmpty(): bool;
    fn contains(other: CodeRange): bool;
    fn containsPoint(pt: ProgPoint): bool;
    fn overlaps(other: CodeRange): bool;
    fn len(): usize;
    fn join(other: CodeRange): CodeRange;
    fn cmpOverlap(other: CodeRange): std.math.Order;
}

export class LiveRangeKey {
    start: u32,
    end: u32,
    fn fromRange(r: CodeRange): LiveRangeKey;
    fn toRange(): CodeRange;
    fn overlaps(other: LiveRangeKey): bool;
    fn cmpOverlap(other: LiveRangeKey): std.math.Order;
}

export class LiveBundleIndex {
    raw: u32,
    fn new(i: usize): LiveBundleIndex;
    fn invalid(): LiveBundleIndex;
    fn index(): usize;
    fn isValid(): bool;
    fn isInvalid(): bool;
    fn eql(other: LiveBundleIndex): bool;
}

export class LiveRangeIndex {
    raw: u32,
    fn new(i: usize): LiveRangeIndex;
    fn invalid(): LiveRangeIndex;
    fn index(): usize;
    fn isValid(): bool;
    fn isInvalid(): bool;
    fn eql(other: LiveRangeIndex): bool;
}

export class SpillSetIndex {
    raw: u32,
    fn new(i: usize): SpillSetIndex;
    fn invalid(): SpillSetIndex;
    fn index(): usize;
    fn isValid(): bool;
    fn isInvalid(): bool;
    fn eql(other: SpillSetIndex): bool;
}

export class VRegIndex {
    raw: u32,
    fn new(i: usize): VRegIndex;
    fn invalid(): VRegIndex;
    fn index(): usize;
    fn isValid(): bool;
    fn isInvalid(): bool;
    fn eql(other: VRegIndex): bool;
    fn lt(other: VRegIndex): bool;
}

export class PRegIndex {
    raw: u32,
    fn new(i: usize): PRegIndex;
    fn invalid(): PRegIndex;
    fn index(): usize;
    fn isValid(): bool;
    fn eql(other: PRegIndex): bool;
}

export class SpillSlotIndex {
    raw: u32,
    fn new(i: usize): SpillSlotIndex;
    fn invalid(): SpillSlotIndex;
    fn index(): usize;
    fn isValid(): bool;
    fn eql(other: SpillSlotIndex): bool;
}

export class SpillWeight {
    val: f32,
    fn zero(): SpillWeight;
    fn fromF32(x: f32): SpillWeight;
    fn toF32(): f32;
    fn toInt(): u32;
    fn toBits(): u16;
    fn fromBits(b: u16): SpillWeight;
    fn add(other: SpillWeight): SpillWeight;
}

export fn spillWeightFromConstraint(constraint: OperandConstraint, loop_depth: usize, is_def: bool): SpillWeight;
export class LiveRangeSetEntry {
    key: LiveRangeKey,
    val: LiveRangeIndex,
}

export class LiveRangeSet {
    entries: std.ArrayListUnmanaged(LiveRangeSetEntry),
    fn init(): LiveRangeSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn lowerBound(start_pt: u32): usize;
    fn containsOverlap(k: LiveRangeKey): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, k: LiveRangeKey, v: LiveRangeIndex): !bool;
    fn remove(_: auto, k: LiveRangeKey);
}

export class SpillSetRangeEntry {
    key: LiveRangeKey,
    val: SpillSetIndex,
}

export class SpillSetRanges {
    entries: std.ArrayListUnmanaged(SpillSetRangeEntry),
    fn init(): SpillSetRanges;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn lowerBound(start_pt: u32): usize;
    fn containsOverlap(k: LiveRangeKey): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, k: LiveRangeKey, v: SpillSetIndex): !bool;
}

export class LiveRangeListEntry {
    range: CodeRange,
    index: LiveRangeIndex,
}

export enum LiveRangeFlag {
    StartsAtDef = 1
}

export class Use {
    operand: Operand,
    pos: ProgPoint,
    slot: u16,
    weight: u16,
    fn init(operand: Operand, pos: ProgPoint, slot: u16): Use;
}

export class LiveRange {
    range: CodeRange,
    vreg: VRegIndex,
    bundle: LiveBundleIndex,
    uses_spill_weight_and_flags: u32,
    uses: std.ArrayListUnmanaged(Use),
    fn init(r: CodeRange): LiveRange;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setFlag(_: auto, flag: LiveRangeFlag);
    fn clearFlag(_: auto, flag: LiveRangeFlag);
    fn hasFlag(flag: LiveRangeFlag): bool;
    fn usesSpillWeight(): SpillWeight;
    fn setUsesSpillWeight(_: auto, w: SpillWeight);
}

export class LiveBundle {
    ranges: std.ArrayListUnmanaged(LiveRangeListEntry),
    spillset: SpillSetIndex,
    allocation: Allocation,
    prio: u32,
    spill_weight_and_props: u32,
    limit: u8?,
    fn init(): LiveBundle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setCachedSpillWeightAndProps(_: auto, spill_weight: u32, minimal: bool, fixed: bool, fixed_def: bool, stack: bool);
    fn cachedMinimal(): bool;
    fn cachedFixed(): bool;
    fn cachedFixedDef(): bool;
    fn cachedStack(): bool;
    fn setCachedFixed(_: auto);
    fn setCachedFixedDef(_: auto);
    fn setCachedStack(_: auto);
    fn cachedSpillWeight(): u32;
}

export class SpillSet {
    slot: SpillSlotIndex,
    hint: PReg,
    reg_class: RegClass,
    spill_bundle: LiveBundleIndex,
    required: bool,
    splits: u8,
    range: CodeRange,
}

export class VRegData {
    ranges: std.ArrayListUnmanaged(LiveRangeListEntry),
    blockparam: Block,
    reg_class: RegClass?,
    fn init(): VRegData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PRegData {
    allocations: LiveRangeSet,
    is_stack: bool,
    fn init(): PRegData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum FixedRegFixupLevel {
    Initial = 0,
    Secondary = 1
}

export class MultiFixedRegFixup {
    pos: ProgPoint,
    from_slot: u16,
    to_slot: u16,
    level: FixedRegFixupLevel,
    to_preg: PRegIndex,
    vreg: VRegIndex,
}

export class BlockparamOut {
    to_vreg: VRegIndex,
    to_block: Block,
    from_block: Block,
    from_vreg: VRegIndex,
    fn key(): u128;
}

export class BlockparamIn {
    from_block: Block,
    to_block: Block,
    to_vreg: VRegIndex,
    fn key(): u128;
}

export class SpillSlotData {
    ranges: SpillSetRanges,
    slots: u32,
    alloc: Allocation,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SpillSlotList {
    slots: std.ArrayListUnmanaged(SpillSlotIndex),
    probe_start: usize,
    fn init(): SpillSlotList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn nextIndex(idx: usize): usize;
}

export class PrioQueueEntry {
    prio: u32,
    bundle: LiveBundleIndex,
    hint: PReg,
    fn gt(other: PrioQueueEntry): bool;
}

export class PrioQueue {
    heap: std.ArrayListUnmanaged(PrioQueueEntry),
    fn init(): PrioQueue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, bundle: LiveBundleIndex, prio: usize, hint: PReg): !void;
    fn pop(_: auto): PrioQueueEntry?;
}

export enum InsertMovePrio {
    InEdgeMoves = 0,
    Regular = 1,
    MultiFixedRegInitial = 2,
    MultiFixedRegSecondary = 3,
    ReusedInput = 4,
    OutEdgeMoves = 5
}

export class PosWithPrio {
    prio: u32,
    pos: ProgPoint,
    fn key(): u64;
    fn eql(other: PosWithPrio): bool;
}

export class InsertedMove {
    pos_prio: PosWithPrio,
    from_alloc: Allocation,
    to_alloc: Allocation,
    to_vreg: VReg,
}

export class InsertedMoves {
    moves: std.ArrayListUnmanaged(InsertedMove),
    fn init(): InsertedMoves;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, pos: ProgPoint, prio: InsertMovePrio, from_alloc: Allocation, to_alloc: Allocation, to_vreg: VReg): !void;
}

export class IonEditEntry {
    pos_prio: PosWithPrio,
    edit: Edit,
}

export class IonEdits {
    edits: std.ArrayListUnmanaged(IonEditEntry),
    fn init(): IonEdits;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn add(_: auto, alloc: std.mem.Allocator, pos_prio: PosWithPrio, src: Allocation, dst: Allocation): !void;
    fn sort(_: auto);
}

export class RegTraversalCursor {
    first: PRegSetIter,
    second: PRegSetIter,
    fn init(registers: PRegSet, rc: RegClass, offset_hint: usize): RegTraversalCursor;
    fn next(_: auto): PReg?;
}

export class RegTraversalIter {
    is_fixed: bool,
    fixed: PReg?,
    use_hint: bool,
    hint: PReg?,
    preferred: RegTraversalCursor,
    non_preferred: RegTraversalCursor,
    limit: usize?,
    fn init(env: &MachineEnv, rc: RegClass, fixed: PReg?, hint: PReg?, offset: usize, limit: usize?): RegTraversalIter;
    fn next(_: auto): PReg?;
}

export enum RequirementTag {
    Any = 0,
    Register = 1,
    FixedReg = 2,
    Limit = 3,
    Stack = 4,
    FixedStack = 5
}

export enum RequirementConflictAtTag {
    StackToReg = 0,
    RegToStack = 1,
    Other = 2
}

export class RequirementConflictAt {
    kind: RequirementConflictAtTag,
    point: ProgPoint,
    fn shouldTrimEdgesAroundSplit(): bool;
    fn suggestedSplitPoint(): ProgPoint;
}

export class RequirementResult {
    ok: bool,
    req: Requirement,
    conflict: RequirementConflictAt,
}

export enum RedundantMoveStateTag {
    None = 0,
    Orig = 1,
    Copy = 2
}

export class RedundantMoveState {
    kind: RedundantMoveStateTag,
    orig_alloc: Allocation,
    vreg: VReg?,
}

export class RedundantMoveAction {
    elide: bool,
}

export class RedundantMoveEliminator {
    allocs: std.AutoHashMapUnmanaged(u32, RedundantMoveState),
    reverse_allocs: std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(u32)),
    fn init(): RedundantMoveEliminator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn clearAlloc(_: auto, a: Allocation);
    fn processMove(_: auto, alloc: std.mem.Allocator, src: Allocation, dst: Allocation, to_vreg: VReg?): !RedundantMoveAction;
}

export class IonCtx {
    cfginfo: CFGInfo,
    cfginfo_ctx: CFGInfoCtx,
    liveins: std.ArrayListUnmanaged(IndexSet),
    liveouts: std.ArrayListUnmanaged(IndexSet),
    blockparam_outs: std.ArrayListUnmanaged(BlockparamOut),
    blockparam_ins: std.ArrayListUnmanaged(BlockparamIn),
    ranges: std.ArrayListUnmanaged(LiveRange),
    bundles: std.ArrayListUnmanaged(LiveBundle),
    spillsets: std.ArrayListUnmanaged(SpillSet),
    vregs: std.ArrayListUnmanaged(VRegData),
    pregs: std.ArrayListUnmanaged(PRegData),
    allocation_queue: PrioQueue,
    spilled_bundles: std.ArrayListUnmanaged(LiveBundleIndex),
    spillslots: std.ArrayListUnmanaged(SpillSlotData),
    slots_by_class: [3]SpillSlotList,
    extra_spillslots_by_class: [3]std.ArrayListUnmanaged(Allocation),
    preferred_victim_by_class: [3]PReg,
    multi_fixed_reg_fixups: std.ArrayListUnmanaged(MultiFixedRegFixup),
    allocated_bundle_count: usize,
    annotations_enabled: bool,
    conflict_set: std.AutoHashMapUnmanaged(u32, void),
    scratch_conflicts: std.ArrayListUnmanaged(LiveBundleIndex),
    scratch_bundle: std.ArrayListUnmanaged(LiveBundleIndex),
    scratch_vreg_ranges: std.ArrayListUnmanaged(LiveRangeIndex),
    scratch_workqueue: std.ArrayListUnmanaged(Block),
    scratch_workqueue_set: std.AutoHashMapUnmanaged(u32, void),
    scratch_operand_rewrites: std.AutoHashMapUnmanaged(usize, Operand),
    scratch_removed_lrs: std.AutoHashMapUnmanaged(u32, void),
    scratch_removed_lrs_vregs: std.AutoHashMapUnmanaged(u32, void),
    output: Output,
    fn init(): IonCtx;
    fn reset(_: auto, alloc: std.mem.Allocator);
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRange(_: auto, alloc: std.mem.Allocator, r: CodeRange): !LiveRangeIndex;
    fn addBundle(_: auto, alloc: std.mem.Allocator): !LiveBundleIndex;
}

export class IonEnv {
    alloc: std.mem.Allocator,
    func: Function,
    env: &MachineEnv,
    ctx: &mut IonCtx,
    fn init(alloc: std.mem.Allocator, func: Function, env: &MachineEnv, ctx: &mut IonCtx): IonEnv;
    fn vreg(idx: VRegIndex): VReg;
    fn observeVregClass(_: auto, vr: VReg);
    fn isVregUsed(idx: VRegIndex): bool;
    fn isStartOfBlock(pos: ProgPoint): bool;
    fn isEndOfBlock(pos: ProgPoint): bool;
    fn getAlloc(inst: Inst, slot: usize): Allocation;
    fn setAlloc(_: auto, inst: Inst, slot: usize, a: Allocation);
    fn getAllocForRange(r: LiveRangeIndex): Allocation;
    fn requirementFromOperand(op: Operand): Requirement;
    fn computeRequirement(bundle: LiveBundleIndex): RequirementResult;
    fn mergeBundleRequirements(a: LiveBundleIndex, b: LiveBundleIndex): Requirement?;
    fn computeBundlePrio(bundle: LiveBundleIndex): u32;
    fn computeBundleLimit(bundle: LiveBundleIndex): u8?;
}

export fn createPregsAndVregs(env: &mut IonEnv): !void;
export fn addLiverangeToVreg(env: &mut IonEnv, vreg: VRegIndex, range_in: CodeRange): !LiveRangeIndex;
export fn insertUseIntoLiverange(env: &mut IonEnv, lr: LiveRangeIndex, u_in: Use): !void;
export fn findVregLiverangeForPos(env: &IonEnv, vreg: VRegIndex, pos: ProgPoint): LiveRangeIndex?;
export fn addLiverangeToPreg(env: &mut IonEnv, range: CodeRange, reg: PReg): !void;
export fn isLiveIn(env: &IonEnv, block: Block, vreg: VRegIndex): bool;
export fn computeLiveness(env: &mut IonEnv): !RegAllocError;
export fn buildLiveranges(env: &mut IonEnv): !RegAllocError;
export fn fixupMultiFixedVregs(env: &mut IonEnv): !void;
export fn mergeBundles(env: &mut IonEnv, src: LiveBundleIndex, dst: LiveBundleIndex): !bool;
export fn mergeVregBundles(env: &mut IonEnv): !void;
export fn queueBundles(env: &mut IonEnv): !void;
export enum AllocRegResultTag {
    Allocated = 0,
    Conflict = 1,
    ConflictWithFixed = 2,
    ConflictHighCost = 3
}

export class AllocRegResult {
    kind: AllocRegResultTag,
    alloc: Allocation,
    first_conflict: ProgPoint,
    fixed_max_cost: u32,
}

export fn minimalRangeForUse(u: Use): CodeRange;
export fn recomputeRangeProperties(env: &mut IonEnv, range: LiveRangeIndex);
export fn recomputeBundleProperties(env: &mut IonEnv, bundle: LiveBundleIndex);
export fn minimalBundle(env: &IonEnv, bundle: LiveBundleIndex): bool;
export fn bundleSpillWeight(env: &IonEnv, bundle: LiveBundleIndex): u32;
export fn maximumSpillWeightInBundleSet(env: &IonEnv, bundles: &[]LiveBundleIndex): u32;
export fn getOrCreateSpillBundle(env: &mut IonEnv, bundle: LiveBundleIndex, create_if_absent: bool): !LiveBundleIndex?;
export fn tryToAllocateBundleToReg(env: &mut IonEnv, bundle: LiveBundleIndex, reg: PRegIndex, max_allowable_cost: u32?, conflicts: &mut std.ArrayListUnmanaged(LiveBundleIndex)): !AllocRegResult;
export fn evictBundle(env: &mut IonEnv, bundle: LiveBundleIndex): !void;
export fn trySplitOffCold(env: &mut IonEnv, bundle: LiveBundleIndex, hint: PReg): !bool;
export fn splitIntoMinimalBundles(env: &mut IonEnv, bundle: LiveBundleIndex, hint: PReg): !void;
export fn splitAndRequeueBundle(env: &mut IonEnv, bundle: LiveBundleIndex, split_at_in: ProgPoint, hint: PReg, trim_ends_in: bool): !void;
export fn processBundle(env: &mut IonEnv, bundle: LiveBundleIndex, hint_in: PReg): !RegAllocError;
export fn processBundles(env: &mut IonEnv): !RegAllocError;
export fn tryAllocatingRegsForSpilledBundles(env: &mut IonEnv): !void;
export fn spillslotCanFitSpillset(env: &IonEnv, spillslot: SpillSlotIndex, spillset: SpillSetIndex): bool;
export fn allocateSpillsetToSpillslot(env: &mut IonEnv, spillset: SpillSetIndex, spillslot: SpillSlotIndex): !void;
export fn allocateSpillslot(env: &mut IonEnv, size: u32): Allocation;
export fn allocateSpillslots(env: &mut IonEnv): !void;
export fn formatIonStateSummary(env: &IonEnv, writer: auto): !void;
export fn applyAllocationsAndInsertMoves(env: &mut IonEnv): !InsertedMoves;
export fn resolveInsertedMoves(env: &mut IonEnv, inserted_moves: &mut InsertedMoves): !IonEdits;
export fn runIonWithCtx(alloc: std.mem.Allocator, func: Function, mach_env: &MachineEnv, ctx: &mut IonCtx, enable_annotations: bool, enable_ssa_checker: bool): !RegAllocError;
export fn runIon(alloc: std.mem.Allocator, func: Function, mach_env: &MachineEnv, enable_annotations: bool, enable_ssa_checker: bool): !RegAllocResult;
export enum CheckerErrorKind {
    MissingAllocation = 0,
    UnknownValueInAllocation = 1,
    ConflictedValueInAllocation = 2,
    IncorrectValuesInAllocation = 3,
    ConstraintViolated = 4,
    AllocationIsNotReg = 5,
    AllocationIsNotFixedReg = 6,
    AllocationIsNotReuse = 7,
    AllocationIsNotStack = 8,
    StackToStackMove = 9,
    AllocationOutsideLimit = 10
}

export class CheckerError {
    kind: CheckerErrorKind,
    inst: Inst,
    op: Operand,
    alloc: Allocation,
    expected_alloc: Allocation,
    src_alloc: Allocation,
    dst_alloc: Allocation,
    limit_max: usize,
}

export class CheckerErrors {
    errors: std.ArrayListUnmanaged(CheckerError),
    fn init(): CheckerErrors;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOk(): bool;
    fn len(): usize;
}

export class CheckerValue {
    is_universe: bool,
    vregs: std.AutoHashMapUnmanaged(u32, void),
    fn universe(): CheckerValue;
    fn empty(): CheckerValue;
    fn fromReg(alloc: std.mem.Allocator, reg: VReg): !CheckerValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CheckerValue;
    fn eql(other: &CheckerValue): bool;
    fn meetWith(_: auto, alloc: std.mem.Allocator, other: &CheckerValue): !void;
    fn removeVreg(_: auto, reg: VReg);
    fn copyVreg(_: auto, alloc: std.mem.Allocator, src: VReg, dst: VReg): !void;
    fn containsVreg(reg: VReg): bool;
}

export class CheckerState {
    is_top: bool,
    allocs: std.AutoHashMapUnmanaged(u32, CheckerValue),
    fn top(): CheckerState;
    fn initial(): CheckerState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !CheckerState;
    fn eql(other: &CheckerState): bool;
    fn becomeDefined(_: auto);
    fn getValue(a: Allocation): (&CheckerValue)?;
    fn setValue(_: auto, alloc: std.mem.Allocator, a: Allocation, val: CheckerValue): !void;
    fn removeValue(_: auto, alloc: std.mem.Allocator, a: Allocation);
    fn removeVreg(_: auto, reg: VReg);
    fn meetWith(_: auto, alloc: std.mem.Allocator, other: &CheckerState): !void;
}

export class VRegMove {
    dst: VReg,
    src: VReg,
}

export enum CheckerInstKind {
    Move = 0,
    ParallelMove = 1,
    Op = 2
}

export class CheckerInst {
    kind: CheckerInstKind,
    src: Allocation,
    dst: Allocation,
    inst: Inst,
    parallel_moves: std.ArrayListUnmanaged(VRegMove),
    operands: std.ArrayListUnmanaged(Operand),
    allocs: std.ArrayListUnmanaged(Allocation),
    clobbers: std.ArrayListUnmanaged(PReg),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Checker {
    alloc: std.mem.Allocator,
    func: Function,
    machine_env: &MachineEnv,
    stack_pregs: PRegSet,
    bb_in: std.ArrayListUnmanaged(CheckerState),
    bb_insts: std.ArrayListUnmanaged(std.ArrayListUnmanaged(CheckerInst)),
    edge_insts: std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(CheckerInst)),
    fn init(alloc: std.mem.Allocator, func: Function, machine_env: &MachineEnv): !Checker;
    fn deinit(_: auto);
    fn isStackAlloc(a: Allocation): bool;
    fn prepare(_: auto, out: &Output): !void;
    fn handleInst(_: auto, block: Block, inst: Inst, out: &Output): !void;
    fn handleEdit(_: auto, block: Block, edit: Edit): !void;
    fn updateState(_: auto, state: &mut CheckerState, ci: &CheckerInst): !void;
    fn checkConstraint(inst: Inst, op: Operand, a: Allocation, allocs: &[]Allocation): CheckerError?;
    fn checkInst(state: &CheckerState, pos: InstPosition, ci: &CheckerInst): CheckerError?;
    fn analyze(_: auto): !void;
    fn run(_: auto): !CheckerErrors;
}

export enum InstOpcode {
    Op = 0,
    Ret = 1,
    Branch = 2
}

export class InstData {
    op: InstOpcode,
    operands: std.ArrayListUnmanaged(Operand),
    clobbers: PRegSet,
    fn init(op: InstOpcode): InstData;
    fn branch(): InstData;
    fn ret(): InstData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !InstData;
    fn addOperand(_: auto, alloc: std.mem.Allocator, operand: Operand): !void;
    fn addClobber(_: auto, preg: PReg);
}

export class Func {
    insts: std.ArrayListUnmanaged(InstData),
    blocks: std.ArrayListUnmanaged(InstRange),
    block_preds: std.ArrayListUnmanaged(std.ArrayListUnmanaged(Block)),
    block_succs: std.ArrayListUnmanaged(std.ArrayListUnmanaged(Block)),
    block_params_in: std.ArrayListUnmanaged(std.ArrayListUnmanaged(VReg)),
    block_params_out: std.ArrayListUnmanaged(std.ArrayListUnmanaged(std.ArrayListUnmanaged(VReg))),
    num_vregs: usize,
    entry_block_id: Block,
    debug_value_labels: std.ArrayListUnmanaged(DebugValueLabel),
    cold_blocks: std.ArrayListUnmanaged(bool),
    spillslot_sizes: [3]usize,
    multi_spillslot_last: bool,
    allow_multi_defs: bool,
    fn init(): Func;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromFunction(alloc: std.mem.Allocator, f: Function): !Func;
    fn asFunction(_: auto): Function;
    fn formatText(writer: auto): !void;
}

export class FuncBuilder {
    alloc: std.mem.Allocator,
    func: Func,
    insts_per_block: std.ArrayListUnmanaged(std.ArrayListUnmanaged(InstData)),
    fn init(alloc: std.mem.Allocator): FuncBuilder;
    fn deinit(_: auto);
    fn newVreg(_: auto, rc: RegClass): VReg;
    fn addBlock(_: auto): !Block;
    fn setBlockCold(_: auto, block: Block, is_cold: bool);
    fn addEdge(_: auto, src: Block, dst: Block): !void;
    fn setBlockParamsIn(_: auto, block: Block, params: &[]VReg): !void;
    fn setBranchArgs(_: auto, block: Block, succ_idx: usize, args: &[]VReg): !void;
    fn addInst(_: auto, block: Block, data: InstData): !void;
    fn addOp(_: auto, block: Block, ops: &[]Operand, clobbers: PRegSet): !void;
    fn addBranch(_: auto, block: Block, ops: &[]Operand): !void;
    fn addRet(_: auto, block: Block, ops: &[]Operand): !void;
    fn addDebugLabel(_: auto, vr: VReg, start: Inst, end: Inst, label: u32): !void;
    fn finalize(_: auto): !Func;
}

export class MachineEnvBuilder {
    env: MachineEnv,
    fn init(): MachineEnvBuilder;
    fn addPreferred(_: auto, preg: PReg);
    fn addNonPreferred(_: auto, preg: PReg);
    fn setScratch(_: auto, rc: RegClass, preg: PReg);
    fn addFixedStackSlot(_: auto, alloc: std.mem.Allocator, preg: PReg): !void;
    fn standard(n_int_pref: usize, n_int_nonpref: usize, n_float_pref: usize, n_vec_pref: usize, with_scratch: bool): MachineEnv;
    fn build(_: auto): MachineEnv;
}

export class SerializableFunction {
    machine_env: MachineEnv,
    func: Func,
    fn capture(alloc: std.mem.Allocator, f: Function, env: &MachineEnv): !SerializableFunction;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asFunction(_: auto): Function;
}

export enum DeserializeErrorKind {
    None = 0,
    UnexpectedEof = 1,
    InvalidMagic = 2,
    UnsupportedVersion = 3,
    InvalidEnumTag = 4,
    InvalidData = 5,
    OutOfMemory = 6
}

export class DeserializeError {
    kind: DeserializeErrorKind,
    offset: usize,
    fn ok(): DeserializeError;
    fn isOk(): bool;
    fn fail(kind: DeserializeErrorKind, offset: usize): DeserializeError;
}

export class BinaryWriter {
    buf: std.ArrayListUnmanaged(u8),
    fn init(): BinaryWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn bytes(): &[]u8;
    fn writeU8(_: auto, alloc: std.mem.Allocator, v: u8): !void;
    fn writeBool(_: auto, alloc: std.mem.Allocator, v: bool): !void;
    fn writeU32(_: auto, alloc: std.mem.Allocator, v: u32): !void;
    fn writeU64(_: auto, alloc: std.mem.Allocator, v: u64): !void;
    fn writeSlice(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn writePRegSet(_: auto, alloc: std.mem.Allocator, set: PRegSet): !void;
    fn writeMachineEnv(_: auto, alloc: std.mem.Allocator, env: &MachineEnv): !void;
    fn writeFunc(_: auto, alloc: std.mem.Allocator, f: &Func): !void;
    fn writeOutput(_: auto, alloc: std.mem.Allocator, out: &Output): !void;
}

export class BinaryReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinaryReader;
    fn remaining(): usize;
    fn readU8(_: auto): u8?;
    fn readBool(_: auto): bool?;
    fn readU32(_: auto): u32?;
    fn readU64(_: auto): u64?;
    fn readPRegSet(_: auto): PRegSet?;
    fn readMachineEnv(_: auto, alloc: std.mem.Allocator): !struct { env: MachineEnv, err: DeserializeError };
    fn readFunc(_: auto, alloc: std.mem.Allocator): !struct { func: Func, err: DeserializeError };
}

export fn serializeFunction(alloc: std.mem.Allocator, sf: &SerializableFunction): !std.ArrayListUnmanaged(u8);
export fn deserializeFunction(alloc: std.mem.Allocator, bytes: &[]u8): !struct { sf: SerializableFunction, err: DeserializeError };
export fn formatPReg(preg: PReg, writer: auto): !void;
export fn formatPRegSet(set: PRegSet, writer: auto): !void;
export fn formatVReg(vr: VReg, writer: auto): !void;
export fn formatSpillSlot(slot: SpillSlot, writer: auto): !void;
export fn formatAllocation(a: Allocation, writer: auto): !void;
export fn formatOperandConstraint(c: OperandConstraint, writer: auto): !void;
export fn formatOperand(op: Operand, writer: auto): !void;
export fn formatProgPoint(pp: ProgPoint, writer: auto): !void;
export fn formatEdit(edit: Edit, writer: auto): !void;
export fn formatRegAllocError(err: RegAllocError, writer: auto): !void;
export fn formatCheckerError(err: CheckerError, writer: auto): !void;
export fn formatAllocatedFunction(func: Function, out: &Output, writer: auto): !void;
export fn formatIonStats(stats: IonStats, writer: auto): !void;
export enum MachineEnvValidationKind {
    Ok = 0,
    ScratchInPreferred = 1,
    ScratchInNonPreferred = 2,
    OverlapPreferredNonPreferred = 3,
    FixedStackSlotInAllocatable = 4,
    FixedStackSlotIsScratch = 5,
    WrongRegClassInBucket = 6
}

export class MachineEnvValidation {
    kind: MachineEnvValidationKind,
    offending_reg: PReg,
    reg_class: RegClass,
    fn isOk(): bool;
}

export fn validateMachineEnv(env: &MachineEnv): MachineEnvValidation;
export class OutputMetrics {
    num_spillslots: usize,
    total_edits: usize,
    reg_to_reg_moves: usize,
    spills: usize,
    reloads: usize,
    stack_to_stack_moves: usize,
    total_operand_allocs: usize,
    reg_operand_allocs: usize,
    stack_operand_allocs: usize,
    edits_sorted: bool,
}

export fn analyzeOutput(out: &Output, env: &MachineEnv): OutputMetrics;
export fn computeReversePostorder(alloc: std.mem.Allocator, func: Function): !std.ArrayListUnmanaged(Block);
export fn findLoopHeaders(alloc: std.mem.Allocator, func: Function): !std.ArrayListUnmanaged(Block);
export class DeterministicRng {
    state: u64,
    fn init(seed: u64): DeterministicRng;
    fn nextU64(_: auto): u64;
    fn nextRange(_: auto, max_exclusive: usize): usize;
    fn nextBool(_: auto, numerator: u64, denominator: u64): bool;
}

export class FuncGenOptions {
    num_blocks: usize,
    insts_per_block: usize,
    max_block_params: usize,
    include_clobbers: bool,
    include_fixed_regs: bool,
    include_reuse: bool,
    include_loops: bool,
    reg_classes: usize,
}

export fn generateDeterministicFunc(alloc: std.mem.Allocator, seed: u64, opts: FuncGenOptions): !Func;
export fn verifyParallelMovesEquivalence(alloc: std.mem.Allocator, moves: &[]MoveElem, scratch: Allocation): !bool;
export fn verifyDomTreeInvariants(alloc: std.mem.Allocator, func: Function): !bool;
export fn verifyAllocWithChecker(alloc: std.mem.Allocator, func: Function, mach_env: &MachineEnv, algo: Algorithm): !bool;
export fn run(alloc: std.mem.Allocator, func: Function, env: &MachineEnv, options: RegallocOptions): !RegAllocResult;
export fn runWithCtx(alloc: std.mem.Allocator, func: Function, env: &MachineEnv, options: RegallocOptions, ctx: &mut IonCtx): !RegAllocError;
export fn validateFunctionSsa(alloc: std.mem.Allocator, func: Function): !RegAllocError;
export fn checkOutput(alloc: std.mem.Allocator, func: Function, env: &MachineEnv, out: &Output): !CheckerErrors;
