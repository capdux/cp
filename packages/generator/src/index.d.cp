// Type definitions for CP

export fn unlikely(b: bool): bool;
export enum GeneratorState {
    Ready,
    Suspended,
    Running,
    Done,
    Cancelled
}

export class Generator {
    stack: Stack,
    ctx: Context,
    scope: Scope<A, T>,
    has_body: bool,
    body: (&mut Scope<A, T>) => bool,
    state: GeneratorState,
    is_local: bool,
    resume_count: usize,
    fn newWithStack(stack_size: usize, body: (&mut Scope<A, T>) => bool, is_local: bool): Generator<A, T>;
    fn uninitialized(stack_size: usize, is_local: bool, placeholder: (&mut Scope<A, T>) => bool): Generator<A, T>;
    fn deinit(_: auto);
    fn scopedInit(_: auto, body: (&mut Scope<A, T>) => bool);
    fn initCode(_: auto, body: (&mut Scope<A, T>) => bool);
    fn prefetch();
    fn setPara(_: auto, para: A);
    fn setLocalData(_: auto, data: usize);
    fn getLocalData(): usize;
    fn getPanicData(_: auto): PanicPayload;
    fn isDone(): bool;
    fn isLocal(): bool;
    fn stackUsage(): StackUsage;
    fn resumeGen(_: auto): T?;
    fn rawSend(_: auto, para: A?): T?;
    fn send(_: auto, para: A): T?;
    fn next(_: auto): T?;
    fn cancel(_: auto);
    fn collect(_: auto): []T;
    fn take(_: auto, limit: usize): []T;
    fn yieldFrom(_: auto, other: &mut Generator<A, T>): usize;
}

export class Gn {
    fn newScoped(body: StepFn): Generator<i64, i64>;
    fn newScopedOpt(stack_size: usize, body: StepFn): Generator<i64, i64>;
    fn newScopedLocal(body: StepFn): LocalGenerator;
    fn newScopedOptLocal(stack_size: usize, body: StepFn): LocalGenerator;
    fn new(body: StepFn): Generator<i64, i64>;
    fn newOpt(stack_size: usize, body: StepFn): Generator<i64, i64>;
    fn uninitialized(stack_size: usize): Generator<i64, i64>;
}

export class GeneratorScheduler {
    tasks: []LocalGenerator,
    total_steps: usize,
    completed_tasks: usize,
    fn new(): GeneratorScheduler;
    fn deinit(_: auto);
    fn spawn(_: auto, gen: Generator<i64, i64>): usize;
    fn stepRound(_: auto): []i64;
    fn runAll(_: auto): []i64;
    fn taskCount(): usize;
}

export enum ScopeStatus {
    Suspended,
    Completed,
    Cancelled,
    Faulted
}

export class Scope {
    para_slot: A?,
    yielded: []T,
    yield_cursor: usize,
    cancelled: bool,
    finished: bool,
    last_error: GenError?,
    yield_count: usize,
    step_index: usize,
    fn new(): Scope<A, T>;
    fn deinit(_: auto);
    fn yieldWith(_: auto, v: T);
    fn getYield(_: auto): A?;
    fn hasPendingPara(): bool;
    fn setPara(_: auto, para: A);
    fn clearPara(_: auto);
    fn yieldValue(_: auto, v: T): A?;
    fn yieldUnsafe(_: auto, v: T): A?;
    fn done(_: auto);
    fn markCancelled(_: auto);
    fn isCancelled(): bool;
    fn isFinished(): bool;
    fn bufferedCount(): usize;
    fn takeNextYield(_: auto): T?;
    fn nextStep(_: auto): usize;
    fn reset(_: auto);
    fn status(): ScopeStatus;
}

export class YieldOutcome {
    ok: bool,
    err: GenError?,
    received: A?,
    fn success(received: A?): YieldOutcome<A>;
    fn failure(err: GenError): YieldOutcome<A>;
}

