// packages/io-uring/src/sys_x86_64_ops.cp — Linux x86_64 register ops, setup/feature decoders & mmap calculator
// Ported from crates.io/io-uring@0.7.17 (src/sys/sys_x86_64.rs & src/util.rs)

/// Default host page size on Linux `x86_64` (4096 bytes).
pub const X86_64_PAGE_SIZE: usize = 4096;

/// Metadata descriptor for an `io_uring_register` opcode on `x86_64`.
pub struct X86_64RegisterOpInfo {
    pub opcode: u32;
    pub name: string;
    pub description: string;
    pub min_kernel: string;
}

/// Looks up `x86_64` metadata for an `IORING_REGISTER_*` opcode.
pub fn lookupX86_64RegisterOp(op: u32): X86_64RegisterOpInfo? {
    if (op == 0) {
        return X86_64RegisterOpInfo { opcode: 0, name: "IORING_REGISTER_BUFFERS", description: "Register fixed user buffers for zero-copy I/O", min_kernel: "5.1" };
    }
    if (op == 1) {
        return X86_64RegisterOpInfo { opcode: 1, name: "IORING_UNREGISTER_BUFFERS", description: "Unregister previously registered fixed buffers", min_kernel: "5.1" };
    }
    if (op == 2) {
        return X86_64RegisterOpInfo { opcode: 2, name: "IORING_REGISTER_FILES", description: "Register fixed file descriptors table", min_kernel: "5.1" };
    }
    if (op == 3) {
        return X86_64RegisterOpInfo { opcode: 3, name: "IORING_UNREGISTER_FILES", description: "Unregister fixed file descriptors table", min_kernel: "5.1" };
    }
    if (op == 4) {
        return X86_64RegisterOpInfo { opcode: 4, name: "IORING_REGISTER_EVENTFD", description: "Register eventfd for completion notifications", min_kernel: "5.2" };
    }
    if (op == 5) {
        return X86_64RegisterOpInfo { opcode: 5, name: "IORING_UNREGISTER_EVENTFD", description: "Unregister eventfd notification", min_kernel: "5.2" };
    }
    if (op == 6) {
        return X86_64RegisterOpInfo { opcode: 6, name: "IORING_REGISTER_FILES_UPDATE", description: "Update subset of registered fixed file table", min_kernel: "5.5" };
    }
    if (op == 7) {
        return X86_64RegisterOpInfo { opcode: 7, name: "IORING_REGISTER_EVENTFD_ASYNC", description: "Register eventfd signaled only for async completions", min_kernel: "5.6" };
    }
    if (op == 8) {
        return X86_64RegisterOpInfo { opcode: 8, name: "IORING_REGISTER_PROBE", description: "Query kernel-supported io_uring opcodes", min_kernel: "5.6" };
    }
    if (op == 9) {
        return X86_64RegisterOpInfo { opcode: 9, name: "IORING_REGISTER_PERSONALITY", description: "Register credentials personality for SQEs", min_kernel: "5.6" };
    }
    if (op == 10) {
        return X86_64RegisterOpInfo { opcode: 10, name: "IORING_UNREGISTER_PERSONALITY", description: "Unregister credentials personality", min_kernel: "5.6" };
    }
    if (op == 11) {
        return X86_64RegisterOpInfo { opcode: 11, name: "IORING_REGISTER_RESTRICTIONS", description: "Register ring security restrictions allowlist", min_kernel: "5.10" };
    }
    if (op == 12) {
        return X86_64RegisterOpInfo { opcode: 12, name: "IORING_REGISTER_ENABLE_RINGS", description: "Enable a ring created with IORING_SETUP_R_DISABLED", min_kernel: "5.10" };
    }
    if (op == 13) {
        return X86_64RegisterOpInfo { opcode: 13, name: "IORING_REGISTER_FILES2", description: "Register fixed files with resource tags", min_kernel: "5.13" };
    }
    if (op == 14) {
        return X86_64RegisterOpInfo { opcode: 14, name: "IORING_REGISTER_FILES_UPDATE2", description: "Update fixed files with resource tags", min_kernel: "5.13" };
    }
    if (op == 15) {
        return X86_64RegisterOpInfo { opcode: 15, name: "IORING_REGISTER_BUFFERS2", description: "Register fixed buffers with resource tags", min_kernel: "5.13" };
    }
    if (op == 16) {
        return X86_64RegisterOpInfo { opcode: 16, name: "IORING_REGISTER_BUFFERS_UPDATE", description: "Update subset of registered fixed buffers", min_kernel: "5.13" };
    }
    if (op == 17) {
        return X86_64RegisterOpInfo { opcode: 17, name: "IORING_REGISTER_IOWQ_AFF", description: "Set CPU affinity mask for io-wq worker threads", min_kernel: "5.14" };
    }
    if (op == 18) {
        return X86_64RegisterOpInfo { opcode: 18, name: "IORING_UNREGISTER_IOWQ_AFF", description: "Clear io-wq worker CPU affinity mask", min_kernel: "5.14" };
    }
    if (op == 19) {
        return X86_64RegisterOpInfo { opcode: 19, name: "IORING_REGISTER_IOWQ_MAX_WORKERS", description: "Limit max bounded/unbounded io-wq workers", min_kernel: "5.15" };
    }
    if (op == 20) {
        return X86_64RegisterOpInfo { opcode: 20, name: "IORING_REGISTER_RING_FDS", description: "Register ring fd itself to avoid fget/fput overhead", min_kernel: "5.18" };
    }
    if (op == 21) {
        return X86_64RegisterOpInfo { opcode: 21, name: "IORING_UNREGISTER_RING_FDS", description: "Unregister ring fd", min_kernel: "5.18" };
    }
    if (op == 22) {
        return X86_64RegisterOpInfo { opcode: 22, name: "IORING_REGISTER_PBUF_RING", description: "Register shared mmap provided buffer ring", min_kernel: "5.19" };
    }
    if (op == 23) {
        return X86_64RegisterOpInfo { opcode: 23, name: "IORING_UNREGISTER_PBUF_RING", description: "Unregister provided buffer ring", min_kernel: "5.19" };
    }
    if (op == 24) {
        return X86_64RegisterOpInfo { opcode: 24, name: "IORING_REGISTER_SYNC_CANCEL", description: "Synchronously cancel matching in-flight requests", min_kernel: "6.0" };
    }
    if (op == 25) {
        return X86_64RegisterOpInfo { opcode: 25, name: "IORING_REGISTER_FILE_ALLOC_RANGE", description: "Configure auto-allocated fixed file index range", min_kernel: "6.0" };
    }
    if (op == 26) {
        return X86_64RegisterOpInfo { opcode: 26, name: "IORING_REGISTER_PBUF_STATUS", description: "Query current kernel head of a provided buffer ring", min_kernel: "6.8" };
    }
    if (op == 27) {
        return X86_64RegisterOpInfo { opcode: 27, name: "IORING_REGISTER_NAPI", description: "Enable NAPI busy-polling on ring sockets", min_kernel: "6.9" };
    }
    if (op == 28) {
        return X86_64RegisterOpInfo { opcode: 28, name: "IORING_UNREGISTER_NAPI", description: "Disable NAPI busy-polling on ring", min_kernel: "6.9" };
    }
    if (op == 29) {
        return X86_64RegisterOpInfo { opcode: 29, name: "IORING_REGISTER_CLOCK", description: "Configure clock source for ring timeouts", min_kernel: "6.12" };
    }
    if (op == 30) {
        return X86_64RegisterOpInfo { opcode: 30, name: "IORING_REGISTER_CLONE_BUFFERS", description: "Clone registered fixed buffers from another ring", min_kernel: "6.12" };
    }
    if (op == 33) {
        return X86_64RegisterOpInfo { opcode: 33, name: "IORING_REGISTER_RESIZE_RINGS", description: "Dynamically resize SQ and CQ ring buffers", min_kernel: "6.13" };
    }
    if (op == 34) {
        return X86_64RegisterOpInfo { opcode: 34, name: "IORING_REGISTER_MEM_REGION", description: "Register shared memory region for ring", min_kernel: "6.14" };
    }
    return null;
}

