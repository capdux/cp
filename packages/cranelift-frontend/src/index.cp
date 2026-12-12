// Source: crates.io/cranelift-frontend@0.138.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 3394 -> CP LOC: 3822 (112.6%)
//
// Cranelift IR builder library (`cranelift-frontend@0.138.1`).
//
// Provides:
// - `Variable` entity handle and helpers (`variable.cp`)
// - Self-contained Cranelift IR types (`ir.cp`)
// - Braun et al. SSA construction with incomplete CFGs & block sealing (`ssa.cp`)
// - Backwards liveness analysis & GC safepoint stack-map spilling (`safepoints.cp`)
// - `FunctionBuilder`, `FunctionBuilderContext`, `FuncInstBuilder`, memory helpers (`frontend.cp`)
// - `Switch` lowering via binary search trees, branches, and jump tables (`switch.cp`)

export {
    Variable,
    variableNew,
    variableFromU32,
    variableIndex,
    variableAsU32,
    variableEql,
    formatVariable,
} from "./variable.cp";

export {
    Block,
    Value,
    Inst,
    JumpTable,
    ExceptionTable,
    StackSlot,
    DynamicStackSlot,
    SigRef,
    FuncRef,
    GlobalValue,
    Constant,
    AliasRegion,
    ValueLabel,
    BlockCall,
    TypeKind,
    TypeBounds,
    Type,
    INVALID,
    I8,
    I16,
    I32,
    I64,
    I128,
    F16,
    F32,
    F64,
    F128,
    I8X16,
    I16X8,
    I32X4,
    I64X2,
    F32X4,
    F64X2,
    IntCC,
    Opcode,
    SourceLoc,
    RelSourceLoc,
    CallConv,
    PointerWidth,
    TargetFrontendConfig,
    AbiParam,
    Signature,
    LibCall,
    ExternalNameTag,
    ExternalName,
    ExtFuncData,
    GlobalValueData,
    StackSlotKind,
    StackSlotData,
    DynamicStackSlotData,
    MemFlagsData,
    AliasRegionSet,
    UserStackMapEntry,
    ValueLabelStart,
    BlockArgKind,
    BlockArg,
    BlockCallData,
    JumpTableData,
    ExceptionTableItemKind,
    ExceptionTableItem,
    ExceptionTableData,
    ConstantPool,
    ValueDefKind,
    ValueData,
    InstructionData,
    Layout,
    DataFlowGraph,
    Function,
    CursorPosKind,
    FuncCursor,
    Dfs,
} from "./ir.cp";

export {
    SideEffects,
    UseVarResult,
    emitZero,
    SSABuilder,
} from "./ssa.cp";

export {
    SLOT_SIZE_LEN,
    SlotSize,
    MakeAliasRegionFn,
    Worklist,
    LivenessAnalysis,
    SafepointSpiller,
} from "./safepoints.cp";

export {
    BlockStatus,
    UseVariableErrorKind,
    UseVariableError,
    TryUseVarResult,
    DefVariableErrorKind,
    DefVariableError,
    TryDefVarResult,
    FunctionBuilderContext,
    FuncInstBuilder,
    FunctionBuilder,
    greatestDivisiblePowerOfTwo,
} from "./frontend.cp";

export {
    EntryIndex,
    SwitchEntry,
    ContiguousCaseRange,
    Switch,
    icmpImmU128,
} from "./switch.cp";
