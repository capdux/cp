// Source: crates.io/generator@0.8.13 (https://github.com/Xudong-Huang/generator-rs.git, MIT/Apache-2.0) | Upstream LOC: 4752 -> CP LOC: 3808 (80.1%)
//
// Stackful generator and coroutine runtime library ported 1:1 from `crates.io/generator@0.8.13`.
//
// Core modules:
// - `gen_impl.cp`: `Generator<A, T>`, `LocalGenerator<A, T>`, `Gn`, `DEFAULT_STACK_SIZE`, `GeneratorScheduler`
// - `scope.cp`: Lifetime-safe `Scope<A, T>` with `yieldWith`, `getYield`, `yieldValue`, `done`
// - `yield_ops.cp`: Standalone `yieldWith`, `getYield`, `yieldValue`, `yieldNow`, `done`, `coYieldWith`, `coGetYield`, `coSetPara`
// - `rt.cp`: `Context`, `ContextStack`, `GenError`, `PanicPayload`, `isGenerator`, `getLocalData`
// - `reg_context.cp`: `RegContext` register context switching abstraction
// - `arch_detail.cp` & `arch_targets.cp`: 10-target CPU ABI register layouts & call-frame initialization
// - `stack.cp`, `stack_overflow.cp`, `windows_bindings.cp`: Stack allocation, guard pages, sentinel usage tracking, and overflow guards

export {
    DEFAULT_STACK_SIZE,
    unlikely,
    GeneratorState,
    StepFn,
    Generator,
    LocalGenerator,
    Gn,
    GeneratorScheduler,
} from "./gen_impl.cp";

export {
    ScopeStatus,
    Scope,
} from "./scope.cp";

export {
    YieldOutcome,
    done,
    yieldWith,
    getYield,
    yieldValue,
    rawYieldNow,
    yieldNow,
    coYieldWith,
    coGetYield,
    coSetPara,
    assertInGenerator,
} from "./yield_ops.cp";

export {
    REF_IDLE,
    REF_ACTIVE,
    REF_CANCELLED,
    REF_STATE_MASK,
    GenError,
    GenError as Error,
    errorName,
    PanicPayload,
    Context,
    ContextStack,
    isGenerator,
    getLocalData,
    enterGeneratorFrame,
    leaveGeneratorFrame,
    activeGeneratorDepth,
    activeContextId,
} from "./rt.cp";

export {
    RegContext,
} from "./reg_context.cp";

export {
    TargetArch,
    CallingConvention,
    ArchAbiInfo,
    archAbiInfo,
    hostTargetArch,
    MAX_REG_SLOTS,
    Registers,
    computeInitialSp,
    initializeCallFrame,
    swapRegisters,
    GenInitTrampoline,
} from "./arch_detail.cp";

export {
    RegisterSlotSpec,
    ArchProfile,
    archProfile,
    ALL_TARGET_ARCHS,
    controlRegisterName,
    FrameValidationResult,
    validateCallFrame,
    buildCallFrameForArch,
} from "./arch_targets.cp";

export {
    DEFAULT_PAGE_SIZE,
    WORD_SIZE,
    STACK_SENTINEL_BYTE,
    STACK_SENTINEL_WORD,
    MIN_STACK_WORDS,
    DEFAULT_STACK_WORDS,
    SAMPLE_SENTINEL_WORDS,
    MemoryProtection,
    StackPlatform,
    VirtualMemoryRegion,
    alignUp,
    alignDown,
    pageSize,
    minStackSizeBytes,
    maxStackSizeBytes,
    normalizeStackBytes,
    OverflowFaultKind,
    OverflowEvent,
    OverflowHandler,
    initOverflowHandler,
    isOverflowHandlerInitialized,
    checkOverflowFault,
    overflowEventCount,
    StackUsage,
    SysStack,
    Stack,
    StackBox,
    StackFuncMeta,
    StackPool,
} from "./stack.cp";

export {
    UNIX_SIGSTKSZ,
    UnixSigInfo,
    AltSignalStack,
    OverflowDispatchResult,
    UnixOverflowGuard,
    WindowsOverflowGuard,
} from "./stack_overflow.cp";

export {
    WIN_MEM_COMMIT,
    WIN_MEM_RESERVE,
    WIN_MEM_RELEASE,
    WIN_PAGE_NOACCESS,
    WIN_PAGE_READWRITE,
    WIN_PAGE_GUARD,
    STATUS_ACCESS_VIOLATION,
    STATUS_STACK_OVERFLOW,
    STATUS_GUARD_PAGE_VIOLATION,
    EXCEPTION_CONTINUE_EXECUTION,
    EXCEPTION_CONTINUE_SEARCH,
    SystemInfo,
    MemoryBasicInformation,
    ExceptionRecord,
    M128A,
    WinContextX64,
    WinThreadStackLimits,
    ExceptionPointers,
    winMinStackBytes,
    winAlignStackBytes,
} from "./windows_bindings.cp";

export {
    RangeGenerator,
    MapGenerator,
    FilterGenerator,
    ChainGenerator,
    ZipPair,
    ZipGenerator,
    EnumeratedItem,
    EnumerateGenerator,
    GeneratorPipe,
    AbiAuditReport,
    auditAllTargetAbis,
    StackHealthSummary,
    inspectStackHealth,
    makeCounter5Generator,
} from "./combinators.cp";
