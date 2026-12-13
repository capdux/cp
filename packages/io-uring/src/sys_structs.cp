// packages/io-uring/src/sys_structs.cp — Linux io_uring C ABI kernel structs
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/sys/sys_x86_64.rs)

/// 64-byte Linux `io_uring_sqe` submission queue entry.
pub struct IoUringSqe {
    pub opcode: u8;
    pub flags: u8;
    pub ioprio: u16;
    pub fd: i32;
    pub off_or_addr2: u64;
    pub addr_or_splice_off_in: u64;
    pub len: u32;
    pub op_flags: u32;
    pub user_data: u64;
    pub buf_index_or_group: u16;
    pub personality: u16;
    pub splice_fd_in_or_file_index: i32;
    pub addr3: u64;
    pub pad2: u64;

    pub static fn zeroed(): IoUringSqe {
        return IoUringSqe {
            opcode: 0,
            flags: 0,
            ioprio: 0,
            fd: 0,
            off_or_addr2: 0,
            addr_or_splice_off_in: 0,
            len: 0,
            op_flags: 0,
            user_data: 0,
            buf_index_or_group: 0,
            personality: 0,
            splice_fd_in_or_file_index: 0,
            addr3: 0,
            pad2: 0,
        };
    }
}

/// 128-byte Linux `io_uring_sqe` (used with `IORING_SETUP_SQE128` for NVMe/uring_cmd).
pub struct IoUringSqe128 {
    pub base: IoUringSqe;
    pub cmd_extra: [8]u64;

    pub static fn zeroed(): IoUringSqe128 {
        return IoUringSqe128 {
            base: IoUringSqe.zeroed(),
            cmd_extra: [0, 0, 0, 0, 0, 0, 0, 0],
        };
    }
}

/// 16-byte Linux `io_uring_cqe` completion queue entry.
pub struct IoUringCqe {
    pub user_data: u64;
    pub res: i32;
    pub flags: u32;

    pub static fn zeroed(): IoUringCqe {
        return IoUringCqe { user_data: 0, res: 0, flags: 0 };
    }

    pub static fn new(user_data: u64, res: i32, flags: u32): IoUringCqe {
        return IoUringCqe { user_data: user_data, res: res, flags: flags };
    }
}

/// 32-byte Linux `io_uring_cqe` (used with `IORING_SETUP_CQE32`).
pub struct IoUringCqe32 {
    pub base: IoUringCqe;
    pub big_cqe: [2]u64;

    pub static fn zeroed(): IoUringCqe32 {
        return IoUringCqe32 {
            base: IoUringCqe.zeroed(),
            big_cqe: [0, 0],
        };
    }
}

/// Linux `io_sqring_offsets` describing mmap offsets for the submission ring.
pub struct IoSqringOffsets {
    pub head: u32;
    pub tail: u32;
    pub ring_mask: u32;
    pub ring_entries: u32;
    pub flags: u32;
    pub dropped: u32;
    pub array: u32;
    pub resv1: u32;
    pub user_addr: u64;

    pub static fn zeroed(): IoSqringOffsets {
        return IoSqringOffsets {
            head: 0,
            tail: 0,
            ring_mask: 0,
            ring_entries: 0,
            flags: 0,
            dropped: 0,
            array: 0,
            resv1: 0,
            user_addr: 0,
        };
    }
}

/// Linux `io_cqring_offsets` describing mmap offsets for the completion ring.
pub struct IoCqringOffsets {
    pub head: u32;
    pub tail: u32;
    pub ring_mask: u32;
    pub ring_entries: u32;
    pub overflow: u32;
    pub cqes: u32;
    pub flags: u32;
    pub resv1: u32;
    pub user_addr: u64;

    pub static fn zeroed(): IoCqringOffsets {
        return IoCqringOffsets {
            head: 0,
            tail: 0,
            ring_mask: 0,
            ring_entries: 0,
            overflow: 0,
            cqes: 0,
            flags: 0,
            resv1: 0,
            user_addr: 0,
        };
    }
}

/// Linux `io_uring_params` passed to `io_uring_setup(2)`.
pub struct IoUringParams {
    pub sq_entries: u32;
    pub cq_entries: u32;
    pub flags: u32;
    pub sq_thread_cpu: u32;
    pub sq_thread_idle: u32;
    pub features: u32;
    pub wq_fd: u32;
    pub resv: [3]u32;
    pub sq_off: IoSqringOffsets;
    pub cq_off: IoCqringOffsets;