/// Metadata descriptor for an `IORING_SETUP_*` flag on `x86_64`.
pub struct X86_64SetupFlagInfo {
    pub bit: u32;
    pub name: string;
    pub description: string;
    pub min_kernel: string;
}

/// Looks up `x86_64` metadata for an `IORING_SETUP_*` flag bit.
pub fn lookupX86_64SetupFlag(bit: u32): X86_64SetupFlagInfo? {
    if (bit == 1) {
        return X86_64SetupFlagInfo { bit: 1, name: "IORING_SETUP_IOPOLL", description: "Perform busy-waiting I/O completion polling", min_kernel: "5.1" };
    }
    if (bit == 2) {
        return X86_64SetupFlagInfo { bit: 2, name: "IORING_SETUP_SQPOLL", description: "Spawn kernel submission-queue polling thread", min_kernel: "5.1" };
    }
    if (bit == 4) {
        return X86_64SetupFlagInfo { bit: 4, name: "IORING_SETUP_SQ_AFF", description: "Pin SQPOLL kernel thread to sq_thread_cpu", min_kernel: "5.1" };
    }
    if (bit == 8) {
        return X86_64SetupFlagInfo { bit: 8, name: "IORING_SETUP_CQSIZE", description: "Use custom cq_entries size instead of 2x SQ", min_kernel: "5.5" };
    }
    if (bit == 16) {
        return X86_64SetupFlagInfo { bit: 16, name: "IORING_SETUP_CLAMP", description: "Clamp SQ/CQ sizes to kernel max instead of EINVAL", min_kernel: "5.6" };
    }
    if (bit == 32) {
        return X86_64SetupFlagInfo { bit: 32, name: "IORING_SETUP_ATTACH_WQ", description: "Share async worker pool with another ring fd", min_kernel: "5.6" };
    }
    if (bit == 64) {
        return X86_64SetupFlagInfo { bit: 64, name: "IORING_SETUP_R_DISABLED", description: "Start ring disabled until REGISTER_ENABLE_RINGS", min_kernel: "5.10" };
    }
    if (bit == 128) {
        return X86_64SetupFlagInfo { bit: 128, name: "IORING_SETUP_SUBMIT_ALL", description: "Continue submitting SQEs even after inline error", min_kernel: "5.18" };
    }
    if (bit == 256) {
        return X86_64SetupFlagInfo { bit: 256, name: "IORING_SETUP_COOP_TASKRUN", description: "Run task_work cooperatively without IPI interrupts", min_kernel: "5.19" };
    }
    if (bit == 512) {
        return X86_64SetupFlagInfo { bit: 512, name: "IORING_SETUP_TASKRUN_FLAG", description: "Set IORING_SQ_TASKRUN when task_work is pending", min_kernel: "5.19" };
    }
    if (bit == 1024) {
        return X86_64SetupFlagInfo { bit: 1024, name: "IORING_SETUP_SQE128", description: "Use 128-byte SQEs for NVMe/uring_cmd passthrough", min_kernel: "5.19" };
    }
    if (bit == 2048) {
        return X86_64SetupFlagInfo { bit: 2048, name: "IORING_SETUP_CQE32", description: "Use 32-byte CQEs for extended completion payloads", min_kernel: "5.19" };
    }
    if (bit == 4096) {
        return X86_64SetupFlagInfo { bit: 4096, name: "IORING_SETUP_SINGLE_ISSUER", description: "Hint that only a single thread submits to this ring", min_kernel: "6.0" };
    }
    if (bit == 8192) {
        return X86_64SetupFlagInfo { bit: 8192, name: "IORING_SETUP_DEFER_TASKRUN", description: "Defer task_work execution until io_uring_enter", min_kernel: "6.1" };
    }
    if (bit == 16384) {
        return X86_64SetupFlagInfo { bit: 16384, name: "IORING_SETUP_NO_MMAP", description: "Use application-allocated ring memory", min_kernel: "6.5" };
    }
    if (bit == 32768) {
        return X86_64SetupFlagInfo { bit: 32768, name: "IORING_SETUP_REGISTERED_FD_ONLY", description: "Return registered ring index instead of OS fd", min_kernel: "6.5" };
    }
    return null;
}

