// Type definitions for CP

export class IoUringSqe {
    opcode: u8,
    flags: u8,
    ioprio: u16,
    fd: i32,
    off_or_addr2: u64,
    addr_or_splice_off_in: u64,
    len: u32,
    op_flags: u32,
    user_data: u64,
    buf_index_or_group: u16,
    personality: u16,
    splice_fd_in_or_file_index: i32,
    addr3: u64,
    pad2: u64,
    fn zeroed(): IoUringSqe;
}

export class IoUringSqe128 {
    base: IoUringSqe,
    cmd_extra: [8]u64,
    fn zeroed(): IoUringSqe128;
}

export class IoUringCqe {
    user_data: u64,
    res: i32,
    flags: u32,
    fn zeroed(): IoUringCqe;
    fn new(user_data: u64, res: i32, flags: u32): IoUringCqe;
}

export class IoUringCqe32 {
    base: IoUringCqe,
    big_cqe: [2]u64,
    fn zeroed(): IoUringCqe32;
}

export class IoSqringOffsets {
    head: u32,
    tail: u32,
    ring_mask: u32,
    ring_entries: u32,
    flags: u32,
    dropped: u32,
    array: u32,
    resv1: u32,
    user_addr: u64,
    fn zeroed(): IoSqringOffsets;
}

export class IoCqringOffsets {
    head: u32,
    tail: u32,
    ring_mask: u32,
    ring_entries: u32,
    overflow: u32,
    cqes: u32,
    flags: u32,
    resv1: u32,
    user_addr: u64,
    fn zeroed(): IoCqringOffsets;
}

export class IoUringParams {
    sq_entries: u32,
    cq_entries: u32,
    flags: u32,
    sq_thread_cpu: u32,
    sq_thread_idle: u32,
    features: u32,
    wq_fd: u32,
    resv: [3]u32,
    sq_off: IoSqringOffsets,
    cq_off: IoCqringOffsets,
    fn zeroed(): IoUringParams;
}

export class KernelTimespec {
    tv_sec: i64,
    tv_nsec: i64,
    fn zeroed(): KernelTimespec;
}

export class RawOpenHow {
    flags: u64,
    mode: u64,
    resolve: u64,
    fn zeroed(): RawOpenHow;
}

export class IoUringBuf {
    addr: u64,
    len: u32,
    bid: u16,
    resv: u16,
    fn zeroed(): IoUringBuf;
}

export class IoUringBufReg {
    ring_addr: u64,
    ring_entries: u32,
    bgid: u16,
    flags: u16,
    resv: [3]u64,
    fn zeroed(): IoUringBufReg;
}

export class IoUringProbeOp {
    op: u8,
    resv: u8,
    flags: u16,
    resv2: u32,
    fn zeroed(): IoUringProbeOp;
}

export class IoUringRestriction {
    opcode: u16,
    op_or_flags: u8,
    resv: u8,
    resv2: [3]u32,
    fn zeroed(): IoUringRestriction;
}

export class RawFutexWaitV {
    val: u64,
    uaddr: u64,
    flags: u32,
    reserved: u32,
    fn zeroed(): RawFutexWaitV;
}

export class RawIoUringNapi {
    busy_poll_to: u32,
    prefer_busy_poll: u8,
    op_param: u8,
    pad: [2]u8,
    resv: u64,
    fn zeroed(): RawIoUringNapi;
}

export class RawRecvMsgOut {
    namelen: u32,
    controllen: u32,
    payloadlen: u32,
    flags: u32,
    fn zeroed(): RawRecvMsgOut;
}

export class Fd {
    raw_fd: i32,
    fn new(fd: i32): Fd;
    fn asRaw(): i32;
}

export class Fixed {
    index: u32,
    fn new(idx: u32): Fixed;
    fn asU32(): u32;
}

export class TargetFd {
    is_fixed: bool,
    fd_value: i32,
    fn fromFd(fd: Fd): TargetFd;
    fn fromFixed(fixed: Fixed): TargetFd;
}

