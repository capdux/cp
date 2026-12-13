// packages/io-uring/src/sys_loongarch64_abi.cp — Linux io_uring loongarch64 ABI constants & struct layouts
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/sys/sys_loongarch64.rs)

pub const ARCH_LOONGARCH64_NAME: string = "loongarch64";

pub const LOONGARCH64___NR_io_uring_setup: u32 = 425;
pub const LOONGARCH64___NR_io_uring_enter: u32 = 426;
pub const LOONGARCH64___NR_io_uring_register: u32 = 427;
pub const LOONGARCH64_IORING_RW_ATTR_FLAG_PI: u32 = 1;
pub const LOONGARCH64_IORING_FILE_INDEX_ALLOC: i32 = -1;
pub const LOONGARCH64_IORING_SETUP_IOPOLL: u32 = 1;
pub const LOONGARCH64_IORING_SETUP_SQPOLL: u32 = 2;
pub const LOONGARCH64_IORING_SETUP_SQ_AFF: u32 = 4;
pub const LOONGARCH64_IORING_SETUP_CQSIZE: u32 = 8;
pub const LOONGARCH64_IORING_SETUP_CLAMP: u32 = 16;
pub const LOONGARCH64_IORING_SETUP_ATTACH_WQ: u32 = 32;
pub const LOONGARCH64_IORING_SETUP_R_DISABLED: u32 = 64;
pub const LOONGARCH64_IORING_SETUP_SUBMIT_ALL: u32 = 128;
pub const LOONGARCH64_IORING_SETUP_COOP_TASKRUN: u32 = 256;
pub const LOONGARCH64_IORING_SETUP_TASKRUN_FLAG: u32 = 512;
pub const LOONGARCH64_IORING_SETUP_SQE128: u32 = 1024;
pub const LOONGARCH64_IORING_SETUP_CQE32: u32 = 2048;
pub const LOONGARCH64_IORING_SETUP_SINGLE_ISSUER: u32 = 4096;
pub const LOONGARCH64_IORING_SETUP_DEFER_TASKRUN: u32 = 8192;
pub const LOONGARCH64_IORING_SETUP_NO_MMAP: u32 = 16384;
pub const LOONGARCH64_IORING_SETUP_REGISTERED_FD_ONLY: u32 = 32768;
pub const LOONGARCH64_IORING_SETUP_NO_SQARRAY: u32 = 65536;
pub const LOONGARCH64_IORING_SETUP_HYBRID_IOPOLL: u32 = 131072;
pub const LOONGARCH64_IORING_URING_CMD_FIXED: u32 = 1;
pub const LOONGARCH64_IORING_URING_CMD_MASK: u32 = 1;
pub const LOONGARCH64_IORING_FSYNC_DATASYNC: u32 = 1;
pub const LOONGARCH64_IORING_TIMEOUT_ABS: u32 = 1;
pub const LOONGARCH64_IORING_TIMEOUT_UPDATE: u32 = 2;
pub const LOONGARCH64_IORING_TIMEOUT_BOOTTIME: u32 = 4;
pub const LOONGARCH64_IORING_TIMEOUT_REALTIME: u32 = 8;
pub const LOONGARCH64_IORING_LINK_TIMEOUT_UPDATE: u32 = 16;
pub const LOONGARCH64_IORING_TIMEOUT_ETIME_SUCCESS: u32 = 32;
pub const LOONGARCH64_IORING_TIMEOUT_MULTISHOT: u32 = 64;
pub const LOONGARCH64_IORING_TIMEOUT_CLOCK_MASK: u32 = 12;
pub const LOONGARCH64_IORING_TIMEOUT_UPDATE_MASK: u32 = 18;
pub const LOONGARCH64_SPLICE_F_FD_IN_FIXED: u32 = 2147483648;
pub const LOONGARCH64_IORING_POLL_ADD_MULTI: u32 = 1;
pub const LOONGARCH64_IORING_POLL_UPDATE_EVENTS: u32 = 2;
pub const LOONGARCH64_IORING_POLL_UPDATE_USER_DATA: u32 = 4;
pub const LOONGARCH64_IORING_POLL_ADD_LEVEL: u32 = 8;
pub const LOONGARCH64_IORING_ASYNC_CANCEL_ALL: u32 = 1;
pub const LOONGARCH64_IORING_ASYNC_CANCEL_FD: u32 = 2;
pub const LOONGARCH64_IORING_ASYNC_CANCEL_ANY: u32 = 4;
pub const LOONGARCH64_IORING_ASYNC_CANCEL_FD_FIXED: u32 = 8;
pub const LOONGARCH64_IORING_ASYNC_CANCEL_USERDATA: u32 = 16;
pub const LOONGARCH64_IORING_ASYNC_CANCEL_OP: u32 = 32;
pub const LOONGARCH64_IORING_RECVSEND_POLL_FIRST: u32 = 1;
pub const LOONGARCH64_IORING_RECV_MULTISHOT: u32 = 2;
pub const LOONGARCH64_IORING_RECVSEND_FIXED_BUF: u32 = 4;
pub const LOONGARCH64_IORING_SEND_ZC_REPORT_USAGE: u32 = 8;
pub const LOONGARCH64_IORING_RECVSEND_BUNDLE: u32 = 16;
pub const LOONGARCH64_IORING_NOTIF_USAGE_ZC_COPIED: u32 = 2147483648;
pub const LOONGARCH64_IORING_ACCEPT_MULTISHOT: u32 = 1;
pub const LOONGARCH64_IORING_ACCEPT_DONTWAIT: u32 = 2;
pub const LOONGARCH64_IORING_ACCEPT_POLL_FIRST: u32 = 4;
pub const LOONGARCH64_IORING_MSG_RING_CQE_SKIP: u32 = 1;
pub const LOONGARCH64_IORING_MSG_RING_FLAGS_PASS: u32 = 2;
pub const LOONGARCH64_IORING_FIXED_FD_NO_CLOEXEC: u32 = 1;
pub const LOONGARCH64_IORING_NOP_INJECT_RESULT: u32 = 1;
pub const LOONGARCH64_IORING_NOP_FILE: u32 = 2;
pub const LOONGARCH64_IORING_NOP_FIXED_FILE: u32 = 4;
pub const LOONGARCH64_IORING_NOP_FIXED_BUFFER: u32 = 8;
pub const LOONGARCH64_IORING_CQE_F_BUFFER: u32 = 1;
pub const LOONGARCH64_IORING_CQE_F_MORE: u32 = 2;
pub const LOONGARCH64_IORING_CQE_F_SOCK_NONEMPTY: u32 = 4;
pub const LOONGARCH64_IORING_CQE_F_NOTIF: u32 = 8;
pub const LOONGARCH64_IORING_CQE_F_BUF_MORE: u32 = 16;
pub const LOONGARCH64_IORING_CQE_BUFFER_SHIFT: u32 = 16;
pub const LOONGARCH64_IORING_OFF_SQ_RING: u32 = 0;
pub const LOONGARCH64_IORING_OFF_CQ_RING: u32 = 134217728;
pub const LOONGARCH64_IORING_OFF_SQES: u32 = 268435456;
pub const LOONGARCH64_IORING_OFF_PBUF_RING: u32 = 2147483648;
pub const LOONGARCH64_IORING_OFF_PBUF_SHIFT: u32 = 16;
pub const LOONGARCH64_IORING_OFF_MMAP_MASK: u32 = 4160749568;
pub const LOONGARCH64_IORING_SQ_NEED_WAKEUP: u32 = 1;
pub const LOONGARCH64_IORING_SQ_CQ_OVERFLOW: u32 = 2;
pub const LOONGARCH64_IORING_SQ_TASKRUN: u32 = 4;
pub const LOONGARCH64_IORING_CQ_EVENTFD_DISABLED: u32 = 1;
pub const LOONGARCH64_IORING_ENTER_GETEVENTS: u32 = 1;
pub const LOONGARCH64_IORING_ENTER_SQ_WAKEUP: u32 = 2;
pub const LOONGARCH64_IORING_ENTER_SQ_WAIT: u32 = 4;
pub const LOONGARCH64_IORING_ENTER_EXT_ARG: u32 = 8;
pub const LOONGARCH64_IORING_ENTER_REGISTERED_RING: u32 = 16;
pub const LOONGARCH64_IORING_ENTER_ABS_TIMER: u32 = 32;
pub const LOONGARCH64_IORING_ENTER_EXT_ARG_REG: u32 = 64;
pub const LOONGARCH64_IORING_ENTER_NO_IOWAIT: u32 = 128;
pub const LOONGARCH64_IORING_FEAT_SINGLE_MMAP: u32 = 1;
pub const LOONGARCH64_IORING_FEAT_NODROP: u32 = 2;
pub const LOONGARCH64_IORING_FEAT_SUBMIT_STABLE: u32 = 4;
pub const LOONGARCH64_IORING_FEAT_RW_CUR_POS: u32 = 8;
pub const LOONGARCH64_IORING_FEAT_CUR_PERSONALITY: u32 = 16;
pub const LOONGARCH64_IORING_FEAT_FAST_POLL: u32 = 32;
pub const LOONGARCH64_IORING_FEAT_POLL_32BITS: u32 = 64;
pub const LOONGARCH64_IORING_FEAT_SQPOLL_NONFIXED: u32 = 128;
pub const LOONGARCH64_IORING_FEAT_EXT_ARG: u32 = 256;
pub const LOONGARCH64_IORING_FEAT_NATIVE_WORKERS: u32 = 512;
pub const LOONGARCH64_IORING_FEAT_RSRC_TAGS: u32 = 1024;
pub const LOONGARCH64_IORING_FEAT_CQE_SKIP: u32 = 2048;
pub const LOONGARCH64_IORING_FEAT_LINKED_FILE: u32 = 4096;
pub const LOONGARCH64_IORING_FEAT_REG_REG_RING: u32 = 8192;
pub const LOONGARCH64_IORING_FEAT_RECVSEND_BUNDLE: u32 = 16384;
pub const LOONGARCH64_IORING_FEAT_MIN_TIMEOUT: u32 = 32768;
pub const LOONGARCH64_IORING_FEAT_RW_ATTR: u32 = 65536;
pub const LOONGARCH64_IORING_FEAT_NO_IOWAIT: u32 = 131072;
pub const LOONGARCH64_IORING_RSRC_REGISTER_SPARSE: u32 = 1;
pub const LOONGARCH64_IORING_REGISTER_FILES_SKIP: i32 = -2;
pub const LOONGARCH64_IO_URING_OP_SUPPORTED: u32 = 1;
pub const LOONGARCH64_IORING_ZCRX_AREA_SHIFT: u32 = 48;
pub const LOONGARCH64_IOSQE_FIXED_FILE_BIT: u32 = 0;
pub const LOONGARCH64_IOSQE_IO_DRAIN_BIT: u32 = 1;
pub const LOONGARCH64_IOSQE_IO_LINK_BIT: u32 = 2;
pub const LOONGARCH64_IOSQE_IO_HARDLINK_BIT: u32 = 3;
pub const LOONGARCH64_IOSQE_ASYNC_BIT: u32 = 4;
pub const LOONGARCH64_IOSQE_BUFFER_SELECT_BIT: u32 = 5;
pub const LOONGARCH64_IOSQE_CQE_SKIP_SUCCESS_BIT: u32 = 6;
pub const LOONGARCH64_IORING_OP_NOP: u32 = 0;
pub const LOONGARCH64_IORING_OP_READV: u32 = 1;
pub const LOONGARCH64_IORING_OP_WRITEV: u32 = 2;
pub const LOONGARCH64_IORING_OP_FSYNC: u32 = 3;
pub const LOONGARCH64_IORING_OP_READ_FIXED: u32 = 4;
pub const LOONGARCH64_IORING_OP_WRITE_FIXED: u32 = 5;
pub const LOONGARCH64_IORING_OP_POLL_ADD: u32 = 6;
pub const LOONGARCH64_IORING_OP_POLL_REMOVE: u32 = 7;
pub const LOONGARCH64_IORING_OP_SYNC_FILE_RANGE: u32 = 8;
pub const LOONGARCH64_IORING_OP_SENDMSG: u32 = 9;
pub const LOONGARCH64_IORING_OP_RECVMSG: u32 = 10;
pub const LOONGARCH64_IORING_OP_TIMEOUT: u32 = 11;
pub const LOONGARCH64_IORING_OP_TIMEOUT_REMOVE: u32 = 12;
pub const LOONGARCH64_IORING_OP_ACCEPT: u32 = 13;
pub const LOONGARCH64_IORING_OP_ASYNC_CANCEL: u32 = 14;
pub const LOONGARCH64_IORING_OP_LINK_TIMEOUT: u32 = 15;
pub const LOONGARCH64_IORING_OP_CONNECT: u32 = 16;
pub const LOONGARCH64_IORING_OP_FALLOCATE: u32 = 17;
pub const LOONGARCH64_IORING_OP_OPENAT: u32 = 18;
pub const LOONGARCH64_IORING_OP_CLOSE: u32 = 19;
pub const LOONGARCH64_IORING_OP_FILES_UPDATE: u32 = 20;
pub const LOONGARCH64_IORING_OP_STATX: u32 = 21;
pub const LOONGARCH64_IORING_OP_READ: u32 = 22;
pub const LOONGARCH64_IORING_OP_WRITE: u32 = 23;
pub const LOONGARCH64_IORING_OP_FADVISE: u32 = 24;
pub const LOONGARCH64_IORING_OP_MADVISE: u32 = 25;
pub const LOONGARCH64_IORING_OP_SEND: u32 = 26;
pub const LOONGARCH64_IORING_OP_RECV: u32 = 27;
pub const LOONGARCH64_IORING_OP_OPENAT2: u32 = 28;
pub const LOONGARCH64_IORING_OP_EPOLL_CTL: u32 = 29;
pub const LOONGARCH64_IORING_OP_SPLICE: u32 = 30;
pub const LOONGARCH64_IORING_OP_PROVIDE_BUFFERS: u32 = 31;
pub const LOONGARCH64_IORING_OP_REMOVE_BUFFERS: u32 = 32;
pub const LOONGARCH64_IORING_OP_TEE: u32 = 33;
pub const LOONGARCH64_IORING_OP_SHUTDOWN: u32 = 34;
pub const LOONGARCH64_IORING_OP_RENAMEAT: u32 = 35;
pub const LOONGARCH64_IORING_OP_UNLINKAT: u32 = 36;
pub const LOONGARCH64_IORING_OP_MKDIRAT: u32 = 37;
pub const LOONGARCH64_IORING_OP_SYMLINKAT: u32 = 38;
pub const LOONGARCH64_IORING_OP_LINKAT: u32 = 39;
pub const LOONGARCH64_IORING_OP_MSG_RING: u32 = 40;
pub const LOONGARCH64_IORING_OP_FSETXATTR: u32 = 41;
pub const LOONGARCH64_IORING_OP_SETXATTR: u32 = 42;
pub const LOONGARCH64_IORING_OP_FGETXATTR: u32 = 43;
pub const LOONGARCH64_IORING_OP_GETXATTR: u32 = 44;
pub const LOONGARCH64_IORING_OP_SOCKET: u32 = 45;
pub const LOONGARCH64_IORING_OP_URING_CMD: u32 = 46;
pub const LOONGARCH64_IORING_OP_SEND_ZC: u32 = 47;
pub const LOONGARCH64_IORING_OP_SENDMSG_ZC: u32 = 48;
pub const LOONGARCH64_IORING_OP_READ_MULTISHOT: u32 = 49;
pub const LOONGARCH64_IORING_OP_WAITID: u32 = 50;
pub const LOONGARCH64_IORING_OP_FUTEX_WAIT: u32 = 51;
pub const LOONGARCH64_IORING_OP_FUTEX_WAKE: u32 = 52;
pub const LOONGARCH64_IORING_OP_FUTEX_WAITV: u32 = 53;
pub const LOONGARCH64_IORING_OP_FIXED_FD_INSTALL: u32 = 54;
pub const LOONGARCH64_IORING_OP_FTRUNCATE: u32 = 55;
pub const LOONGARCH64_IORING_OP_BIND: u32 = 56;
pub const LOONGARCH64_IORING_OP_LISTEN: u32 = 57;
pub const LOONGARCH64_IORING_OP_RECV_ZC: u32 = 58;
pub const LOONGARCH64_IORING_OP_EPOLL_WAIT: u32 = 59;
pub const LOONGARCH64_IORING_OP_READV_FIXED: u32 = 60;
pub const LOONGARCH64_IORING_OP_WRITEV_FIXED: u32 = 61;
pub const LOONGARCH64_IORING_OP_PIPE: u32 = 62;
pub const LOONGARCH64_IORING_OP_LAST: u32 = 63;
pub const LOONGARCH64_IORING_MSG_DATA: u32 = 0;
pub const LOONGARCH64_IORING_MSG_SEND_FD: u32 = 1;
pub const LOONGARCH64_IORING_REGISTER_BUFFERS: u32 = 0;
pub const LOONGARCH64_IORING_UNREGISTER_BUFFERS: u32 = 1;
pub const LOONGARCH64_IORING_REGISTER_FILES: u32 = 2;
pub const LOONGARCH64_IORING_UNREGISTER_FILES: u32 = 3;
pub const LOONGARCH64_IORING_REGISTER_EVENTFD: u32 = 4;
pub const LOONGARCH64_IORING_UNREGISTER_EVENTFD: u32 = 5;
pub const LOONGARCH64_IORING_REGISTER_FILES_UPDATE: u32 = 6;
pub const LOONGARCH64_IORING_REGISTER_EVENTFD_ASYNC: u32 = 7;
pub const LOONGARCH64_IORING_REGISTER_PROBE: u32 = 8;
pub const LOONGARCH64_IORING_REGISTER_PERSONALITY: u32 = 9;
pub const LOONGARCH64_IORING_UNREGISTER_PERSONALITY: u32 = 10;
pub const LOONGARCH64_IORING_REGISTER_RESTRICTIONS: u32 = 11;
pub const LOONGARCH64_IORING_REGISTER_ENABLE_RINGS: u32 = 12;
pub const LOONGARCH64_IORING_REGISTER_FILES2: u32 = 13;
pub const LOONGARCH64_IORING_REGISTER_FILES_UPDATE2: u32 = 14;
pub const LOONGARCH64_IORING_REGISTER_BUFFERS2: u32 = 15;
pub const LOONGARCH64_IORING_REGISTER_BUFFERS_UPDATE: u32 = 16;
pub const LOONGARCH64_IORING_REGISTER_IOWQ_AFF: u32 = 17;
pub const LOONGARCH64_IORING_UNREGISTER_IOWQ_AFF: u32 = 18;
pub const LOONGARCH64_IORING_REGISTER_IOWQ_MAX_WORKERS: u32 = 19;
pub const LOONGARCH64_IORING_REGISTER_RING_FDS: u32 = 20;
pub const LOONGARCH64_IORING_UNREGISTER_RING_FDS: u32 = 21;
pub const LOONGARCH64_IORING_REGISTER_PBUF_RING: u32 = 22;
pub const LOONGARCH64_IORING_UNREGISTER_PBUF_RING: u32 = 23;
pub const LOONGARCH64_IORING_REGISTER_SYNC_CANCEL: u32 = 24;
pub const LOONGARCH64_IORING_REGISTER_FILE_ALLOC_RANGE: u32 = 25;
pub const LOONGARCH64_IORING_REGISTER_PBUF_STATUS: u32 = 26;
pub const LOONGARCH64_IORING_REGISTER_NAPI: u32 = 27;
pub const LOONGARCH64_IORING_UNREGISTER_NAPI: u32 = 28;
pub const LOONGARCH64_IORING_REGISTER_CLOCK: u32 = 29;
pub const LOONGARCH64_IORING_REGISTER_CLONE_BUFFERS: u32 = 30;
pub const LOONGARCH64_IORING_REGISTER_SEND_MSG_RING: u32 = 31;
pub const LOONGARCH64_IORING_REGISTER_ZCRX_IFQ: u32 = 32;
pub const LOONGARCH64_IORING_REGISTER_RESIZE_RINGS: u32 = 33;
pub const LOONGARCH64_IORING_REGISTER_MEM_REGION: u32 = 34;
pub const LOONGARCH64_IORING_REGISTER_LAST: u32 = 35;
pub const LOONGARCH64_IORING_REGISTER_USE_REGISTERED_RING: u32 = 2147483648;
pub const LOONGARCH64_IORING_MEM_REGION_TYPE_USER: u32 = 1;
pub const LOONGARCH64_IORING_MEM_REGION_REG_WAIT_ARG: u32 = 1;
pub const LOONGARCH64_IORING_REGISTER_SRC_REGISTERED: u32 = 1;
pub const LOONGARCH64_IORING_REGISTER_DST_REPLACE: u32 = 2;
pub const LOONGARCH64_IOU_PBUF_RING_MMAP: u32 = 1;
pub const LOONGARCH64_IOU_PBUF_RING_INC: u32 = 2;
pub const LOONGARCH64_IO_URING_NAPI_REGISTER_OP: u32 = 0;
pub const LOONGARCH64_IO_URING_NAPI_STATIC_ADD_ID: u32 = 1;
pub const LOONGARCH64_IO_URING_NAPI_STATIC_DEL_ID: u32 = 2;
pub const LOONGARCH64_IO_URING_NAPI_TRACKING_DYNAMIC: u32 = 0;
pub const LOONGARCH64_IO_URING_NAPI_TRACKING_STATIC: u32 = 1;
pub const LOONGARCH64_IO_URING_NAPI_TRACKING_INACTIVE: u32 = 255;
pub const LOONGARCH64_IORING_RESTRICTION_REGISTER_OP: u32 = 0;
pub const LOONGARCH64_IORING_RESTRICTION_SQE_OP: u32 = 1;
pub const LOONGARCH64_IORING_RESTRICTION_SQE_FLAGS_ALLOWED: u32 = 2;
pub const LOONGARCH64_IORING_RESTRICTION_SQE_FLAGS_REQUIRED: u32 = 3;
pub const LOONGARCH64_IORING_RESTRICTION_LAST: u32 = 4;
pub const LOONGARCH64_IORING_REG_WAIT_TS: u32 = 1;
pub const LOONGARCH64_SOCKET_URING_OP_SIOCINQ: u32 = 0;
pub const LOONGARCH64_SOCKET_URING_OP_SIOCOUTQ: u32 = 1;
pub const LOONGARCH64_SOCKET_URING_OP_GETSOCKOPT: u32 = 2;
pub const LOONGARCH64_SOCKET_URING_OP_SETSOCKOPT: u32 = 3;
pub const LOONGARCH64_IORING_ZCRX_AREA_DMABUF: u32 = 1;

