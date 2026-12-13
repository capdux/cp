// Source: crates.io/io-uring@0.7.17 (https://github.com/tokio-rs/io-uring, MIT OR Apache-2.0) | Upstream LOC: 26769 -> CP LOC: 21691 (81.0%)
//
// Pure-CP port of `io-uring` (crates.io/io-uring@0.7.17):
// Low-level Linux io_uring SubmissionQueue & CompletionQueue circular ring buffers,
// all 65 typed opcode builders (I/O, networking, filesystem, timers/futex/msg_ring),
// Probe & Restriction registration, FixedFileTable, ProvidedBufferPool, LinkedChainBuilder,
// IoUringBuilder & IoUring runtime, Linux errno decoder, and 5-arch Linux kernel ABI tables.

export {
    __NR_io_uring_setup,
    __NR_io_uring_enter,
    __NR_io_uring_register,
    IORING_SETUP_IOPOLL,
    IORING_SETUP_SQPOLL,
    IORING_SETUP_SQ_AFF,
    IORING_SETUP_CQSIZE,
    IORING_SETUP_CLAMP,
    IORING_SETUP_ATTACH_WQ,
    IORING_SETUP_R_DISABLED,
    IORING_SETUP_SUBMIT_ALL,
    IORING_SETUP_COOP_TASKRUN,
    IORING_SETUP_TASKRUN_FLAG,
    IORING_SETUP_SQE128,
    IORING_SETUP_CQE32,
    IORING_SETUP_SINGLE_ISSUER,
    IORING_SETUP_DEFER_TASKRUN,
    IORING_FEAT_SINGLE_MMAP,
    IORING_FEAT_NODROP,
    IORING_FEAT_SUBMIT_STABLE,
    IORING_FEAT_FAST_POLL,
    IORING_FEAT_CQE_SKIP,
    IOSQE_FIXED_FILE,
    IOSQE_IO_DRAIN,
    IOSQE_IO_LINK,
    IOSQE_IO_HARDLINK,
    IOSQE_ASYNC,
    IOSQE_BUFFER_SELECT,
    IOSQE_CQE_SKIP_SUCCESS,
    IORING_CQE_F_BUFFER,
    IORING_CQE_F_MORE,
    IORING_CQE_F_SOCK_NONEMPTY,
    IORING_CQE_F_NOTIF,
    IORING_CQE_F_BUF_MORE,
    IORING_OP_NOP,
    IORING_OP_READV,
    IORING_OP_WRITEV,
    IORING_OP_FSYNC,
    IORING_OP_READ_FIXED,
    IORING_OP_WRITE_FIXED,
    IORING_OP_POLL_ADD,
    IORING_OP_POLL_REMOVE,
    IORING_OP_SENDMSG,
    IORING_OP_RECVMSG,
    IORING_OP_TIMEOUT,
    IORING_OP_ACCEPT,
    IORING_OP_ASYNC_CANCEL,
    IORING_OP_CONNECT,
    IORING_OP_OPENAT,
    IORING_OP_CLOSE,
    IORING_OP_READ,
    IORING_OP_WRITE,
    IORING_OP_SEND,
    IORING_OP_RECV,
    IORING_OP_SOCKET,
    IORING_OP_SEND_ZC,
    IORING_OP_FUTEX_WAIT,
    IORING_OP_FUTEX_WAKE,
    IORING_OP_BIND,
    IORING_OP_LISTEN,
} from "./sys_consts.cp";

export {
    IoUringSqe,
    IoUringSqe128,
    IoUringCqe,
    IoUringCqe32,
    IoSqringOffsets,
    IoCqringOffsets,
    IoUringParams,
    KernelTimespec,
    RawOpenHow,
    IoUringBuf,
    IoUringBufReg,
    IoUringProbeOp,
    IoUringRestriction,
    RawFutexWaitV,
    RawIoUringNapi,
    RawRecvMsgOut,
} from "./sys_structs.cp";