/// Metadata descriptor for an `IORING_FEAT_*` kernel feature on `x86_64`.
pub struct X86_64FeatureInfo {
    pub bit: u32;
    pub name: string;
    pub description: string;
    pub min_kernel: string;
}

/// Looks up `x86_64` metadata for an `IORING_FEAT_*` feature bit.
pub fn lookupX86_64Feature(bit: u32): X86_64FeatureInfo? {
    if (bit == 1) {
        return X86_64FeatureInfo { bit: 1, name: "IORING_FEAT_SINGLE_MMAP", description: "SQ and CQ rings share a single mmap region", min_kernel: "5.4" };
    }
    if (bit == 2) {
        return X86_64FeatureInfo { bit: 2, name: "IORING_FEAT_NODROP", description: "Kernel never drops CQEs on ring overflow", min_kernel: "5.5" };
    }
    if (bit == 4) {
        return X86_64FeatureInfo { bit: 4, name: "IORING_FEAT_SUBMIT_STABLE", description: "SQE data need not remain valid after submit", min_kernel: "5.5" };
    }
    if (bit == 8) {
        return X86_64FeatureInfo { bit: 8, name: "IORING_FEAT_RW_CUR_POS", description: "Support offset = -1 for current file position", min_kernel: "5.6" };
    }
    if (bit == 16) {
        return X86_64FeatureInfo { bit: 16, name: "IORING_FEAT_CUR_PERSONALITY", description: "Async ops inherit submitting task credentials", min_kernel: "5.6" };
    }
    if (bit == 32) {
        return X86_64FeatureInfo { bit: 32, name: "IORING_FEAT_FAST_POLL", description: "Internal poll-first optimization for nonblocking I/O", min_kernel: "5.7" };
    }
    if (bit == 64) {
        return X86_64FeatureInfo { bit: 64, name: "IORING_FEAT_POLL_32BITS", description: "Support full 32-bit epoll events mask", min_kernel: "5.9" };
    }
    if (bit == 128) {
        return X86_64FeatureInfo { bit: 128, name: "IORING_FEAT_SQPOLL_NONFIXED", description: "SQPOLL supports regular non-fixed file descriptors", min_kernel: "5.11" };
    }
    if (bit == 256) {
        return X86_64FeatureInfo { bit: 256, name: "IORING_FEAT_EXT_ARG", description: "io_uring_enter accepts io_uring_getevents_arg", min_kernel: "5.11" };
    }
    if (bit == 512) {
        return X86_64FeatureInfo { bit: 512, name: "IORING_FEAT_NATIVE_WORKERS", description: "Kernel uses native io-wq threads instead of kthreads", min_kernel: "5.12" };
    }
    if (bit == 1024) {
        return X86_64FeatureInfo { bit: 1024, name: "IORING_FEAT_RSRC_TAGS", description: "Resource registration supports per-slot tags", min_kernel: "5.13" };
    }
    if (bit == 2048) {
        return X86_64FeatureInfo { bit: 2048, name: "IORING_FEAT_CQE_SKIP", description: "Support IOSQE_CQE_SKIP_SUCCESS flag", min_kernel: "5.17" };
    }
    if (bit == 4096) {
        return X86_64FeatureInfo { bit: 4096, name: "IORING_FEAT_LINKED_FILE", description: "Direct file open can be used by linked SQEs", min_kernel: "5.17" };
    }
    if (bit == 8192) {
        return X86_64FeatureInfo { bit: 8192, name: "IORING_FEAT_REG_REG_RING", description: "io_uring_register supports registered ring fds", min_kernel: "6.3" };
    }
    if (bit == 16384) {
        return X86_64FeatureInfo { bit: 16384, name: "IORING_FEAT_MIN_TIMEOUT", description: "Support min_wait_usec batch completion timeout", min_kernel: "6.12" };
    }
    return null;
}

