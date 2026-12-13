// packages/io-uring/src/sys_loongarch64_structs.cp — Linux loongarch64 kernel io_uring ABI struct layouts & syscall descriptors
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/sys/sys_loongarch64.rs)

/// Target architecture descriptor for Linux `loongarch64` io_uring ABI.
pub struct Loongarch64TargetAbi {
    pub name: string;
    pub nr_setup: u32;
    pub nr_enter: u32;
    pub nr_register: u32;
    pub ptr_bits: u32;
    pub ptr_align: u32;
    pub endianness: string;

    pub static fn current(): Loongarch64TargetAbi {
        return Loongarch64TargetAbi {
            name: "loongarch64",
            nr_setup: 425,
            nr_enter: 426,
            nr_register: 427,
            ptr_bits: 64,
            ptr_align: 8,
            endianness: "little",
        };
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringSqe` (size=64, align=8).
pub struct Loongarch64IoUringSqeAbi {
    pub opcode: u8;
    pub flags: u8;
    pub ioprio: u16;
    pub fd: i32;
    pub off: u64;
    pub addr: u64;
    pub len: u32;
    pub op_flags: u32;
    pub user_data: u64;
    pub buf_index: u16;
    pub personality: u16;
    pub splice_fd_in: i32;
    pub addr3: u64;
    pub pad2: u64;

    pub static fn sizeBytes(): usize { return 64; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 14; }

    pub static fn zeroed(): Loongarch64IoUringSqeAbi {
        return Loongarch64IoUringSqeAbi {
            opcode: 0,
            flags: 0,
            ioprio: 0,
            fd: 0,
            off: 0,
            addr: 0,
            len: 0,
            op_flags: 0,
            user_data: 0,
            buf_index: 0,
            personality: 0,
            splice_fd_in: 0,
            addr3: 0,
            pad2: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "opcode") { return 0; }
        if (field == "flags") { return 1; }
        if (field == "ioprio") { return 2; }
        if (field == "fd") { return 4; }
        if (field == "off") { return 8; }
        if (field == "addr") { return 16; }
        if (field == "len") { return 24; }
        if (field == "op_flags") { return 28; }
        if (field == "user_data") { return 32; }
        if (field == "buf_index") { return 40; }
        if (field == "personality") { return 42; }
        if (field == "splice_fd_in") { return 44; }
        if (field == "addr3") { return 48; }
        if (field == "pad2") { return 56; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringCqe` (size=16, align=8).
pub struct Loongarch64IoUringCqeAbi {
    pub user_data: u64;
    pub res: i32;
    pub flags: u32;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 3; }

    pub static fn zeroed(): Loongarch64IoUringCqeAbi {
        return Loongarch64IoUringCqeAbi {
            user_data: 0,
            res: 0,
            flags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "user_data") { return 0; }
        if (field == "res") { return 8; }
        if (field == "flags") { return 12; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoSqringOffsets` (size=40, align=8).
pub struct Loongarch64IoSqringOffsetsAbi {
    pub head: u32;
    pub tail: u32;
    pub ring_mask: u32;
    pub ring_entries: u32;
    pub flags: u32;
    pub dropped: u32;
    pub array: u32;
    pub resv1: u32;
    pub user_addr: u64;

    pub static fn sizeBytes(): usize { return 40; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 9; }

    pub static fn zeroed(): Loongarch64IoSqringOffsetsAbi {
        return Loongarch64IoSqringOffsetsAbi {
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

    pub static fn offsetOf(field: string): usize? {
        if (field == "head") { return 0; }
        if (field == "tail") { return 4; }
        if (field == "ring_mask") { return 8; }
        if (field == "ring_entries") { return 12; }
        if (field == "flags") { return 16; }
        if (field == "dropped") { return 20; }
        if (field == "array") { return 24; }
        if (field == "resv1") { return 28; }
        if (field == "user_addr") { return 32; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoCqringOffsets` (size=40, align=8).
pub struct Loongarch64IoCqringOffsetsAbi {
    pub head: u32;
    pub tail: u32;
    pub ring_mask: u32;
    pub ring_entries: u32;
    pub overflow: u32;
    pub cqes: u32;
    pub flags: u32;
    pub resv1: u32;
    pub user_addr: u64;

    pub static fn sizeBytes(): usize { return 40; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 9; }

    pub static fn zeroed(): Loongarch64IoCqringOffsetsAbi {
        return Loongarch64IoCqringOffsetsAbi {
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

    pub static fn offsetOf(field: string): usize? {
        if (field == "head") { return 0; }
        if (field == "tail") { return 4; }
        if (field == "ring_mask") { return 8; }
        if (field == "ring_entries") { return 12; }
        if (field == "overflow") { return 16; }
        if (field == "cqes") { return 20; }
        if (field == "flags") { return 24; }
        if (field == "resv1") { return 28; }
        if (field == "user_addr") { return 32; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringParams` (size=120, align=8).
pub struct Loongarch64IoUringParamsAbi {
    pub sq_entries: u32;
    pub cq_entries: u32;
    pub flags: u32;
    pub sq_thread_cpu: u32;
    pub sq_thread_idle: u32;
    pub features: u32;
    pub wq_fd: u32;

    pub static fn sizeBytes(): usize { return 120; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 7; }

    pub static fn zeroed(): Loongarch64IoUringParamsAbi {
        return Loongarch64IoUringParamsAbi {
            sq_entries: 0,
            cq_entries: 0,
            flags: 0,
            sq_thread_cpu: 0,
            sq_thread_idle: 0,
            features: 0,
            wq_fd: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "sq_entries") { return 0; }
        if (field == "cq_entries") { return 4; }
        if (field == "flags") { return 8; }
        if (field == "sq_thread_cpu") { return 12; }
        if (field == "sq_thread_idle") { return 16; }
        if (field == "features") { return 20; }
        if (field == "wq_fd") { return 24; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringProbeOp` (size=8, align=4).
pub struct Loongarch64IoUringProbeOpAbi {
    pub op: u8;
    pub resv: u8;
    pub flags: u16;
    pub resv2: u32;

    pub static fn sizeBytes(): usize { return 8; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringProbeOpAbi {
        return Loongarch64IoUringProbeOpAbi {
            op: 0,
            resv: 0,
            flags: 0,
            resv2: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "op") { return 0; }
        if (field == "resv") { return 1; }
        if (field == "flags") { return 2; }
        if (field == "resv2") { return 4; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringProbe` (size=16, align=4).
pub struct Loongarch64IoUringProbeAbi {
    pub last_op: u8;
    pub ops_len: u8;
    pub resv: u16;
    pub resv2_0: u32;
    pub resv2_1: u32;
    pub resv2_2: u32;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 6; }

    pub static fn zeroed(): Loongarch64IoUringProbeAbi {
        return Loongarch64IoUringProbeAbi {
            last_op: 0,
            ops_len: 0,
            resv: 0,
            resv2_0: 0,
            resv2_1: 0,
            resv2_2: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "last_op") { return 0; }
        if (field == "ops_len") { return 1; }
        if (field == "resv") { return 2; }
        if (field == "resv2_0") { return 4; }
        if (field == "resv2_1") { return 8; }
        if (field == "resv2_2") { return 12; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRestriction` (size=16, align=4).
pub struct Loongarch64IoUringRestrictionAbi {
    pub opcode: u16;
    pub op_or_flags: u8;
    pub resv: u8;
    pub resv2_0: u32;
    pub resv2_1: u32;
    pub resv2_2: u32;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 6; }

    pub static fn zeroed(): Loongarch64IoUringRestrictionAbi {
        return Loongarch64IoUringRestrictionAbi {
            opcode: 0,
            op_or_flags: 0,
            resv: 0,
            resv2_0: 0,
            resv2_1: 0,
            resv2_2: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "opcode") { return 0; }
        if (field == "op_or_flags") { return 2; }
        if (field == "resv") { return 3; }
        if (field == "resv2_0") { return 4; }
        if (field == "resv2_1") { return 8; }
        if (field == "resv2_2") { return 12; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRsrcRegister` (size=32, align=8).
pub struct Loongarch64IoUringRsrcRegisterAbi {
    pub nr: u32;
    pub flags: u32;
    pub resv2: u64;
    pub data: u64;
    pub tags: u64;

    pub static fn sizeBytes(): usize { return 32; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 5; }

    pub static fn zeroed(): Loongarch64IoUringRsrcRegisterAbi {
        return Loongarch64IoUringRsrcRegisterAbi {
            nr: 0,
            flags: 0,
            resv2: 0,
            data: 0,
            tags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "nr") { return 0; }
        if (field == "flags") { return 4; }
        if (field == "resv2") { return 8; }
        if (field == "data") { return 16; }
        if (field == "tags") { return 24; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRsrcUpdate` (size=16, align=8).
pub struct Loongarch64IoUringRsrcUpdateAbi {
    pub offset: u32;
    pub resv: u32;
    pub data: u64;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 3; }

    pub static fn zeroed(): Loongarch64IoUringRsrcUpdateAbi {
        return Loongarch64IoUringRsrcUpdateAbi {
            offset: 0,
            resv: 0,
            data: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "offset") { return 0; }
        if (field == "resv") { return 4; }
        if (field == "data") { return 8; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRsrcUpdate2` (size=32, align=8).
pub struct Loongarch64IoUringRsrcUpdate2Abi {
    pub offset: u32;
    pub resv: u32;
    pub data: u64;
    pub tags: u64;
    pub nr: u32;
    pub resv2: u32;

    pub static fn sizeBytes(): usize { return 32; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 6; }

    pub static fn zeroed(): Loongarch64IoUringRsrcUpdate2Abi {
        return Loongarch64IoUringRsrcUpdate2Abi {
            offset: 0,
            resv: 0,
            data: 0,
            tags: 0,
            nr: 0,
            resv2: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "offset") { return 0; }
        if (field == "resv") { return 4; }
        if (field == "data") { return 8; }
        if (field == "tags") { return 16; }
        if (field == "nr") { return 24; }
        if (field == "resv2") { return 28; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringBuf` (size=16, align=8).
pub struct Loongarch64IoUringBufAbi {
    pub addr: u64;
    pub len: u32;
    pub bid: u16;
    pub resv: u16;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringBufAbi {
        return Loongarch64IoUringBufAbi {
            addr: 0,
            len: 0,
            bid: 0,
            resv: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "addr") { return 0; }
        if (field == "len") { return 8; }
        if (field == "bid") { return 12; }
        if (field == "resv") { return 14; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringBufReg` (size=40, align=8).
pub struct Loongarch64IoUringBufRegAbi {
    pub ring_addr: u64;
    pub ring_entries: u32;
    pub bgid: u16;
    pub flags: u16;

    pub static fn sizeBytes(): usize { return 40; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringBufRegAbi {
        return Loongarch64IoUringBufRegAbi {
            ring_addr: 0,
            ring_entries: 0,
            bgid: 0,
            flags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "ring_addr") { return 0; }
        if (field == "ring_entries") { return 8; }
        if (field == "bgid") { return 12; }
        if (field == "flags") { return 14; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringBufStatus` (size=40, align=4).
pub struct Loongarch64IoUringBufStatusAbi {
    pub buf_group: u32;
    pub head: u32;

    pub static fn sizeBytes(): usize { return 40; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 2; }

    pub static fn zeroed(): Loongarch64IoUringBufStatusAbi {
        return Loongarch64IoUringBufStatusAbi {
            buf_group: 0,
            head: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "buf_group") { return 0; }
        if (field == "head") { return 4; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringGetEventsArg` (size=24, align=8).
pub struct Loongarch64IoUringGetEventsArgAbi {
    pub sigmask: u64;
    pub sigmask_sz: u32;
    pub min_wait_usec: u32;
    pub ts: u64;

    pub static fn sizeBytes(): usize { return 24; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringGetEventsArgAbi {
        return Loongarch64IoUringGetEventsArgAbi {
            sigmask: 0,
            sigmask_sz: 0,
            min_wait_usec: 0,
            ts: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "sigmask") { return 0; }
        if (field == "sigmask_sz") { return 8; }
        if (field == "min_wait_usec") { return 12; }
        if (field == "ts") { return 16; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringSyncCancelReg` (size=64, align=8).
pub struct Loongarch64IoUringSyncCancelRegAbi {
    pub addr: u64;
    pub fd: i32;
    pub flags: u32;
    pub tv_sec: i64;
    pub tv_nsec: i64;
    pub opcode: u8;

    pub static fn sizeBytes(): usize { return 64; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 6; }

    pub static fn zeroed(): Loongarch64IoUringSyncCancelRegAbi {
        return Loongarch64IoUringSyncCancelRegAbi {
            addr: 0,
            fd: 0,
            flags: 0,
            tv_sec: 0,
            tv_nsec: 0,
            opcode: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "addr") { return 0; }
        if (field == "fd") { return 8; }
        if (field == "flags") { return 12; }
        if (field == "tv_sec") { return 16; }
        if (field == "tv_nsec") { return 24; }
        if (field == "opcode") { return 32; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringFileIndexRange` (size=16, align=8).
pub struct Loongarch64IoUringFileIndexRangeAbi {
    pub off: u32;
    pub len: u32;
    pub resv: u64;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 3; }

    pub static fn zeroed(): Loongarch64IoUringFileIndexRangeAbi {
        return Loongarch64IoUringFileIndexRangeAbi {
            off: 0,
            len: 0,
            resv: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "off") { return 0; }
        if (field == "len") { return 4; }
        if (field == "resv") { return 8; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRecvMsgOut` (size=16, align=4).
pub struct Loongarch64IoUringRecvMsgOutAbi {
    pub namelen: u32;
    pub controllen: u32;
    pub payloadlen: u32;
    pub flags: u32;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringRecvMsgOutAbi {
        return Loongarch64IoUringRecvMsgOutAbi {
            namelen: 0,
            controllen: 0,
            payloadlen: 0,
            flags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "namelen") { return 0; }
        if (field == "controllen") { return 4; }
        if (field == "payloadlen") { return 8; }
        if (field == "flags") { return 12; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringNapi` (size=16, align=8).
pub struct Loongarch64IoUringNapiAbi {
    pub busy_poll_to: u32;
    pub prefer_busy_poll: u8;
    pub op_param: u8;
    pub resv: u64;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringNapiAbi {
        return Loongarch64IoUringNapiAbi {
            busy_poll_to: 0,
            prefer_busy_poll: 0,
            op_param: 0,
            resv: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "busy_poll_to") { return 0; }
        if (field == "prefer_busy_poll") { return 4; }
        if (field == "op_param") { return 5; }
        if (field == "resv") { return 8; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `KernelTimespec` (size=16, align=8).
pub struct Loongarch64KernelTimespecAbi {
    pub tv_sec: i64;
    pub tv_nsec: i64;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 2; }

    pub static fn zeroed(): Loongarch64KernelTimespecAbi {
        return Loongarch64KernelTimespecAbi {
            tv_sec: 0,
            tv_nsec: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "tv_sec") { return 0; }
        if (field == "tv_nsec") { return 8; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `OpenHow` (size=24, align=8).
pub struct Loongarch64OpenHowAbi {
    pub flags: u64;
    pub mode: u64;
    pub resolve: u64;

    pub static fn sizeBytes(): usize { return 24; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 3; }

    pub static fn zeroed(): Loongarch64OpenHowAbi {
        return Loongarch64OpenHowAbi {
            flags: 0,
            mode: 0,
            resolve: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "flags") { return 0; }
        if (field == "mode") { return 8; }
        if (field == "resolve") { return 16; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `FutexWaitV` (size=24, align=8).
pub struct Loongarch64FutexWaitVAbi {
    pub val: u64;
    pub uaddr: u64;
    pub flags: u32;
    pub reserved: u32;

    pub static fn sizeBytes(): usize { return 24; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64FutexWaitVAbi {
        return Loongarch64FutexWaitVAbi {
            val: 0,
            uaddr: 0,
            flags: 0,
            reserved: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "val") { return 0; }
        if (field == "uaddr") { return 8; }
        if (field == "flags") { return 16; }
        if (field == "reserved") { return 20; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRegWait` (size=64, align=8).
pub struct Loongarch64IoUringRegWaitAbi {
    pub tv_sec: i64;
    pub tv_nsec: i64;
    pub min_wait_usec: u32;
    pub flags: u32;
    pub sigmask: u64;
    pub sigmask_sz: u32;

    pub static fn sizeBytes(): usize { return 64; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 6; }

    pub static fn zeroed(): Loongarch64IoUringRegWaitAbi {
        return Loongarch64IoUringRegWaitAbi {
            tv_sec: 0,
            tv_nsec: 0,
            min_wait_usec: 0,
            flags: 0,
            sigmask: 0,
            sigmask_sz: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "tv_sec") { return 0; }
        if (field == "tv_nsec") { return 8; }
        if (field == "min_wait_usec") { return 16; }
        if (field == "flags") { return 20; }
        if (field == "sigmask") { return 24; }
        if (field == "sigmask_sz") { return 32; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringClockRegister` (size=32, align=4).
pub struct Loongarch64IoUringClockRegisterAbi {
    pub clockid: u32;

    pub static fn sizeBytes(): usize { return 32; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 1; }

    pub static fn zeroed(): Loongarch64IoUringClockRegisterAbi {
        return Loongarch64IoUringClockRegisterAbi {
            clockid: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "clockid") { return 0; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringCloneBuffers` (size=32, align=4).
pub struct Loongarch64IoUringCloneBuffersAbi {
    pub src_fd: u32;
    pub flags: u32;
    pub src_off: u32;
    pub dst_off: u32;
    pub nr: u32;

    pub static fn sizeBytes(): usize { return 32; }
    pub static fn alignBytes(): usize { return 4; }
    pub static fn fieldCount(): usize { return 5; }

    pub static fn zeroed(): Loongarch64IoUringCloneBuffersAbi {
        return Loongarch64IoUringCloneBuffersAbi {
            src_fd: 0,
            flags: 0,
            src_off: 0,
            dst_off: 0,
            nr: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "src_fd") { return 0; }
        if (field == "flags") { return 4; }
        if (field == "src_off") { return 8; }
        if (field == "dst_off") { return 12; }
        if (field == "nr") { return 16; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringZcrxAreaReg` (size=48, align=8).
pub struct Loongarch64IoUringZcrxAreaRegAbi {
    pub addr: u64;
    pub len: u64;
    pub rq_area_token: u64;
    pub flags: u64;

    pub static fn sizeBytes(): usize { return 48; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringZcrxAreaRegAbi {
        return Loongarch64IoUringZcrxAreaRegAbi {
            addr: 0,
            len: 0,
            rq_area_token: 0,
            flags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "addr") { return 0; }
        if (field == "len") { return 8; }
        if (field == "rq_area_token") { return 16; }
        if (field == "flags") { return 24; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringZcrxIfqReg` (size=96, align=8).
pub struct Loongarch64IoUringZcrxIfqRegAbi {
    pub if_idx: u32;
    pub if_rxq: u32;
    pub rq_entries: u32;
    pub flags: u32;

    pub static fn sizeBytes(): usize { return 96; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 4; }

    pub static fn zeroed(): Loongarch64IoUringZcrxIfqRegAbi {
        return Loongarch64IoUringZcrxIfqRegAbi {
            if_idx: 0,
            if_rxq: 0,
            rq_entries: 0,
            flags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "if_idx") { return 0; }
        if (field == "if_rxq") { return 4; }
        if (field == "rq_entries") { return 8; }
        if (field == "flags") { return 12; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringZcrxCqe` (size=16, align=8).
pub struct Loongarch64IoUringZcrxCqeAbi {
    pub off: u64;
    pub pad: u64;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 2; }

    pub static fn zeroed(): Loongarch64IoUringZcrxCqeAbi {
        return Loongarch64IoUringZcrxCqeAbi {
            off: 0,
            pad: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "off") { return 0; }
        if (field == "pad") { return 8; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringZcrxRqe` (size=16, align=8).
pub struct Loongarch64IoUringZcrxRqeAbi {
    pub off: u64;
    pub len: u32;
    pub pad: u32;

    pub static fn sizeBytes(): usize { return 16; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 3; }

    pub static fn zeroed(): Loongarch64IoUringZcrxRqeAbi {
        return Loongarch64IoUringZcrxRqeAbi {
            off: 0,
            len: 0,
            pad: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "off") { return 0; }
        if (field == "len") { return 8; }
        if (field == "pad") { return 12; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringMemRegionReg` (size=64, align=8).
pub struct Loongarch64IoUringMemRegionRegAbi {
    pub region_uptr: u64;
    pub flags: u64;

    pub static fn sizeBytes(): usize { return 64; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 2; }

    pub static fn zeroed(): Loongarch64IoUringMemRegionRegAbi {
        return Loongarch64IoUringMemRegionRegAbi {
            region_uptr: 0,
            flags: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "region_uptr") { return 0; }
        if (field == "flags") { return 8; }
        return null;
    }
}

/// `loongarch64` Linux kernel ABI layout for `IoUringRegionDesc` (size=64, align=8).
pub struct Loongarch64IoUringRegionDescAbi {
    pub user_addr: u64;
    pub size: u64;
    pub flags: u32;
    pub id: u32;
    pub mmap_offset: u64;

    pub static fn sizeBytes(): usize { return 64; }
    pub static fn alignBytes(): usize { return 8; }
    pub static fn fieldCount(): usize { return 5; }

    pub static fn zeroed(): Loongarch64IoUringRegionDescAbi {
        return Loongarch64IoUringRegionDescAbi {
            user_addr: 0,
            size: 0,
            flags: 0,
            id: 0,
            mmap_offset: 0,
        };
    }

    pub static fn offsetOf(field: string): usize? {
        if (field == "user_addr") { return 0; }
        if (field == "size") { return 8; }
        if (field == "flags") { return 16; }
        if (field == "id") { return 20; }
        if (field == "mmap_offset") { return 24; }
        return null;
    }
}