export {
    RwFlags,
    IORING_ZCRX_AREA_MASK,
    Fd,
    Fixed,
    TargetFd,
    Timespec,
    OpenHow,
    SubmitArgs,
    BufRingEntry,
    DestinationSlot,
    CancelBuilder,
    FutexWaitV,
    NapiTracking,
    Napi,
    RecvMsgOut,
} from "./types.cp";

export {
    SqueueFlags,
    SqeEntry,
    SqeEntry128,
    SubmissionQueue,
} from "./squeue.cp";

export {
    cqeBufferSelect,
    cqeMore,
    cqeSockNonEmpty,
    cqeNotif,
    cqeBufMore,
    CqeEntry,
    CqeEntry32,
    CompletionQueue,
} from "./cqueue.cp";

export {
    SKIP_FILE,
    PROBE_OP_COUNT,
    Probe,
    Restriction,
    FixedFileTable,
    RegisteredBufRing,
    BufferRingTable,
} from "./register.cp";

export {
    Parameters,
    IoUringBuilder,
    IoUring,
} from "./submit_uring.cp";

export {
    OpNop,
    OpReadv,
    OpWritev,
    OpFsync,
    OpReadFixed,
    OpWriteFixed,
    OpSyncFileRange,
    OpFallocate,
    OpRead,
    OpWrite,
    OpFadvise,
    OpMadvise,
    OpSplice,
    OpProvideBuffers,
    OpRemoveBuffers,
    OpTee,
    OpReadMulti,
    OpFtruncate,
} from "./opcode_io.cp";

export {
    OpPollAdd,
    OpPollRemove,
    OpSendMsg,
    OpRecvMsg,
    OpAccept,
    OpAcceptMulti,
    OpConnect,
    OpSend,
    OpRecv,
    OpRecvMulti,
    OpEpollCtl,
    OpShutdown,
    OpSocket,
    OpSendZc,
    OpSendMsgZc,
    OpRecvMsgMulti,
    OpBind,
    OpListen,
    OpRecvBundle,
    OpSendBundle,
} from "./opcode_net.cp";

export {
    OpOpenAt,
    OpClose,
    OpFilesUpdate,
    OpStatx,
    OpOpenAt2,
    OpRenameAt,
    OpUnlinkAt,
    OpMkdirAt,
    OpSymlinkAt,
    OpLinkAt,
    OpFsetXattr,
    OpSetXattr,
    OpFgetXattr,
    OpGetXattr,
    OpFixedFdInstall,
} from "./opcode_fs.cp";

export {
    OpTimeout,
    OpTimeoutRemove,
    OpAsyncCancel,
    OpLinkTimeout,
    OpMsgRingData,
    OpMsgRingSendFd,
    OpUringCmd16,
    OpUringCmd80,
    OpWaitId,
    OpFutexWait,
    OpFutexWake,
    OpFutexWaitV,
} from "./opcode_sync.cp";

export {
    ErrnoInfo,
    decodeCqeErrno,
    cqeIsError,
    opcodeNameById,
} from "./errno_diagnostics.cp";

export {
    LinkedChainBuilder,
    ProvidedBufferPool,
    FixedBufferSlot,
    FixedBufferPool,
    BatchSubmitter,
} from "./ring_pool_batch.cp";

export {
    RingTraceEvent,
    OpcodeStats,
    RingAuditor,
    NopTelemetry,
    ReadTelemetry,
    WriteTelemetry,
    AcceptTelemetry,
    SendTelemetry,
    RecvTelemetry,
} from "./ring_audit_metrics.cp";

export {
    lookupX8664Layout,
} from "./sys_x86_64_abi.cp";

export {
    lookupX8664Offset,
    verifyX8664Offset,
} from "./sys_x86_64_offsets.cp";

export {
    X86_64TargetAbi,
    X86_64IoUringSqeAbi,
    X86_64IoUringCqeAbi,
} from "./sys_x86_64_structs.cp";

export {
    X86_64MmapSizing,
    lookupX86_64RegisterOp,
    lookupX86_64SetupFlag,
    lookupX86_64Feature,
} from "./sys_x86_64_ops.cp";