export fn done(scope: &mut Scope<i64, i64>): GenError;
export fn yieldWith(scope: &mut Scope<i64, i64>, v: i64);
export fn getYield(scope: &mut Scope<i64, i64>): i64?;
export fn yieldValue(scope: &mut Scope<i64, i64>, v: i64): i64?;
export fn rawYieldNow(env: &mut ContextStack): GenError?;
export fn yieldNow(env: &mut ContextStack): GenError?;
export fn coYieldWith(env: &mut ContextStack, v: i64): GenError?;
export fn coGetYield(env: &mut ContextStack): i64?;
export fn coSetPara(env: &mut ContextStack, para: i64): bool;
export fn assertInGenerator(): GenError?;
export enum GenError {
    Done,
    Cancel,
    TypeErr,
    StackErr,
    ContextErr
}

export fn errorName(err: GenError): string;
export class PanicPayload {
    has_error: bool,
    kind: GenError,
    message: string,
    fn none(): PanicPayload;
    fn fromError(kind: GenError, msg: string): PanicPayload;
    fn isNone(): bool;
    fn isCancel(): bool;
    fn isDone(): bool;
    fn clear(_: auto);
}

export class Context {
    id: usize,
    regs: RegContext,
    parent_id: usize,
    child_id: usize,
    is_gen: bool,
    ref_state: usize,
    local_data: usize,
    err: PanicPayload,
    stack_guard_low: usize,
    stack_guard_high: usize,
    overflowed: bool,
    co_para_present: bool,
    co_para_value: i64,
    co_ret_present: bool,
    co_ret_value: i64,
    fn new(id: usize): Context;
    fn root(): Context;
    fn isGenerator(): bool;
    fn runState(): usize;
    fn isIdle(): bool;
    fn isActive(): bool;
    fn isCancelled(): bool;
    fn markYielded(_: auto);
    fn markResumed(_: auto);
    fn markCancelled(_: auto);
    fn setStackGuard(_: auto, low: usize, high: usize);
    fn isInStackGuard(addr: usize): bool;
    fn setLocalData(_: auto, data: usize);
    fn getLocalData(): usize;
    fn setCoPara(_: auto, value: i64);
    fn takeCoPara(_: auto): i64?;
    fn setCoRet(_: auto, value: i64);
    fn takeCoRet(_: auto): i64?;
    fn setError(_: auto, kind: GenError, msg: string);
    fn takeError(_: auto): PanicPayload;
}

export class ContextStack {
    frames: []Context,
    next_id: usize,
    fn new(): ContextStack;
    fn deinit(_: auto);
    fn depth(): usize;
    fn isGenerator(): bool;
    fn allocContextId(_: auto): usize;
    fn pushContext(_: auto, ctx: Context): usize;
    fn popContext(_: auto): Context?;
    fn top(): Context;
    fn updateTop(_: auto, ctx: Context);
    fn coCtxIndex(): usize?;
    fn getLocalData(): usize;
    fn coSetPara(_: auto, value: i64): bool;
    fn coGetYield(_: auto): i64?;
    fn coYieldWith(_: auto, value: i64): GenError?;
    fn clear(_: auto);
}

export fn isGenerator(): bool;
export fn getLocalData(): usize;
export fn enterGeneratorFrame(ctx_id: usize, local_data: usize);
export fn leaveGeneratorFrame(prev_id: usize, prev_local_data: usize);
export fn activeGeneratorDepth(): usize;
export fn activeContextId(): usize;
export class RegContext {
    regs: Registers,
    fn empty(): RegContext;
    fn emptyForArch(arch: TargetArch): RegContext;
    fn new(entry_pc: usize, arg0: usize, arg1: usize, stack: Stack): RegContext;
    fn prefetch();
    fn initWith(_: auto, entry_pc: usize, arg0: usize, arg1: usize, stack: Stack);
    fn swap(out_context: &mut RegContext, in_context: RegContext);
    fn load(to_context: RegContext);
    fn isInitialized(): bool;
    fn sp(): usize;
    fn pc(): usize;
    fn swapCount(): u64;
    fn reset(_: auto);
}

