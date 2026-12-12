// Source: crates.io/regalloc2@0.15.4 (https://github.com/bytecodealliance/regalloc2, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 13764 -> CP LOC: 11657 (84.7%)
//
// Backtracking (Ion) and single-pass (Fastalloc) SSA register allocator with parallel move
// resolution, dominator tree, CFG analysis, SSA validator, symbolic allocation checker,
// IR builder, and binary serializer.
//
// Ported from `crates.io/regalloc2@0.15.4`:
// - `entity_index.cp`:   `Inst`, `Block`, `InstRange`, `TypedIndex`, `u64Key`, `repopulateList`
// - `types.cp`:          `RegClass`, `PReg`, `PRegSet`, `VReg`, `SpillSlot`, `Operand`, `OperandConstraint`, `OperandKind`, `OperandPos`, `Allocation`, `AllocationKind`, `InstPosition`, `ProgPoint`, `Edit`, `ProgPointEdit`, `InstOrEdit`, `OutputIter`, `MachineEnv`, `Output`, `IonStats`, `RegAllocError`, `RegAllocResult`, `Algorithm`, `RegallocOptions`, `Function`, `FunctionVTable`
// - `indexset.cp`:       `IndexSet`, `AdaptiveMap`, `SetBitsIter`, `IndexSetIter`
// - `postorder.cp`:      `calculatePostorder`
// - `domtree.cp`:        `DomTree`, `calculateDomTree`, `dominates`
// - `cfg.cp`:            `CFGInfo`, `CFGInfoCtx`
// - `moves.cp`:          `MoveElem`, `MoveVecWithScratch`, `ParallelMoves`, `MoveAndScratchResolver`, `ScratchResolverCallbacks`
// - `ssa.cp`:            `validateSsa`
// - `fastalloc_lru.cp`:  `Lru`, `Lrus`, `VRegSet`, `ExclusiveOperandPos`
// - `fastalloc.cp`:      `FastEnv`, `runFastalloc`
// - `ion_data.cp`:       `CodeRange`, `LiveRangeKey`, `LiveRangeSet`, `SpillSetRanges`, `SpillWeight`, `LiveRange`, `LiveBundle`, `SpillSet`, `PrioQueue`, `RegTraversalIter`, `Requirement`, `RedundantMoveEliminator`, `IonCtx`, `IonEnv`
// - `ion_liveranges.cp`: `createPregsAndVregs`, `computeLiveness`, `buildLiveranges`, `fixupMultiFixedVregs`
// - `ion_merge.cp`:      `mergeBundles`, `mergeVregBundles`, `queueBundles`
// - `ion_process.cp`:    `processBundles`, `processBundle`, `tryToAllocateBundleToReg`, `evictBundle`, `splitAndRequeueBundle`, `splitIntoMinimalBundles`, `trySplitOffCold`
// - `ion_spill.cp`:      `tryAllocatingRegsForSpilledBundles`, `allocateSpillslots`, `allocateSpillslot`, `formatIonStateSummary`
// - `ion_moves.cp`:      `applyAllocationsAndInsertMoves`, `resolveInsertedMoves`
// - `ion_mod.cp`:        `runIon`, `runIonWithCtx`
// - `checker.cp`:        `Checker`, `CheckerErrors`, `CheckerError`, `CheckerErrorKind`, `CheckerState`, `CheckerValue`
// - `func_builder.cp`:   `InstOpcode`, `InstData`, `Func`, `FuncBuilder`, `MachineEnvBuilder`, `SerializableFunction`
// - `serialize.cp`:      `BinaryWriter`, `BinaryReader`, `serializeFunction`, `deserializeFunction`, `DeserializeError`
// - `display.cp`:        `formatPReg`, `formatPRegSet`, `formatVReg`, `formatSpillSlot`, `formatAllocation`, `formatOperand`, `formatProgPoint`, `formatEdit`, `formatRegAllocError`, `formatCheckerError`, `formatAllocatedFunction`, `formatIonStats`
// - `analysis.cp`:       `validateMachineEnv`, `analyzeOutput`, `computeReversePostorder`, `findLoopHeaders`
// - `fuzz_harnesses.cp`: `DeterministicRng`, `FuncGenOptions`, `generateDeterministicFunc`, `verifyParallelMovesEquivalence`, `verifyDomTreeInvariants`, `verifyAllocWithChecker`
// - `runner.cp`:         `run`, `runWithCtx`, `validateFunctionSsa`, `checkOutput`

export {
    INVALID_INDEX_U32,
    Inst,
    Block,
    InstRange,
    InstRangeIter,
    InstRangeRevIter,
    TypedIndex,
    u64Key,
    repopulateList,
} from "./entity_index.cp";

export {
    NUM_REG_CLASSES,
    RegClass,
    PReg,
    PRegSet,
    PRegSetIter,
    VReg,
    SpillSlot,
    OperandConstraintTag,
    OperandConstraint,
    OperandKind,
    OperandPos,
    Operand,
    AllocationKind,
    Allocation,
    InstPosition,
    ProgPoint,
    Edit,
    ProgPointEdit,
    InstOrEditTag,
    InstOrEdit,
    OutputIter,
    DebugValueLabel,
    DebugLocation,
    MachineEnv,
    IonStats,
    Output,
    RegAllocErrorKind,
    RegAllocError,
    RegAllocResult,
    Algorithm,
    RegallocOptions,
    FunctionVTable,
    Function,
} from "./types.cp";