    pub static fn zeroed(): IoUringParams {
        return IoUringParams {
            sq_entries: 0,
            cq_entries: 0,
            flags: 0,
            sq_thread_cpu: 0,
            sq_thread_idle: 0,
            features: 0,
            wq_fd: 0,
            resv: [0, 0, 0],
            sq_off: IoSqringOffsets.zeroed(),
            cq_off: IoCqringOffsets.zeroed(),
        };
    }
}

/// Linux `__kernel_timespec` for `IORING_OP_TIMEOUT` and `SubmitArgs`.
pub struct KernelTimespec {
    pub tv_sec: i64;
    pub tv_nsec: i64;

    pub static fn zeroed(): KernelTimespec {
        return KernelTimespec { tv_sec: 0, tv_nsec: 0 };
    }
}

/// Linux `open_how` struct for `IORING_OP_OPENAT2`.
pub struct RawOpenHow {
    pub flags: u64;
    pub mode: u64;
    pub resolve: u64;

    pub static fn zeroed(): RawOpenHow {
        return RawOpenHow { flags: 0, mode: 0, resolve: 0 };
    }
}

/// Linux `io_uring_buf` ring buffer descriptor entry.
pub struct IoUringBuf {
    pub addr: u64;
    pub len: u32;
    pub bid: u16;
    pub resv: u16;

    pub static fn zeroed(): IoUringBuf {
        return IoUringBuf { addr: 0, len: 0, bid: 0, resv: 0 };
    }
}

/// Linux `io_uring_buf_reg` for `IORING_REGISTER_PBUF_RING`.
pub struct IoUringBufReg {
    pub ring_addr: u64;
    pub ring_entries: u32;
    pub bgid: u16;
    pub flags: u16;
    pub resv: [3]u64;

    pub static fn zeroed(): IoUringBufReg {
        return IoUringBufReg {
            ring_addr: 0,
            ring_entries: 0,
            bgid: 0,
            flags: 0,
            resv: [0, 0, 0],
        };
    }
}

/// Linux `io_uring_probe_op` entry returned by `IORING_REGISTER_PROBE`.
pub struct IoUringProbeOp {
    pub op: u8;
    pub resv: u8;
    pub flags: u16;
    pub resv2: u32;

    pub static fn zeroed(): IoUringProbeOp {
        return IoUringProbeOp { op: 0, resv: 0, flags: 0, resv2: 0 };
    }
}

/// Linux `io_uring_restriction` entry for `IORING_REGISTER_RESTRICTIONS`.
pub struct IoUringRestriction {
    pub opcode: u16;
    pub op_or_flags: u8;
    pub resv: u8;
    pub resv2: [3]u32;

    pub static fn zeroed(): IoUringRestriction {
        return IoUringRestriction {
            opcode: 0,
            op_or_flags: 0,
            resv: 0,
            resv2: [0, 0, 0],
        };
    }
}

/// Linux `futex_waitv` entry for `IORING_OP_FUTEX_WAITV`.
pub struct RawFutexWaitV {
    pub val: u64;
    pub uaddr: u64;
    pub flags: u32;
    pub reserved: u32;

    pub static fn zeroed(): RawFutexWaitV {
        return RawFutexWaitV { val: 0, uaddr: 0, flags: 0, reserved: 0 };
    }
}

/// Linux `io_uring_napi` configuration for `IORING_REGISTER_NAPI`.
pub struct RawIoUringNapi {
    pub busy_poll_to: u32;
    pub prefer_busy_poll: u8;
    pub op_param: u8;
    pub pad: [2]u8;
    pub resv: u64;

    pub static fn zeroed(): RawIoUringNapi {
        return RawIoUringNapi {
            busy_poll_to: 0,
            prefer_busy_poll: 0,
            op_param: 0,
            pad: [0, 0],
            resv: 0,
        };
    }
}

/// Linux `io_uring_recvmsg_out` header prepended to `IORING_OP_RECVMSG` multishot buffers.
pub struct RawRecvMsgOut {
    pub namelen: u32;
    pub controllen: u32;
    pub payloadlen: u32;
    pub flags: u32;

    pub static fn zeroed(): RawRecvMsgOut {
        return RawRecvMsgOut { namelen: 0, controllen: 0, payloadlen: 0, flags: 0 };
    }
}