export enum TargetArch {
    X86_64Unix,
    X86_64Windows,
    AArch64Unix,
    AArch64Windows,
    ArmUnix,
    X86Unix,
    RiscV64Unix,
    LoongArch64Unix,
    Ppc64leUnix,
    S390xUnix
}

export enum CallingConvention {
    SysV64,
    Win64,
    Aapcs64,
    Aapcs32,
    CDecl32,
    RiscV64Lp64d,
    LoongArch64Lp64d,
    Ppc64ElfV2,
    S390xElf
}

export class ArchAbiInfo {
    arch: TargetArch,
    name: string,
    calling_conv: CallingConvention,
    stack_alignment: usize,
    red_zone_bytes: usize,
    word_bytes: usize,
    register_count: usize,
    sp_index: usize,
    pc_index: usize,
    fp_index: usize,
    arg0_index: usize,
    arg1_index: usize,
}

export fn archAbiInfo(arch: TargetArch): ArchAbiInfo;
export fn hostTargetArch(): TargetArch;
export class Registers {
    gpr: [36]usize,
    arch: TargetArch,
    swap_generation: u64,
    initialized: bool,
    fn new(): Registers;
    fn forArch(arch: TargetArch): Registers;
    fn sp(): usize;
    fn setSp(_: auto, val: usize);
    fn pc(): usize;
    fn setPc(_: auto, val: usize);
    fn fp(): usize;
    fn setFp(_: auto, val: usize);
    fn arg0(): usize;
    fn arg1(): usize;
    fn prefetch();
    fn clear(_: auto);
    fn isStackAligned(): bool;
}

export fn computeInitialSp(stack: Stack, arch: TargetArch): usize;
export fn initializeCallFrame(regs: &mut Registers, entry_pc: usize, arg0: usize, arg1: usize, stack: Stack);
export fn swapRegisters(out_regs: &mut Registers, in_regs: Registers);
export class GenInitTrampoline {
    entry_id: usize,
    context_id: usize,
    body_id: usize,
    arch: TargetArch,
    fn create(entry_id: usize, context_id: usize, body_id: usize): GenInitTrampoline;
    fn bindToRegisters(regs: &mut Registers, stack: Stack);
}

export class RegisterSlotSpec {
    index: usize,
    name: string,
    callee_saved: bool,
    role: string,
}

export class ArchProfile {
    info: ArchAbiInfo,
    has_link_register: bool,
    has_teb_stack_limits: bool,
    saves_fp_registers: bool,
    min_frame_bytes: usize,
}

export fn archProfile(arch: TargetArch): ArchProfile;
export fn controlRegisterName(arch: TargetArch, slot: usize): string;
export class FrameValidationResult {
    valid: bool,
    sp_aligned: bool,
    sp_in_bounds: bool,
    pc_nonzero: bool,
    teb_populated: bool,
}

export fn validateCallFrame(regs: Registers, stack: Stack): FrameValidationResult;
export fn buildCallFrameForArch(arch: TargetArch, entry_pc: usize, arg0: usize, arg1: usize, stack: Stack): Registers;
export enum MemoryProtection {
    NoAccess,
    ReadOnly,
    ReadWrite,
    ReadExecute,
    ReadWriteExecute,
    GuardReadWrite
}

export enum StackPlatform {
    UnixMmap,
    WindowsVirtualAlloc,
    PortableHeap
}

export class VirtualMemoryRegion {
    base_offset: usize,
    total_bytes: usize,
    guard_bytes: usize,
    usable_bytes: usize,
    protection: MemoryProtection,
    platform: StackPlatform,
    guard_armed: bool,
    fn create(usable_bytes: usize, page_size: usize, platform: StackPlatform): VirtualMemoryRegion;
    fn topOffset(): usize;
    fn bottomOffset(): usize;
    fn guardStart(): usize;
    fn guardEnd(): usize;
    fn isInGuardPage(addr: usize): bool;
    fn isInUsableRange(addr: usize): bool;
    fn disarmGuard(_: auto);
    fn armGuard(_: auto);
}