export {
    SMALL_ELEMS,
    BITS_PER_WORD,
    AdaptiveMapMode,
    AdaptiveMap,
    WordEntry,
    AdaptiveMapWordIter,
    SetBitsIter,
    IndexSetIter,
    IndexSet,
} from "./indexset.cp";

export {
    calculatePostorder,
} from "./postorder.cp";

export {
    calculateDomTree,
    dominates,
    DomTree,
} from "./domtree.cp";

export {
    CFGInfoCtx,
    CFGInfo,
} from "./cfg.cp";

export {
    MoveElem,
    MoveVecWithScratch,
    ParallelMoves,
    ScratchResolverCallbacks,
    MoveAndScratchResolver,
} from "./moves.cp";

export {
    validateSsa,
} from "./ssa.cp";

export {
    LRU_NONE,
    LruNode,
    Lru,
    Lrus,
    VRegNode,
    VRegSet,
    VRegSetIter,
    ExclusiveOperandPos,
} from "./fastalloc_lru.cp";

export {
    FastEnv,
    runFastalloc,
} from "./fastalloc.cp";

export {
    u128Key,
    CodeRange,
    LiveRangeKey,
    LiveBundleIndex,
    LiveRangeIndex,
    SpillSetIndex,
    VRegIndex,
    PRegIndex,
    SpillSlotIndex,
    SpillWeight,
    spillWeightFromConstraint,
    LiveRangeSetEntry,
    LiveRangeSet,
    SpillSetRangeEntry,
    SpillSetRanges,
    LiveRangeListEntry,
    LiveRangeFlag,
    Use,
    LiveRange,
    LiveBundle,
    SpillSet,
    VRegData,
    PRegData,
    FixedRegFixupLevel,
    MultiFixedRegFixup,
    BlockparamOut,
    BlockparamIn,
    SpillSlotData,
    SpillSlotList,
    PrioQueueEntry,
    PrioQueue,
    InsertMovePrio,
    PosWithPrio,
    InsertedMove,
    InsertedMoves,
    IonEditEntry,
    IonEdits,
    RegTraversalCursor,
    RegTraversalIter,
    RequirementTag,
    Requirement,
    RequirementConflictAtTag,
    RequirementConflictAt,
    RequirementResult,
    RedundantMoveStateTag,
    RedundantMoveState,
    RedundantMoveAction,
    RedundantMoveEliminator,
    IonCtx,
    IonEnv,
} from "./ion_data.cp";

export {
    createPregsAndVregs,
    addLiverangeToVreg,
    insertUseIntoLiverange,
    findVregLiverangeForPos,
    addLiverangeToPreg,
    isLiveIn,
    computeLiveness,
    buildLiveranges,
    fixupMultiFixedVregs,
} from "./ion_liveranges.cp";

export {
    mergeBundles,
    mergeVregBundles,
    queueBundles,
} from "./ion_merge.cp";

export {
    AllocRegResultTag,
    AllocRegResult,
    minimalRangeForUse,
    recomputeRangeProperties,
    recomputeBundleProperties,
    minimalBundle,
    bundleSpillWeight,
    maximumSpillWeightInBundleSet,
    getOrCreateSpillBundle,
    tryToAllocateBundleToReg,
    evictBundle,
    trySplitOffCold,
    splitIntoMinimalBundles,
    splitAndRequeueBundle,
    processBundle,
    processBundles,
} from "./ion_process.cp";

export {
    tryAllocatingRegsForSpilledBundles,
    spillslotCanFitSpillset,
    allocateSpillsetToSpillslot,
    allocateSpillslot,
    allocateSpillslots,
    formatIonStateSummary,
} from "./ion_spill.cp";

export {
    applyAllocationsAndInsertMoves,
    resolveInsertedMoves,
} from "./ion_moves.cp";

export {
    runIonWithCtx,
    runIon,
} from "./ion_mod.cp";

export {
    CheckerErrorKind,
    CheckerError,
    CheckerErrors,
    CheckerValue,
    CheckerState,
    VRegMove,
    CheckerInstKind,
    CheckerInst,
    Checker,
} from "./checker.cp";

export {
    InstOpcode,
    InstData,
    Func,
    FUNC_VTABLE,
    FuncBuilder,
    MachineEnvBuilder,
    SerializableFunction,
} from "./func_builder.cp";

export {
    SERIALIZE_MAGIC,
    SERIALIZE_VERSION,
    DeserializeErrorKind,
    DeserializeError,
    BinaryWriter,
    BinaryReader,
    serializeFunction,
    deserializeFunction,
} from "./serialize.cp";

export {
    formatPReg,
    formatPRegSet,
    formatVReg,
    formatSpillSlot,
    formatAllocation,
    formatOperandConstraint,
    formatOperand,
    formatProgPoint,
    formatEdit,
    formatRegAllocError,
    formatCheckerError,
    formatAllocatedFunction,
    formatIonStats,
} from "./display.cp";

export {
    MachineEnvValidationKind,
    MachineEnvValidation,
    validateMachineEnv,
    OutputMetrics,
    analyzeOutput,
    computeReversePostorder,
    findLoopHeaders,
} from "./analysis.cp";

export {
    DeterministicRng,
    FuncGenOptions,
    generateDeterministicFunc,
    verifyParallelMovesEquivalence,
    verifyDomTreeInvariants,
    verifyAllocWithChecker,
} from "./fuzz_harnesses.cp";

export {
    run,
    runWithCtx,
    validateFunctionSsa,
    checkOutput,
} from "./runner.cp";