/// Struct ABI size and alignment descriptor for `loongarch64`.
pub struct Loongarch64StructLayout {
    pub name: string;
    pub size_bytes: usize;
    pub align_bytes: usize;
}

/// Looks up Linux `loongarch64` ABI size and alignment for an io_uring C struct.
pub fn lookupLoongarch64Layout(struct_name: string): Loongarch64StructLayout? {
    if (struct_name == "__kernel_timespec") {
        return Loongarch64StructLayout { name: "__kernel_timespec", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "futex_waitv") {
        return Loongarch64StructLayout { name: "futex_waitv", size_bytes: 24, align_bytes: 8 };
    }
    if (struct_name == "io_cqring_offsets") {
        return Loongarch64StructLayout { name: "io_cqring_offsets", size_bytes: 40, align_bytes: 8 };
    }
    if (struct_name == "io_sqring_offsets") {
        return Loongarch64StructLayout { name: "io_sqring_offsets", size_bytes: 40, align_bytes: 8 };
    }
    if (struct_name == "io_uring_attr_pi") {
        return Loongarch64StructLayout { name: "io_uring_attr_pi", size_bytes: 32, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf") {
        return Loongarch64StructLayout { name: "io_uring_buf", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf_reg") {
        return Loongarch64StructLayout { name: "io_uring_buf_reg", size_bytes: 40, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf_ring") {
        return Loongarch64StructLayout { name: "io_uring_buf_ring", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_buf_ring__bindgen_ty_1", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_1", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_2") {
        return Loongarch64StructLayout { name: "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_2", size_bytes: 0, align_bytes: 8 };
    }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_2__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_2__bindgen_ty_1", size_bytes: 0, align_bytes: 1 };
    }
    if (struct_name == "io_uring_buf_status") {
        return Loongarch64StructLayout { name: "io_uring_buf_status", size_bytes: 40, align_bytes: 4 };
    }
    if (struct_name == "io_uring_clock_register") {
        return Loongarch64StructLayout { name: "io_uring_clock_register", size_bytes: 16, align_bytes: 4 };
    }
    if (struct_name == "io_uring_clone_buffers") {
        return Loongarch64StructLayout { name: "io_uring_clone_buffers", size_bytes: 32, align_bytes: 4 };
    }
    if (struct_name == "io_uring_cqe") {
        return Loongarch64StructLayout { name: "io_uring_cqe", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_file_index_range") {
        return Loongarch64StructLayout { name: "io_uring_file_index_range", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_files_update") {
        return Loongarch64StructLayout { name: "io_uring_files_update", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_getevents_arg") {
        return Loongarch64StructLayout { name: "io_uring_getevents_arg", size_bytes: 24, align_bytes: 8 };
    }
    if (struct_name == "io_uring_mem_region_reg") {
        return Loongarch64StructLayout { name: "io_uring_mem_region_reg", size_bytes: 32, align_bytes: 8 };
    }
    if (struct_name == "io_uring_napi") {
        return Loongarch64StructLayout { name: "io_uring_napi", size_bytes: 16, align_bytes: 4 };
    }
    if (struct_name == "io_uring_params") {
        return Loongarch64StructLayout { name: "io_uring_params", size_bytes: 120, align_bytes: 8 };
    }
    if (struct_name == "io_uring_probe") {
        return Loongarch64StructLayout { name: "io_uring_probe", size_bytes: 16, align_bytes: 4 };
    }
    if (struct_name == "io_uring_probe_op") {
        return Loongarch64StructLayout { name: "io_uring_probe_op", size_bytes: 8, align_bytes: 4 };
    }
    if (struct_name == "io_uring_recvmsg_out") {
        return Loongarch64StructLayout { name: "io_uring_recvmsg_out", size_bytes: 16, align_bytes: 4 };
    }
    if (struct_name == "io_uring_reg_wait") {
        return Loongarch64StructLayout { name: "io_uring_reg_wait", size_bytes: 64, align_bytes: 8 };
    }
    if (struct_name == "io_uring_region_desc") {
        return Loongarch64StructLayout { name: "io_uring_region_desc", size_bytes: 64, align_bytes: 8 };
    }
    if (struct_name == "io_uring_restriction") {
        return Loongarch64StructLayout { name: "io_uring_restriction", size_bytes: 16, align_bytes: 4 };
    }
    if (struct_name == "io_uring_restriction__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_restriction__bindgen_ty_1", size_bytes: 1, align_bytes: 1 };
    }
    if (struct_name == "io_uring_rsrc_register") {
        return Loongarch64StructLayout { name: "io_uring_rsrc_register", size_bytes: 32, align_bytes: 8 };
    }
    if (struct_name == "io_uring_rsrc_update") {
        return Loongarch64StructLayout { name: "io_uring_rsrc_update", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_rsrc_update2") {
        return Loongarch64StructLayout { name: "io_uring_rsrc_update2", size_bytes: 32, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sqe") {
        return Loongarch64StructLayout { name: "io_uring_sqe", size_bytes: 64, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_1", size_bytes: 8, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_1__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_1__bindgen_ty_1", size_bytes: 8, align_bytes: 4 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_2") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_2", size_bytes: 8, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_2__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_2__bindgen_ty_1", size_bytes: 8, align_bytes: 4 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_3") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_3", size_bytes: 4, align_bytes: 4 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_4") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_4", size_bytes: 2, align_bytes: 1 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_5") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_5", size_bytes: 4, align_bytes: 4 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_5__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_5__bindgen_ty_1", size_bytes: 4, align_bytes: 2 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_5__bindgen_ty_2") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_5__bindgen_ty_2", size_bytes: 4, align_bytes: 1 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_6") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_6", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_6__bindgen_ty_1") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_6__bindgen_ty_1", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sqe__bindgen_ty_6__bindgen_ty_2") {
        return Loongarch64StructLayout { name: "io_uring_sqe__bindgen_ty_6__bindgen_ty_2", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_sync_cancel_reg") {
        return Loongarch64StructLayout { name: "io_uring_sync_cancel_reg", size_bytes: 64, align_bytes: 8 };
    }
    if (struct_name == "io_uring_zcrx_area_reg") {
        return Loongarch64StructLayout { name: "io_uring_zcrx_area_reg", size_bytes: 48, align_bytes: 8 };
    }
    if (struct_name == "io_uring_zcrx_cqe") {
        return Loongarch64StructLayout { name: "io_uring_zcrx_cqe", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "io_uring_zcrx_ifq_reg") {
        return Loongarch64StructLayout { name: "io_uring_zcrx_ifq_reg", size_bytes: 96, align_bytes: 8 };
    }
    if (struct_name == "io_uring_zcrx_offsets") {
        return Loongarch64StructLayout { name: "io_uring_zcrx_offsets", size_bytes: 32, align_bytes: 8 };
    }
    if (struct_name == "io_uring_zcrx_rqe") {
        return Loongarch64StructLayout { name: "io_uring_zcrx_rqe", size_bytes: 16, align_bytes: 8 };
    }
    if (struct_name == "open_how") {
        return Loongarch64StructLayout { name: "open_how", size_bytes: 24, align_bytes: 8 };
    }
    return null;
}

/// Total number of verified `loongarch64` io_uring ABI struct layouts.
pub const LOONGARCH64_LAYOUT_COUNT: usize = 52;