export fn alignUp(value: usize, alignment: usize): usize;
export fn alignDown(value: usize, alignment: usize): usize;
export fn pageSize(): usize;
export fn minStackSizeBytes(): usize;
export fn maxStackSizeBytes(): usize;
export fn normalizeStackBytes(requested: usize): usize;
export enum OverflowFaultKind {
    None,
    GuardPageViolation,
    StackLimitExceeded,
    UnmappedAccess
}

export class OverflowEvent {
    kind: OverflowFaultKind,
    fault_address: usize,
    guard_low: usize,
    guard_high: usize,
    stack_total_words: usize,
    recovered: bool,
    fn none(): OverflowEvent;
    fn guardViolation(fault_addr: usize, guard_low: usize, guard_high: usize, total_words: usize): OverflowEvent;
    fn isOverflow(): bool;
}

export class OverflowHandler {
    initialized: bool,
    alt_stack_size: usize,
    overflow_count: usize,
    last_event: OverflowEvent,
    fn new(): OverflowHandler;
    fn initOnce(_: auto);
    fn checkFault(_: auto, fault_addr: usize, guard_low: usize, guard_high: usize, total_words: usize): bool;
    fn reset(_: auto);
}

export fn initOverflowHandler();
export fn isOverflowHandlerInitialized(): bool;
export fn checkOverflowFault(fault_addr: usize, guard_low: usize, guard_high: usize, total_words: usize): bool;
export fn overflowEventCount(): usize;
export class StackUsage {
    total_words: usize,
    used_words: usize,
    exact: bool,
    fn totalBytes(): usize;
    fn usedBytes(): usize;
    fn freeWords(): usize;
    fn usagePercent(): usize;
}

export class SysStack {
    words: []usize,
    region: VirtualMemoryRegion,
    requested_words: usize,
    exact_tracking: bool,
    fn allocate(size_words: usize): SysStack;
    fn deinit(_: auto);
    fn lenWords(): usize;
    fn lenBytes(): usize;
    fn bottom(): usize;
    fn top(): usize;
    fn guardRange(): [2]usize;
    fn touchFromTop(_: auto, count_words: usize);
    fn writeWord(_: auto, index: usize, value: usize): bool;
    fn readWord(index: usize): usize?;
    fn measureUsage(): StackUsage;
    fn isBottomSentinelIntact(): bool;
}

export class Stack {
    sys: SysStack,
    used_top_words: usize,
    overflowed: bool,
    fn new(size_words: usize): Stack;
    fn withDefaultSize(): Stack;
    fn deinit(_: auto);
    fn size(): usize;
    fn remainingWords(): usize;
    fn top(): usize;
    fn bottom(): usize;
    fn currentSp(): usize;
    fn guard(): [2]usize;
    fn allocTopWords(_: auto, words: usize): usize?;
    fn resetTop(_: auto);
    fn usage(): StackUsage;
    fn isExactTracking(): bool;
    fn checkIntegrity(): bool;
}

export class StackBox {
    value: T,
    stack_slot: usize,
    alive: bool,
    fn new(val: T, slot_idx: usize): StackBox<T>;
    fn isAlive(): bool;
    fn slot(): usize;
    fn invalidate(_: auto);
}

export class StackFuncMeta {
    name: string,
    frame_words: usize,
    is_scoped: bool,
    is_local: bool,
    fn create(name: string, frame_words: usize, is_scoped: bool, is_local: bool): StackFuncMeta;
}

export class StackPool {
    cached: []Stack,
    max_cached: usize,
    default_words: usize,
    hits: usize,
    misses: usize,
    fn new(max_cached: usize, default_words: usize): StackPool;
    fn deinit(_: auto);
    fn acquire(_: auto): Stack;
    fn release(_: auto, stack: Stack);
    fn cachedCount(): usize;
}