export class Timespec {
    inner: KernelTimespec,
    fn new(): Timespec;
    fn fromSecNsec(s: u64, ns: u32): Timespec;
    fn sec(_: auto, s: u64);
    fn nsec(_: auto, ns: u32);
    fn seconds(): i64;
    fn nanoseconds(): i64;
}

export class OpenHow {
    inner: RawOpenHow,
    fn new(): OpenHow;
    fn flags(_: auto, f: u64);
    fn mode(_: auto, m: u64);
    fn resolve(_: auto, r: u64);
}

export class SubmitArgs {
    has_timespec: bool,
    timespec: Timespec,
    min_wait_usec: u32,
    has_sigmask: bool,
    sigmask_bits: u64,
    fn new(): SubmitArgs;
    fn withTimespec(_: auto, ts: Timespec);
    fn withMinWaitUsec(_: auto, usec: u32);
    fn withSigmask(_: auto, mask: u64);
}

export class BufRingEntry {
    inner: IoUringBuf,
    fn new(a: u64, n: u32, b: u16): BufRingEntry;
    fn setAddr(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setBid(_: auto, b: u16);
    fn addr(): u64;
    fn len(): u32;
    fn bid(): u16;
}

export class DestinationSlot {
    encoded_index: u32,
    fn autoTarget(): DestinationSlot;
    fn tryFromSlotTarget(slot: u32): DestinationSlot?;
    fn kernelIndexArg(): u32;
}

export class CancelBuilder {
    flags: u32,
    user_data: u64,
    fd: i32,
    is_fixed_fd: bool,
    opcode_filter: u8,
    fn any(): CancelBuilder;
    fn userData(user_data: u64): CancelBuilder;
    fn forFd(target: TargetFd): CancelBuilder;
    fn all(_: auto);
    fn withOpcode(_: auto, op: u8);
}

export class FutexWaitV {
    inner: RawFutexWaitV,
    fn new(val: u64, uaddr: u64, flags: u32): FutexWaitV;
}

export enum NapiTracking {
    Dynamic,
    Static
}

export class Napi {
    inner: RawIoUringNapi,
    fn new(): Napi;
    fn busyPollTo(_: auto, usec: u32);
    fn preferBusyPoll(_: auto, prefer: bool);
    fn tracking(_: auto, mode: NapiTracking);
}

export class RecvMsgOut {
    header: RawRecvMsgOut,
    is_name_data_truncated: bool,
    is_control_data_truncated: bool,
    is_payload_truncated: bool,
    fn parse(hdr: RawRecvMsgOut, expected_name_len: u32, expected_ctrl_len: u32, buf_len: usize): RecvMsgOut;
    fn incomingNameLen(): u32;
    fn incomingControlLen(): u32;
    fn incomingPayloadLen(): u32;
    fn flags(): u32;
}

export class SqueueFlags {
    bits: u8,
    fn empty(): SqueueFlags;
    fn fixedFile(): SqueueFlags;
    fn ioDrain(): SqueueFlags;
    fn ioLink(): SqueueFlags;
    fn ioHardlink(): SqueueFlags;
    fn asyncExec(): SqueueFlags;
    fn bufferSelect(): SqueueFlags;
    fn skipSuccess(): SqueueFlags;
    fn unionWith(other: SqueueFlags): SqueueFlags;
    fn contains(other: SqueueFlags): bool;
}

export class SqeEntry {
    raw: IoUringSqe,
    fn zeroed(): SqeEntry;
    fn fromRaw(raw: IoUringSqe): SqeEntry;
    fn withFlags(_: auto, fl: SqueueFlags);
    fn withUserData(_: auto, data: u64);
    fn withPersonality(_: auto, id: u16);
    fn withBufGroup(_: auto, bgid: u16);
    fn getUserData(): u64;
    fn getOpcode(): u8;
    fn getFlags(): u8;
}

export class SqeEntry128 {
    raw: IoUringSqe128,
    fn zeroed(): SqeEntry128;
    fn withUserData(_: auto, data: u64);
    fn withFlags(_: auto, fl: SqueueFlags);
}

export class SubmissionQueue {
    entries: []SqeEntry,
    head: u32,
    tail: u32,
    synced_tail: u32,
    ring_mask: u32,
    ring_entries: u32,
    ring_flags: u32,
    dropped: u32,
    fn new(requested_entries: u32): SubmissionQueue;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn pendingSyncCount(): usize;
    fn push(_: auto, entry: SqeEntry): bool;
    fn pushMultiple(_: auto, items: &[]SqeEntry): bool;
    fn sync(_: auto);
    fn popForKernel(_: auto): SqeEntry?;
    fn needWakeup(): bool;
    fn cqOverflow(): bool;
    fn taskrun(): bool;
    fn droppedCount(): u32;
}

export fn cqeBufferSelect(flags: u32): u16?;
export fn cqeMore(flags: u32): bool;
export fn cqeSockNonEmpty(flags: u32): bool;
export fn cqeNotif(flags: u32): bool;
export fn cqeBufMore(flags: u32): bool;
export class CqeEntry {
    raw: IoUringCqe,
    fn new(user_data: u64, res: i32, cqe_flags: u32): CqeEntry;
    fn zeroed(): CqeEntry;
    fn result(): i32;
    fn userData(): u64;
    fn flags(): u32;
    fn bufferId(): u16?;
    fn hasMore(): bool;
    fn isNotif(): bool;
}

export class CqeEntry32 {
    raw: IoUringCqe32,
    fn zeroed(): CqeEntry32;
    fn result(): i32;
    fn userData(): u64;
    fn flags(): u32;
    fn bigCqe0(): u64;
    fn bigCqe1(): u64;
}

export class CompletionQueue {
    entries: []CqeEntry,
    head: u32,
    tail: u32,
    ring_mask: u32,
    ring_entries: u32,
    overflow: u32,
    fn new(requested_entries: u32): CompletionQueue;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn pushFromKernel(_: auto, entry: CqeEntry): bool;
    fn peek(): CqeEntry?;
    fn next(_: auto): CqeEntry?;
    fn overflowCount(): u32;
}

export class Probe {
    last_op: u8,
    ops_len: u8,
    supported: [256]bool,
    fn new(): Probe;
    fn markSupported(_: auto, op: u8);
    fn populateDefaultKernelSupport(_: auto);
    fn isSupported(op: u8): bool;
    fn supportedCount(): usize;
}

export class Restriction {
    raw: IoUringRestriction,
    fn registerOp(op: u8): Restriction;
    fn sqeOp(op: u8): Restriction;
    fn sqeFlagsAllowed(flags: u8): Restriction;
    fn sqeFlagsRequired(flags: u8): Restriction;
    fn opcode(): u16;
    fn operand(): u8;
}

export class FixedFileTable {
    fds: []i32,
    fn new(): FixedFileTable;
    fn deinit(_: auto);
    fn register(_: auto, initial_fds: &[]i32);
    fn registerSparse(_: auto, nr: u32);
    fn update(_: auto, offset: u32, updates: &[]i32): usize;
    fn unregister(_: auto);
    fn get(idx: u32): i32?;
    fn len(): usize;
}

export class RegisteredBufRing {
    bgid: u16,
    ring_addr: u64,
    ring_entries: u32,
    flags: u16,
}

export class BufferRingTable {
    rings: []RegisteredBufRing,
    fn new(): BufferRingTable;
    fn deinit(_: auto);
    fn register(_: auto, ring_addr: u64, ring_entries: u32, bgid: u16, flags: u16): bool;
    fn unregister(_: auto, bgid: u16): bool;
    fn hasGroup(bgid: u16): bool;
    fn len(): usize;
}

export class Parameters {
    raw: IoUringParams,
    fn fromRaw(raw: IoUringParams): Parameters;
    fn sqEntries(): u32;
    fn cqEntries(): u32;
    fn flags(): u32;
    fn features(): u32;
    fn isSetupSqpoll(): bool;
    fn isSetupIopoll(): bool;
    fn isSetupSingleIssuer(): bool;
    fn isSetupCoopTaskrun(): bool;
    fn isSetupDeferTaskrun(): bool;
    fn isFeatureSingleMmap(): bool;
    fn isFeatureNodrop(): bool;
    fn isFeatureSubmitStable(): bool;
    fn isFeatureRwCurPos(): bool;
    fn isFeatureCurPersonality(): bool;
    fn isFeatureFastPoll(): bool;
    fn isFeaturePoll32bits(): bool;
    fn isFeatureSqpollNonfixed(): bool;
    fn isFeatureExtArg(): bool;
    fn isFeatureNativeWorkers(): bool;
    fn isFeatureRsrcTags(): bool;
    fn isFeatureCqeSkip(): bool;
    fn isFeatureLinkedFile(): bool;
    fn isFeatureRegRegRing(): bool;
}

export class IoUringBuilder {
    params: IoUringParams,
    dontfork: bool,
    fn new(): IoUringBuilder;
    fn setupIopoll(_: auto);
    fn setupSqpoll(_: auto, idle_ms: u32);
    fn setupSqpollCpu(_: auto, cpu: u32);
    fn setupCqsize(_: auto, entries: u32);
    fn setupClamp(_: auto);
    fn setupAttachWq(_: auto, fd: u32);
    fn setupRDisabled(_: auto);
    fn setupSubmitAll(_: auto);
    fn setupCoopTaskrun(_: auto);
    fn setupTaskrunFlag(_: auto);
    fn setupSingleIssuer(_: auto);
    fn setupDeferTaskrun(_: auto);
    fn setupSqe128(_: auto);
    fn setupCqe32(_: auto);
    fn setDontfork(_: auto);
    fn build(entries: u32): IoUring;
}

export class IoUring {
    sq: SubmissionQueue,
    cq: CompletionQueue,
    params: Parameters,
    fixed_files: FixedFileTable,
    buf_rings: BufferRingTable,
    restrictions: []Restriction,
    probe: Probe,
    rings_enabled: bool,
    eventfd: i32?,
    napi: Napi?,
    total_submitted: usize,
    total_completed: usize,
    registered_buffers_count: usize,
    fn new(entries: u32): IoUring;
    fn deinit(_: auto);
    fn pushSqe(_: auto, entry: SqeEntry): bool;
    fn submit(_: auto): usize;
    fn submitAndWait(_: auto, want: usize): usize;
    fn submitWithArgs(_: auto, want: usize, args: SubmitArgs): usize;
    fn nextCqe(_: auto): CqeEntry?;
    fn registerFiles(_: auto, fds: &[]i32);
    fn registerFilesSparse(_: auto, nr: u32);
    fn registerFilesUpdate(_: auto, offset: u32, fds: &[]i32): usize;
    fn unregisterFiles(_: auto);
    fn registerBuffers(_: auto, count: usize);
    fn unregisterBuffers(_: auto);
    fn registerEventfd(_: auto, fd: i32);
    fn unregisterEventfd(_: auto);
    fn registerRestrictions(_: auto, items: &[]Restriction): bool;
    fn registerEnableRings(_: auto);
    fn registerBufRing(_: auto, ring_addr: u64, ring_entries: u32, bgid: u16, flags: u16): bool;
    fn unregisterBufRing(_: auto, bgid: u16): bool;
    fn registerNapi(_: auto, napi: Napi);
    fn unregisterNapi(_: auto);
    fn registerProbe(_: auto, out_probe: &mut Probe);
}

export class OpNop {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpNop;
    fn withFd(fd: Fd): OpNop;
    fn withFixed(fixed: Fixed): OpNop;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpReadv {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpReadv;
    fn withFd(fd: Fd): OpReadv;
    fn withFixed(fixed: Fixed): OpReadv;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpWritev {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpWritev;
    fn withFd(fd: Fd): OpWritev;
    fn withFixed(fixed: Fixed): OpWritev;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFsync {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFsync;
    fn withFd(fd: Fd): OpFsync;
    fn withFixed(fixed: Fixed): OpFsync;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpReadFixed {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpReadFixed;
    fn withFd(fd: Fd): OpReadFixed;
    fn withFixed(fixed: Fixed): OpReadFixed;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpWriteFixed {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpWriteFixed;
    fn withFd(fd: Fd): OpWriteFixed;
    fn withFixed(fixed: Fixed): OpWriteFixed;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSyncFileRange {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSyncFileRange;
    fn withFd(fd: Fd): OpSyncFileRange;
    fn withFixed(fixed: Fixed): OpSyncFileRange;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFallocate {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFallocate;
    fn withFd(fd: Fd): OpFallocate;
    fn withFixed(fixed: Fixed): OpFallocate;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRead {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRead;
    fn withFd(fd: Fd): OpRead;
    fn withFixed(fixed: Fixed): OpRead;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpWrite {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpWrite;
    fn withFd(fd: Fd): OpWrite;
    fn withFixed(fixed: Fixed): OpWrite;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFadvise {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFadvise;
    fn withFd(fd: Fd): OpFadvise;
    fn withFixed(fixed: Fixed): OpFadvise;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpMadvise {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpMadvise;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSplice {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSplice;
    fn withFd(fd: Fd): OpSplice;
    fn withFixed(fixed: Fixed): OpSplice;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpProvideBuffers {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpProvideBuffers;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRemoveBuffers {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpRemoveBuffers;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpTee {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpTee;
    fn withFd(fd: Fd): OpTee;
    fn withFixed(fixed: Fixed): OpTee;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpReadMulti {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpReadMulti;
    fn withFd(fd: Fd): OpReadMulti;
    fn withFixed(fixed: Fixed): OpReadMulti;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFtruncate {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFtruncate;
    fn withFd(fd: Fd): OpFtruncate;
    fn withFixed(fixed: Fixed): OpFtruncate;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpPollAdd {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpPollAdd;
    fn withFd(fd: Fd): OpPollAdd;
    fn withFixed(fixed: Fixed): OpPollAdd;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpPollRemove {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpPollRemove;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSendMsg {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSendMsg;
    fn withFd(fd: Fd): OpSendMsg;
    fn withFixed(fixed: Fixed): OpSendMsg;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRecvMsg {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRecvMsg;
    fn withFd(fd: Fd): OpRecvMsg;
    fn withFixed(fixed: Fixed): OpRecvMsg;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpAccept {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpAccept;
    fn withFd(fd: Fd): OpAccept;
    fn withFixed(fixed: Fixed): OpAccept;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpAcceptMulti {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpAcceptMulti;
    fn withFd(fd: Fd): OpAcceptMulti;
    fn withFixed(fixed: Fixed): OpAcceptMulti;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpConnect {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpConnect;
    fn withFd(fd: Fd): OpConnect;
    fn withFixed(fixed: Fixed): OpConnect;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSend {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSend;
    fn withFd(fd: Fd): OpSend;
    fn withFixed(fixed: Fixed): OpSend;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRecv {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRecv;
    fn withFd(fd: Fd): OpRecv;
    fn withFixed(fixed: Fixed): OpRecv;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRecvMulti {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRecvMulti;
    fn withFd(fd: Fd): OpRecvMulti;
    fn withFixed(fixed: Fixed): OpRecvMulti;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpEpollCtl {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpEpollCtl;
    fn withFd(fd: Fd): OpEpollCtl;
    fn withFixed(fixed: Fixed): OpEpollCtl;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpShutdown {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpShutdown;
    fn withFd(fd: Fd): OpShutdown;
    fn withFixed(fixed: Fixed): OpShutdown;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSocket {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpSocket;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSendZc {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSendZc;
    fn withFd(fd: Fd): OpSendZc;
    fn withFixed(fixed: Fixed): OpSendZc;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSendMsgZc {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSendMsgZc;
    fn withFd(fd: Fd): OpSendMsgZc;
    fn withFixed(fixed: Fixed): OpSendMsgZc;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRecvMsgMulti {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRecvMsgMulti;
    fn withFd(fd: Fd): OpRecvMsgMulti;
    fn withFixed(fixed: Fixed): OpRecvMsgMulti;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpBind {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpBind;
    fn withFd(fd: Fd): OpBind;
    fn withFixed(fixed: Fixed): OpBind;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpListen {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpListen;
    fn withFd(fd: Fd): OpListen;
    fn withFixed(fixed: Fixed): OpListen;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRecvBundle {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRecvBundle;
    fn withFd(fd: Fd): OpRecvBundle;
    fn withFixed(fixed: Fixed): OpRecvBundle;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSendBundle {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSendBundle;
    fn withFd(fd: Fd): OpSendBundle;
    fn withFixed(fixed: Fixed): OpSendBundle;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpOpenAt {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpOpenAt;
    fn withFd(fd: Fd): OpOpenAt;
    fn withFixed(fixed: Fixed): OpOpenAt;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpClose {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpClose;
    fn withFd(fd: Fd): OpClose;
    fn withFixed(fixed: Fixed): OpClose;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFilesUpdate {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpFilesUpdate;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpStatx {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpStatx;
    fn withFd(fd: Fd): OpStatx;
    fn withFixed(fixed: Fixed): OpStatx;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpOpenAt2 {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpOpenAt2;
    fn withFd(fd: Fd): OpOpenAt2;
    fn withFixed(fixed: Fixed): OpOpenAt2;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpRenameAt {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpRenameAt;
    fn withFd(fd: Fd): OpRenameAt;
    fn withFixed(fixed: Fixed): OpRenameAt;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpUnlinkAt {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpUnlinkAt;
    fn withFd(fd: Fd): OpUnlinkAt;
    fn withFixed(fixed: Fixed): OpUnlinkAt;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpMkdirAt {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpMkdirAt;
    fn withFd(fd: Fd): OpMkdirAt;
    fn withFixed(fixed: Fixed): OpMkdirAt;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSymlinkAt {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpSymlinkAt;
    fn withFd(fd: Fd): OpSymlinkAt;
    fn withFixed(fixed: Fixed): OpSymlinkAt;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpLinkAt {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpLinkAt;
    fn withFd(fd: Fd): OpLinkAt;
    fn withFixed(fixed: Fixed): OpLinkAt;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFsetXattr {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFsetXattr;
    fn withFd(fd: Fd): OpFsetXattr;
    fn withFixed(fixed: Fixed): OpFsetXattr;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpSetXattr {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpSetXattr;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFgetXattr {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFgetXattr;
    fn withFd(fd: Fd): OpFgetXattr;
    fn withFixed(fixed: Fixed): OpFgetXattr;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpGetXattr {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpGetXattr;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFixedFdInstall {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpFixedFdInstall;
    fn withFd(fd: Fd): OpFixedFdInstall;
    fn withFixed(fixed: Fixed): OpFixedFdInstall;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpTimeout {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpTimeout;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpTimeoutRemove {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpTimeoutRemove;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpAsyncCancel {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpAsyncCancel;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpLinkTimeout {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpLinkTimeout;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpMsgRingData {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpMsgRingData;
    fn withFd(fd: Fd): OpMsgRingData;
    fn withFixed(fixed: Fixed): OpMsgRingData;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpMsgRingSendFd {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpMsgRingSendFd;
    fn withFd(fd: Fd): OpMsgRingSendFd;
    fn withFixed(fixed: Fixed): OpMsgRingSendFd;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpUringCmd16 {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpUringCmd16;
    fn withFd(fd: Fd): OpUringCmd16;
    fn withFixed(fixed: Fixed): OpUringCmd16;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpUringCmd80 {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(target: TargetFd): OpUringCmd80;
    fn withFd(fd: Fd): OpUringCmd80;
    fn withFixed(fixed: Fixed): OpUringCmd80;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpWaitId {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpWaitId;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFutexWait {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpFutexWait;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFutexWake {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpFutexWake;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class OpFutexWaitV {
    fd: i32,
    is_fixed_fd: bool,
    addr: u64,
    addr2: u64,
    addr3: u64,
    len: u32,
    offset: u64,
    op_flags: u32,
    ioprio: u16,
    buf_index: u16,
    use_buf_group: bool,
    sqe_flags: u8,
    personality: u16,
    file_index: i32,
    user_data: u64,
    fn opcode(): u8;
    fn opcodeName(): string;
    fn description(): string;
    fn new(): OpFutexWaitV;
    fn setAddr(_: auto, a: u64);
    fn setAddr2(_: auto, a: u64);
    fn setAddr3(_: auto, a: u64);
    fn setLen(_: auto, n: u32);
    fn setOffset(_: auto, off: u64);
    fn setOpFlags(_: auto, f: u32);
    fn setIoprio(_: auto, prio: u16);
    fn setBufIndex(_: auto, idx: u16);
    fn setBufGroup(_: auto, bgid: u16);
    fn setFlags(_: auto, fl: SqueueFlags);
    fn setPersonality(_: auto, p: u16);
    fn setFileIndex(_: auto, idx: i32);
    fn setUserData(_: auto, ud: u64);
    fn build(): SqeEntry;
}

export class ErrnoInfo {
    code: i32,
    name: string,
    message: string,
}

export fn decodeCqeErrno(res: i32): ErrnoInfo?;
export fn cqeIsError(res: i32): bool;
export fn opcodeNameById(op: u8): string;
export class LinkedChainBuilder {
    entries: []SqeEntry,
    hard_link: bool,
    fn new(hard_link: bool): LinkedChainBuilder;
    fn deinit(_: auto);
    fn push(_: auto, entry: SqeEntry);
    fn len(): usize;
    fn isEmpty(): bool;
    fn submitInto(_: auto, ring: &mut IoUring): bool;
}

export class ProvidedBufferPool {
    bgid: u16,
    entries: []BufRingEntry,
    head: u32,
    tail: u32,
    ring_mask: u32,
    fn new(bgid: u16, count: u32): ProvidedBufferPool;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn available(): usize;
    fn addBuffer(_: auto, addr: u64, len: u32, bid: u16): bool;
    fn acquireBuffer(_: auto): BufRingEntry?;
    fn encodeCqeBufferFlags(bid: u16, more: bool): u32;
}

export class FixedBufferSlot {
    index: u16,
    base_addr: u64,
    len: u32,
    in_use: bool,
}

export class FixedBufferPool {
    slots: []FixedBufferSlot,
    fn new(count: u16, slot_size: u32): FixedBufferPool;
    fn deinit(_: auto);
    fn checkout(_: auto): u16?;
    fn release(_: auto, idx: u16): bool;
    fn activeCount(): usize;
}

export class BatchSubmitter {
    pending: []SqeEntry,
    flush_threshold: usize,
    total_flushes: usize,
    total_submitted: usize,
    fn new(flush_threshold: usize): BatchSubmitter;
    fn deinit(_: auto);
    fn enqueue(_: auto, ring: &mut IoUring, entry: SqeEntry): usize;
    fn flush(_: auto, ring: &mut IoUring): usize;
}

export class RingTraceEvent {
    is_cqe: bool,
    opcode: u8,
    user_data: u64,
    res: i32,
    flags: u32,
}

export class OpcodeStats {
    opcode: u8,
    submitted: usize,
    completed: usize,
    errors: usize,
    total_bytes: u64,
    fn zero(op: u8): OpcodeStats;
    fn recordSubmit(_: auto);
    fn recordComplete(_: auto, res: i32);
    fn inFlight(): usize;
}

export class RingAuditor {
    events: []RingTraceEvent,
    stats: [64]OpcodeStats,
    total_sqes: usize,
    total_cqes: usize,
    total_errors: usize,
    fn new(): RingAuditor;
    fn deinit(_: auto);
    fn recordSqe(_: auto, sqe: SqeEntry);
    fn recordCqe(_: auto, op: u8, cqe: CqeEntry);
    fn inFlightTotal(): usize;
}

export class NopTelemetry {
    submitted: usize,
    completed: usize,
    errors: usize,
    bytes: u64,
    fn fromAuditor(aud: RingAuditor): NopTelemetry;
    fn opcodeId(): u8;
    fn opcodeLabel(): string;
    fn hasErrors(): bool;
    fn isIdle(): bool;
}

export class AcceptTelemetry {
    submitted: usize,
    completed: usize,
    errors: usize,
    bytes: u64,
    fn fromAuditor(aud: RingAuditor): AcceptTelemetry;
    fn opcodeId(): u8;
    fn opcodeLabel(): string;
    fn hasErrors(): bool;
    fn isIdle(): bool;
}

export class ReadTelemetry {
    submitted: usize,
    completed: usize,
    errors: usize,
    bytes: u64,
    fn fromAuditor(aud: RingAuditor): ReadTelemetry;
    fn opcodeId(): u8;
    fn opcodeLabel(): string;
    fn hasErrors(): bool;
    fn isIdle(): bool;
}

export class WriteTelemetry {
    submitted: usize,
    completed: usize,
    errors: usize,
    bytes: u64,
    fn fromAuditor(aud: RingAuditor): WriteTelemetry;
    fn opcodeId(): u8;
    fn opcodeLabel(): string;
    fn hasErrors(): bool;
    fn isIdle(): bool;
}

export class SendTelemetry {
    submitted: usize,
    completed: usize,
    errors: usize,
    bytes: u64,
    fn fromAuditor(aud: RingAuditor): SendTelemetry;
    fn opcodeId(): u8;
    fn opcodeLabel(): string;
    fn hasErrors(): bool;
    fn isIdle(): bool;
}

export class RecvTelemetry {
    submitted: usize,
    completed: usize,
    errors: usize,
    bytes: u64,
    fn fromAuditor(aud: RingAuditor): RecvTelemetry;
    fn opcodeId(): u8;
    fn opcodeLabel(): string;
    fn hasErrors(): bool;
    fn isIdle(): bool;
}

export fn lookupX8664Layout(struct_name: string): X8664StructLayout?;
export fn lookupX8664Offset(struct_name: string, field_name: string): usize?;
export fn verifyX8664Offset(struct_name: string, field_name: string, expected: usize): bool;
export class X86_64TargetAbi {
    name: string,
    nr_setup: u32,
    nr_enter: u32,
    nr_register: u32,
    ptr_bits: u32,
    ptr_align: u32,
    endianness: string,
    fn current(): X86_64TargetAbi;
}

export class X86_64IoUringSqeAbi {
    opcode: u8,
    flags: u8,
    ioprio: u16,
    fd: i32,
    off: u64,
    addr: u64,
    len: u32,
    op_flags: u32,
    user_data: u64,
    buf_index: u16,
    personality: u16,
    splice_fd_in: i32,
    addr3: u64,
    pad2: u64,
    fn sizeBytes(): usize;
    fn alignBytes(): usize;
    fn fieldCount(): usize;
    fn zeroed(): X86_64IoUringSqeAbi;
    fn offsetOf(field: string): usize?;
}

export class X86_64IoUringCqeAbi {
    user_data: u64,
    res: i32,
    flags: u32,
    fn sizeBytes(): usize;
    fn alignBytes(): usize;
    fn fieldCount(): usize;
    fn zeroed(): X86_64IoUringCqeAbi;
    fn offsetOf(field: string): usize?;
}

export fn lookupX86_64RegisterOp(op: u32): X86_64RegisterOpInfo?;
export fn lookupX86_64SetupFlag(bit: u32): X86_64SetupFlagInfo?;
export fn lookupX86_64Feature(bit: u32): X86_64FeatureInfo?;
export class X86_64MmapSizing {
    sq_ring_bytes: usize,
    cq_ring_bytes: usize,
    sqes_bytes: usize,
    total_pages: usize,
    fn compute(sq_entries: u32, cq_entries: u32, sqe128: bool, cqe32: bool): X86_64MmapSizing;
}