/// Computed mmap byte sizes for SQ ring, CQ ring, and SQE array on `x86_64`.
pub struct X86_64MmapSizing {
    pub sq_ring_bytes: usize;
    pub cq_ring_bytes: usize;
    pub sqes_bytes: usize;
    pub total_pages: usize;

    pub static fn compute(sq_entries: u32, cq_entries: u32, sqe128: bool, cqe32: bool): X86_64MmapSizing {
        let sqe_sz: usize = 64;
        if (sqe128) { sqe_sz = 128; }
        let cqe_sz: usize = 16;
        if (cqe32) { cqe_sz = 32; }
        let sq_ring = 64 + (sq_entries as usize) * 4;
        let cq_ring = 64 + (cq_entries as usize) * cqe_sz;
        let sqes = (sq_entries as usize) * sqe_sz;
        let pg: usize = 4096;
        let pages = ((sq_ring + pg - 1) / pg) + ((cq_ring + pg - 1) / pg) + ((sqes + pg - 1) / pg);
        return X86_64MmapSizing {
            sq_ring_bytes: sq_ring,
            cq_ring_bytes: cq_ring,
            sqes_bytes: sqes,
            total_pages: pages,
        };
    }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_BUFFERS` (op 0).
pub struct X86_64RegisterBuffersReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterBuffersReq {
        return X86_64RegisterBuffersReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 0; }
    pub static fn minKernel(): string { return "5.1"; }
    pub static fn doc(): string { return "Register fixed user buffers for zero-copy I/O"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_BUFFERS` (op 1).
pub struct X86_64UnregisterBuffersReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterBuffersReq {
        return X86_64UnregisterBuffersReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 1; }
    pub static fn minKernel(): string { return "5.1"; }
    pub static fn doc(): string { return "Unregister previously registered fixed buffers"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_FILES` (op 2).
pub struct X86_64RegisterFilesReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterFilesReq {
        return X86_64RegisterFilesReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 2; }
    pub static fn minKernel(): string { return "5.1"; }
    pub static fn doc(): string { return "Register fixed file descriptors table"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_FILES` (op 3).
pub struct X86_64UnregisterFilesReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterFilesReq {
        return X86_64UnregisterFilesReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 3; }
    pub static fn minKernel(): string { return "5.1"; }
    pub static fn doc(): string { return "Unregister fixed file descriptors table"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_EVENTFD` (op 4).
pub struct X86_64RegisterEventfdReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterEventfdReq {
        return X86_64RegisterEventfdReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 4; }
    pub static fn minKernel(): string { return "5.2"; }
    pub static fn doc(): string { return "Register eventfd for completion notifications"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_EVENTFD` (op 5).
pub struct X86_64UnregisterEventfdReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterEventfdReq {
        return X86_64UnregisterEventfdReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 5; }
    pub static fn minKernel(): string { return "5.2"; }
    pub static fn doc(): string { return "Unregister eventfd notification"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_FILES_UPDATE` (op 6).
pub struct X86_64RegisterFilesUpdateReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterFilesUpdateReq {
        return X86_64RegisterFilesUpdateReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 6; }
    pub static fn minKernel(): string { return "5.5"; }
    pub static fn doc(): string { return "Update subset of registered fixed file table"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_EVENTFD_ASYNC` (op 7).
pub struct X86_64RegisterEventfdAsyncReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterEventfdAsyncReq {
        return X86_64RegisterEventfdAsyncReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 7; }
    pub static fn minKernel(): string { return "5.6"; }
    pub static fn doc(): string { return "Register eventfd signaled only for async completions"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_PROBE` (op 8).
pub struct X86_64RegisterProbeReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterProbeReq {
        return X86_64RegisterProbeReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 8; }
    pub static fn minKernel(): string { return "5.6"; }
    pub static fn doc(): string { return "Query kernel-supported io_uring opcodes"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_PERSONALITY` (op 9).
pub struct X86_64RegisterPersonalityReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterPersonalityReq {
        return X86_64RegisterPersonalityReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 9; }
    pub static fn minKernel(): string { return "5.6"; }
    pub static fn doc(): string { return "Register credentials personality for SQEs"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_PERSONALITY` (op 10).
pub struct X86_64UnregisterPersonalityReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterPersonalityReq {
        return X86_64UnregisterPersonalityReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 10; }
    pub static fn minKernel(): string { return "5.6"; }
    pub static fn doc(): string { return "Unregister credentials personality"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_RESTRICTIONS` (op 11).
pub struct X86_64RegisterRestrictionsReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterRestrictionsReq {
        return X86_64RegisterRestrictionsReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 11; }
    pub static fn minKernel(): string { return "5.10"; }
    pub static fn doc(): string { return "Register ring security restrictions allowlist"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_ENABLE_RINGS` (op 12).
pub struct X86_64RegisterEnableRingsReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterEnableRingsReq {
        return X86_64RegisterEnableRingsReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 12; }
    pub static fn minKernel(): string { return "5.10"; }
    pub static fn doc(): string { return "Enable a ring created with IORING_SETUP_R_DISABLED"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_FILES2` (op 13).
pub struct X86_64RegisterFiles2Req {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterFiles2Req {
        return X86_64RegisterFiles2Req { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 13; }
    pub static fn minKernel(): string { return "5.13"; }
    pub static fn doc(): string { return "Register fixed files with resource tags"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_FILES_UPDATE2` (op 14).
pub struct X86_64RegisterFilesUpdate2Req {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterFilesUpdate2Req {
        return X86_64RegisterFilesUpdate2Req { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 14; }
    pub static fn minKernel(): string { return "5.13"; }
    pub static fn doc(): string { return "Update fixed files with resource tags"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_BUFFERS2` (op 15).
pub struct X86_64RegisterBuffers2Req {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterBuffers2Req {
        return X86_64RegisterBuffers2Req { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 15; }
    pub static fn minKernel(): string { return "5.13"; }
    pub static fn doc(): string { return "Register fixed buffers with resource tags"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_BUFFERS_UPDATE` (op 16).
pub struct X86_64RegisterBuffersUpdateReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterBuffersUpdateReq {
        return X86_64RegisterBuffersUpdateReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 16; }
    pub static fn minKernel(): string { return "5.13"; }
    pub static fn doc(): string { return "Update subset of registered fixed buffers"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_IOWQ_AFF` (op 17).
pub struct X86_64RegisterIowqAffReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterIowqAffReq {
        return X86_64RegisterIowqAffReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 17; }
    pub static fn minKernel(): string { return "5.14"; }
    pub static fn doc(): string { return "Set CPU affinity mask for io-wq worker threads"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_IOWQ_AFF` (op 18).
pub struct X86_64UnregisterIowqAffReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterIowqAffReq {
        return X86_64UnregisterIowqAffReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 18; }
    pub static fn minKernel(): string { return "5.14"; }
    pub static fn doc(): string { return "Clear io-wq worker CPU affinity mask"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_IOWQ_MAX_WORKERS` (op 19).
pub struct X86_64RegisterIowqMaxWorkersReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterIowqMaxWorkersReq {
        return X86_64RegisterIowqMaxWorkersReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 19; }
    pub static fn minKernel(): string { return "5.15"; }
    pub static fn doc(): string { return "Limit max bounded/unbounded io-wq workers"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_RING_FDS` (op 20).
pub struct X86_64RegisterRingFdsReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterRingFdsReq {
        return X86_64RegisterRingFdsReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 20; }
    pub static fn minKernel(): string { return "5.18"; }
    pub static fn doc(): string { return "Register ring fd itself to avoid fget/fput overhead"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_RING_FDS` (op 21).
pub struct X86_64UnregisterRingFdsReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterRingFdsReq {
        return X86_64UnregisterRingFdsReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 21; }
    pub static fn minKernel(): string { return "5.18"; }
    pub static fn doc(): string { return "Unregister ring fd"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_PBUF_RING` (op 22).
pub struct X86_64RegisterPbufRingReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterPbufRingReq {
        return X86_64RegisterPbufRingReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 22; }
    pub static fn minKernel(): string { return "5.19"; }
    pub static fn doc(): string { return "Register shared mmap provided buffer ring"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_PBUF_RING` (op 23).
pub struct X86_64UnregisterPbufRingReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterPbufRingReq {
        return X86_64UnregisterPbufRingReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 23; }
    pub static fn minKernel(): string { return "5.19"; }
    pub static fn doc(): string { return "Unregister provided buffer ring"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_SYNC_CANCEL` (op 24).
pub struct X86_64RegisterSyncCancelReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterSyncCancelReq {
        return X86_64RegisterSyncCancelReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 24; }
    pub static fn minKernel(): string { return "6.0"; }
    pub static fn doc(): string { return "Synchronously cancel matching in-flight requests"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_FILE_ALLOC_RANGE` (op 25).
pub struct X86_64RegisterFileAllocRangeReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterFileAllocRangeReq {
        return X86_64RegisterFileAllocRangeReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 25; }
    pub static fn minKernel(): string { return "6.0"; }
    pub static fn doc(): string { return "Configure auto-allocated fixed file index range"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_PBUF_STATUS` (op 26).
pub struct X86_64RegisterPbufStatusReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterPbufStatusReq {
        return X86_64RegisterPbufStatusReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 26; }
    pub static fn minKernel(): string { return "6.8"; }
    pub static fn doc(): string { return "Query current kernel head of a provided buffer ring"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_NAPI` (op 27).
pub struct X86_64RegisterNapiReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterNapiReq {
        return X86_64RegisterNapiReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 27; }
    pub static fn minKernel(): string { return "6.9"; }
    pub static fn doc(): string { return "Enable NAPI busy-polling on ring sockets"; }
}

/// `x86_64` typed registration request descriptor for `IORING_UNREGISTER_NAPI` (op 28).
pub struct X86_64UnregisterNapiReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64UnregisterNapiReq {
        return X86_64UnregisterNapiReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 28; }
    pub static fn minKernel(): string { return "6.9"; }
    pub static fn doc(): string { return "Disable NAPI busy-polling on ring"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_CLOCK` (op 29).
pub struct X86_64RegisterClockReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterClockReq {
        return X86_64RegisterClockReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 29; }
    pub static fn minKernel(): string { return "6.12"; }
    pub static fn doc(): string { return "Configure clock source for ring timeouts"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_CLONE_BUFFERS` (op 30).
pub struct X86_64RegisterCloneBuffersReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterCloneBuffersReq {
        return X86_64RegisterCloneBuffersReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 30; }
    pub static fn minKernel(): string { return "6.12"; }
    pub static fn doc(): string { return "Clone registered fixed buffers from another ring"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_RESIZE_RINGS` (op 33).
pub struct X86_64RegisterResizeRingsReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterResizeRingsReq {
        return X86_64RegisterResizeRingsReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 33; }
    pub static fn minKernel(): string { return "6.13"; }
    pub static fn doc(): string { return "Dynamically resize SQ and CQ ring buffers"; }
}

/// `x86_64` typed registration request descriptor for `IORING_REGISTER_MEM_REGION` (op 34).
pub struct X86_64RegisterMemRegionReq {
    pub arg_addr: u64;
    pub nr_args: u32;

    pub static fn new(arg_addr: u64, nr_args: u32): X86_64RegisterMemRegionReq {
        return X86_64RegisterMemRegionReq { arg_addr: arg_addr, nr_args: nr_args };
    }

    pub static fn registerOpcode(): u32 { return 34; }
    pub static fn minKernel(): string { return "6.14"; }
    pub static fn doc(): string { return "Register shared memory region for ring"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_IOPOLL` (bit 1).
pub struct X86_64SetupIopollFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 1; }
    pub static fn isSet(flags: u32): bool { return (flags & 1) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 1; }
    pub static fn minKernel(): string { return "5.1"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_SQPOLL` (bit 2).
pub struct X86_64SetupSqpollFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 2; }
    pub static fn isSet(flags: u32): bool { return (flags & 2) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 2; }
    pub static fn minKernel(): string { return "5.1"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_SQ_AFF` (bit 4).
pub struct X86_64SetupSqAffFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 4; }
    pub static fn isSet(flags: u32): bool { return (flags & 4) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 4; }
    pub static fn minKernel(): string { return "5.1"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_CQSIZE` (bit 8).
pub struct X86_64SetupCqsizeFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 8; }
    pub static fn isSet(flags: u32): bool { return (flags & 8) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 8; }
    pub static fn minKernel(): string { return "5.5"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_CLAMP` (bit 16).
pub struct X86_64SetupClampFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 16; }
    pub static fn isSet(flags: u32): bool { return (flags & 16) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 16; }
    pub static fn minKernel(): string { return "5.6"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_ATTACH_WQ` (bit 32).
pub struct X86_64SetupAttachWqFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 32; }
    pub static fn isSet(flags: u32): bool { return (flags & 32) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 32; }
    pub static fn minKernel(): string { return "5.6"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_R_DISABLED` (bit 64).
pub struct X86_64SetupRDisabledFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 64; }
    pub static fn isSet(flags: u32): bool { return (flags & 64) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 64; }
    pub static fn minKernel(): string { return "5.10"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_SUBMIT_ALL` (bit 128).
pub struct X86_64SetupSubmitAllFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 128; }
    pub static fn isSet(flags: u32): bool { return (flags & 128) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 128; }
    pub static fn minKernel(): string { return "5.18"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_COOP_TASKRUN` (bit 256).
pub struct X86_64SetupCoopTaskrunFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 256; }
    pub static fn isSet(flags: u32): bool { return (flags & 256) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 256; }
    pub static fn minKernel(): string { return "5.19"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_TASKRUN_FLAG` (bit 512).
pub struct X86_64SetupTaskrunFlagFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 512; }
    pub static fn isSet(flags: u32): bool { return (flags & 512) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 512; }
    pub static fn minKernel(): string { return "5.19"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_SQE128` (bit 1024).
pub struct X86_64SetupSqe128Flag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 1024; }
    pub static fn isSet(flags: u32): bool { return (flags & 1024) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 1024; }
    pub static fn minKernel(): string { return "5.19"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_CQE32` (bit 2048).
pub struct X86_64SetupCqe32Flag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 2048; }
    pub static fn isSet(flags: u32): bool { return (flags & 2048) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 2048; }
    pub static fn minKernel(): string { return "5.19"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_SINGLE_ISSUER` (bit 4096).
pub struct X86_64SetupSingleIssuerFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 4096; }
    pub static fn isSet(flags: u32): bool { return (flags & 4096) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 4096; }
    pub static fn minKernel(): string { return "6.0"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_DEFER_TASKRUN` (bit 8192).
pub struct X86_64SetupDeferTaskrunFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 8192; }
    pub static fn isSet(flags: u32): bool { return (flags & 8192) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 8192; }
    pub static fn minKernel(): string { return "6.1"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_NO_MMAP` (bit 16384).
pub struct X86_64SetupNoMmapFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 16384; }
    pub static fn isSet(flags: u32): bool { return (flags & 16384) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 16384; }
    pub static fn minKernel(): string { return "6.5"; }
}

/// `x86_64` setup flag guard for `IORING_SETUP_REGISTERED_FD_ONLY` (bit 32768).
pub struct X86_64SetupRegisteredFdOnlyFlag {
    pub enabled: bool;

    pub static fn mask(): u32 { return 32768; }
    pub static fn isSet(flags: u32): bool { return (flags & 32768) != 0; }
    pub static fn apply(flags: u32): u32 { return flags | 32768; }
    pub static fn minKernel(): string { return "6.5"; }
}

/// `x86_64` feature detector for `IORING_FEAT_SINGLE_MMAP` (bit 1).
pub struct X86_64FeatSingleMmapCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 1; }
    pub static fn isSupported(features: u32): bool { return (features & 1) != 0; }
    pub static fn minKernel(): string { return "5.4"; }
}

/// `x86_64` feature detector for `IORING_FEAT_NODROP` (bit 2).
pub struct X86_64FeatNodropCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 2; }
    pub static fn isSupported(features: u32): bool { return (features & 2) != 0; }
    pub static fn minKernel(): string { return "5.5"; }
}

/// `x86_64` feature detector for `IORING_FEAT_SUBMIT_STABLE` (bit 4).
pub struct X86_64FeatSubmitStableCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 4; }
    pub static fn isSupported(features: u32): bool { return (features & 4) != 0; }
    pub static fn minKernel(): string { return "5.5"; }
}

/// `x86_64` feature detector for `IORING_FEAT_RW_CUR_POS` (bit 8).
pub struct X86_64FeatRwCurPosCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 8; }
    pub static fn isSupported(features: u32): bool { return (features & 8) != 0; }
    pub static fn minKernel(): string { return "5.6"; }
}

/// `x86_64` feature detector for `IORING_FEAT_CUR_PERSONALITY` (bit 16).
pub struct X86_64FeatCurPersonalityCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 16; }
    pub static fn isSupported(features: u32): bool { return (features & 16) != 0; }
    pub static fn minKernel(): string { return "5.6"; }
}

/// `x86_64` feature detector for `IORING_FEAT_FAST_POLL` (bit 32).
pub struct X86_64FeatFastPollCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 32; }
    pub static fn isSupported(features: u32): bool { return (features & 32) != 0; }
    pub static fn minKernel(): string { return "5.7"; }
}

/// `x86_64` feature detector for `IORING_FEAT_POLL_32BITS` (bit 64).
pub struct X86_64FeatPoll32bitsCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 64; }
    pub static fn isSupported(features: u32): bool { return (features & 64) != 0; }
    pub static fn minKernel(): string { return "5.9"; }
}

/// `x86_64` feature detector for `IORING_FEAT_SQPOLL_NONFIXED` (bit 128).
pub struct X86_64FeatSqpollNonfixedCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 128; }
    pub static fn isSupported(features: u32): bool { return (features & 128) != 0; }
    pub static fn minKernel(): string { return "5.11"; }
}

/// `x86_64` feature detector for `IORING_FEAT_EXT_ARG` (bit 256).
pub struct X86_64FeatExtArgCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 256; }
    pub static fn isSupported(features: u32): bool { return (features & 256) != 0; }
    pub static fn minKernel(): string { return "5.11"; }
}