export class UnixSigInfo {
    si_signo: i32,
    si_errno: i32,
    si_code: i32,
    si_addr: usize,
    fn segfault(addr: usize): UnixSigInfo;
    fn busError(addr: usize): UnixSigInfo;
    fn isMemoryFault(): bool;
}

export class AltSignalStack {
    base_addr: usize,
    size_bytes: usize,
    flags: i32,
    installed: bool,
    fn create(size_bytes: usize): AltSignalStack;
    fn disable(_: auto);
    fn isInstalled(): bool;
}

export class OverflowDispatchResult {
    handled: bool,
    disposition: i32,
    event: OverflowEvent,
    delivered_error: GenError?,
    fn unhandled(): OverflowDispatchResult;
    fn recovered(event: OverflowEvent): OverflowDispatchResult;
}

export class UnixOverflowGuard {
    alt_stack: AltSignalStack,
    sigsegv_installed: bool,
    sigbus_installed: bool,
    handled_count: usize,
    fn install(): UnixOverflowGuard;
    fn handleSignal(_: auto, info: UnixSigInfo, ctx: &mut Context): OverflowDispatchResult;
    fn isReady(): bool;
}

export class WindowsOverflowGuard {
    veh_registered: bool,
    guarantee_stack_bytes: usize,
    handled_count: usize,
    fn install(): WindowsOverflowGuard;
    fn handleException(_: auto, ptrs: &mut ExceptionPointers, ctx: &mut Context, limits: WinThreadStackLimits): OverflowDispatchResult;
    fn uninstall(_: auto);
}

export class SystemInfo {
    processor_architecture: u16,
    reserved: u16,
    page_size: u32,
    minimum_application_address: usize,
    maximum_application_address: usize,
    active_processor_mask: usize,
    number_of_processors: u32,
    processor_type: u32,
    allocation_granularity: u32,
    processor_level: u16,
    processor_revision: u16,
    fn defaultX64(): SystemInfo;
    fn defaultArm64(): SystemInfo;
    fn pageSizeBytes(): usize;
    fn allocationGranularityBytes(): usize;
}

export class MemoryBasicInformation {
    base_address: usize,
    allocation_base: usize,
    allocation_protect: u32,
    partition_id: u16,
    region_size: usize,
    state: u32,
    protect: u32,
    mem_type: u32,
    fn empty(): MemoryBasicInformation;
    fn isCommitted(): bool;
    fn isGuardPage(): bool;
    fn isReadableWritable(): bool;
}

export class ExceptionRecord {
    exception_code: u32,
    exception_flags: u32,
    exception_address: usize,
    number_parameters: u32,
    exception_information: [15]usize,
    fn new(code: u32, addr: usize): ExceptionRecord;
    fn accessViolation(addr: usize, is_write: bool, target_addr: usize): ExceptionRecord;
    fn stackOverflow(addr: usize, fault_sp: usize): ExceptionRecord;
    fn guardPageViolation(addr: usize, fault_addr: usize): ExceptionRecord;
    fn isStackFault(): bool;
    fn faultingAddress(): usize;
}

export class M128A {
    low: u64,
    high: i64,
    fn zero(): M128A;
}

export class WinContextX64 {
    context_flags: u32,
    mx_csr: u32,
    eflags: u32,
    rax: u64,
    rcx: u64,
    rdx: u64,
    rbx: u64,
    rsp: u64,
    rbp: u64,
    rsi: u64,
    rdi: u64,
    r8: u64,
    r9: u64,
    r10: u64,
    r11: u64,
    r12: u64,
    r13: u64,
    r14: u64,
    r15: u64,
    rip: u64,
    xmm6: M128A,
    xmm7: M128A,
    xmm8: M128A,
    xmm9: M128A,
    xmm10: M128A,
    xmm11: M128A,
    xmm12: M128A,
    xmm13: M128A,
    xmm14: M128A,
    xmm15: M128A,
    fn zeroed(): WinContextX64;
    fn redirectToHandler(_: auto, handler_rip: u64, safe_rsp: u64, err_code: u64);
}