/// `x86_64` feature detector for `IORING_FEAT_NATIVE_WORKERS` (bit 512).
pub struct X86_64FeatNativeWorkersCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 512; }
    pub static fn isSupported(features: u32): bool { return (features & 512) != 0; }
    pub static fn minKernel(): string { return "5.12"; }
}

/// `x86_64` feature detector for `IORING_FEAT_RSRC_TAGS` (bit 1024).
pub struct X86_64FeatRsrcTagsCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 1024; }
    pub static fn isSupported(features: u32): bool { return (features & 1024) != 0; }
    pub static fn minKernel(): string { return "5.13"; }
}

/// `x86_64` feature detector for `IORING_FEAT_CQE_SKIP` (bit 2048).
pub struct X86_64FeatCqeSkipCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 2048; }
    pub static fn isSupported(features: u32): bool { return (features & 2048) != 0; }
    pub static fn minKernel(): string { return "5.17"; }
}

/// `x86_64` feature detector for `IORING_FEAT_LINKED_FILE` (bit 4096).
pub struct X86_64FeatLinkedFileCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 4096; }
    pub static fn isSupported(features: u32): bool { return (features & 4096) != 0; }
    pub static fn minKernel(): string { return "5.17"; }
}

/// `x86_64` feature detector for `IORING_FEAT_REG_REG_RING` (bit 8192).
pub struct X86_64FeatRegRegRingCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 8192; }
    pub static fn isSupported(features: u32): bool { return (features & 8192) != 0; }
    pub static fn minKernel(): string { return "6.3"; }
}

/// `x86_64` feature detector for `IORING_FEAT_MIN_TIMEOUT` (bit 16384).
pub struct X86_64FeatMinTimeoutCheck {
    pub supported: bool;

    pub static fn mask(): u32 { return 16384; }
    pub static fn isSupported(features: u32): bool { return (features & 16384) != 0; }
    pub static fn minKernel(): string { return "6.12"; }
}