export class WinThreadStackLimits {
    stack_base: usize,
    stack_limit: usize,
    deallocation_stack: usize,
    fiber_data: usize,
    fn new(stack_base: usize, stack_limit: usize, deallocation_stack: usize): WinThreadStackLimits;
    fn committedBytes(): usize;
    fn reservedBytes(): usize;
    fn containsAddress(addr: usize): bool;
    fn isInCommittedRange(addr: usize): bool;
}

export class ExceptionPointers {
    record: ExceptionRecord,
    context: WinContextX64,
    fn create(record: ExceptionRecord, context: WinContextX64): ExceptionPointers;
}

export fn winMinStackBytes(): usize;
export fn winAlignStackBytes(requested: usize): usize;
export class RangeGenerator {
    current: i64,
    end: i64,
    step: i64,
    exhausted: bool,
    fn new(start: i64, end: i64, step: i64): RangeGenerator;
    fn next(_: auto): i64?;
    fn isDone(): bool;
    fn remaining(): usize;
    fn collect(_: auto): []i64;
}

export class MapGenerator {
    inner: Generator<A, i64>,
    mapper: (i64) => i64,
    fn new(inner: Generator<A, i64>, mapper: (i64) => i64): MapGenerator<A>;
    fn deinit(_: auto);
    fn next(_: auto): i64?;
    fn isDone(): bool;
    fn collect(_: auto): []i64;
}

export class FilterGenerator {
    inner: Generator<A, i64>,
    predicate: (i64) => bool,
    skipped: usize,
    fn new(inner: Generator<A, i64>, predicate: (i64) => bool): FilterGenerator<A>;
    fn deinit(_: auto);
    fn next(_: auto): i64?;
    fn isDone(): bool;
    fn collect(_: auto): []i64;
}

export class ChainGenerator {
    first: Generator<A, T>,
    second: Generator<A, T>,
    on_second: bool,
    fn new(first: Generator<A, T>, second: Generator<A, T>): ChainGenerator<A, T>;
    fn deinit(_: auto);
    fn next(_: auto): T?;
    fn isDone(): bool;
    fn collect(_: auto): []T;
}

export class ZipPair {
    first: T,
    second: U,
}

export class ZipGenerator {
    left: Generator<A, T>,
    right: Generator<A, U>,
    exhausted: bool,
    fn new(left: Generator<A, T>, right: Generator<A, U>): ZipGenerator<A, T, U>;
    fn deinit(_: auto);
    fn next(_: auto): ZipPair<T, U>?;
    fn isDone(): bool;
}

export class EnumeratedItem {
    index: usize,
    value: T,
}

export class EnumerateGenerator {
    inner: Generator<A, T>,
    index: usize,
    fn new(inner: Generator<A, T>): EnumerateGenerator<A, T>;
    fn deinit(_: auto);
    fn next(_: auto): EnumeratedItem<T>?;
    fn isDone(): bool;
}

export class GeneratorPipe {
    queue: []T,
    head: usize,
    closed: bool,
    total_sent: usize,
    total_received: usize,
    fn new(): GeneratorPipe<T>;
    fn deinit(_: auto);
    fn send(_: auto, val: T): bool;
    fn recv(_: auto): T?;
    fn close(_: auto);
    fn isClosed(): bool;
    fn pending(): usize;
}

export class AbiAuditReport {
    total_targets: usize,
    passed_targets: usize,
    failed_targets: usize,
    fn allPassed(): bool;
}

export fn auditAllTargetAbis(): AbiAuditReport;
export class StackHealthSummary {
    total_bytes: usize,
    used_bytes: usize,
    free_bytes: usize,
    exact_tracking: bool,
    healthy: bool,
}

export fn inspectStackHealth(stack: Stack): StackHealthSummary;
export fn makeCounter5Generator(): Generator<i64, i64>;
