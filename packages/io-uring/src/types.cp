// packages/io-uring/src/types.cp — Safe io_uring wrapper types (Fd, Fixed, Timespec, OpenHow, CancelBuilder, Napi, etc.)
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/types.rs)

import {
    KernelTimespec,
    RawOpenHow,
    IoUringBuf,
    RawFutexWaitV,
    RawIoUringNapi,
    RawRecvMsgOut,
} from "./sys_structs.cp";
import {
    IORING_ASYNC_CANCEL_ALL,
    IORING_ASYNC_CANCEL_FD,
    IORING_ASYNC_CANCEL_ANY,
    IORING_ASYNC_CANCEL_FD_FIXED,
    IORING_ASYNC_CANCEL_USERDATA,
    IORING_ASYNC_CANCEL_OP,
    IORING_FILE_INDEX_ALLOC,
    IORING_ZCRX_AREA_SHIFT,
} from "./sys_consts.cp";

/// Type alias for `RWF_*` read/write flags.
pub type RwFlags = u32;

/// Zero-copy RX area mask matching `io_uring::types::IORING_ZCRX_AREA_MASK`.
pub const IORING_ZCRX_AREA_MASK: u64 = 0xFFFF000000000000;

/// Raw file descriptor wrapper (`io_uring::types::Fd`).
pub struct Fd {
    pub raw_fd: i32;

    pub static fn new(fd: i32): Fd {
        return Fd { raw_fd: fd };
    }

    pub fn asRaw(): i32 {
        return _.raw_fd;
    }
}

/// Registered fixed file table index wrapper (`io_uring::types::Fixed`).
pub struct Fixed {
    pub index: u32;

    pub static fn new(idx: u32): Fixed {
        return Fixed { index: idx };
    }

    pub fn asU32(): u32 {
        return _.index;
    }
}

/// Target file descriptor selector: either an OS `Fd` or a registered `Fixed` slot.
pub struct TargetFd {
    pub is_fixed: bool;
    pub fd_value: i32;

    pub static fn fromFd(fd: Fd): TargetFd {
        return TargetFd { is_fixed: false, fd_value: fd.raw_fd };
    }

    pub static fn fromFixed(fixed: Fixed): TargetFd {
        return TargetFd { is_fixed: true, fd_value: fixed.index as i32 };
    }
}

/// Kernel timespec wrapper (`io_uring::types::Timespec`).
pub struct Timespec {
    pub inner: KernelTimespec;

    pub static fn new(): Timespec {
        return Timespec { inner: KernelTimespec.zeroed() };
    }

    pub static fn fromSecNsec(s: u64, ns: u32): Timespec {
        return Timespec {
            inner: KernelTimespec {
                tv_sec: s as i64,
                tv_nsec: ns as i64,
            },
        };
    }

    pub fn sec(*_, s: u64) {
        _.inner.tv_sec = s as i64;
    }

    pub fn nsec(*_, ns: u32) {
        _.inner.tv_nsec = ns as i64;
    }

    pub fn seconds(): i64 { return _.inner.tv_sec; }
    pub fn nanoseconds(): i64 { return _.inner.tv_nsec; }
}

/// Wrapper around Linux `open_how` (`io_uring::types::OpenHow`).
pub struct OpenHow {
    pub inner: RawOpenHow;

    pub static fn new(): OpenHow {
        return OpenHow { inner: RawOpenHow.zeroed() };
    }

    pub fn flags(*_, f: u64) { _.inner.flags = f; }
    pub fn mode(*_, m: u64) { _.inner.mode = m; }
    pub fn resolve(*_, r: u64) { _.inner.resolve = r; }
}

/// Arguments for `Submitter::submitWithArgs` (`io_uring::types::SubmitArgs`).
pub struct SubmitArgs {
    pub has_timespec: bool;
    pub timespec: Timespec;
    pub min_wait_usec: u32;
    pub has_sigmask: bool;
    pub sigmask_bits: u64;

    pub static fn new(): SubmitArgs {
        return SubmitArgs {
            has_timespec: false,
            timespec: Timespec.new(),
            min_wait_usec: 0,
            has_sigmask: false,
            sigmask_bits: 0,
        };
    }

    pub fn withTimespec(*_, ts: Timespec) {
        _.has_timespec = true;
        _.timespec = ts;
    }

    pub fn withMinWaitUsec(*_, usec: u32) {
        _.min_wait_usec = usec;
    }

    pub fn withSigmask(*_, mask: u64) {
        _.has_sigmask = true;
        _.sigmask_bits = mask;
    }
}

/// Provided buffer ring entry (`io_uring::types::BufRingEntry`).
pub struct BufRingEntry {
    pub inner: IoUringBuf;

    pub static fn new(a: u64, n: u32, b: u16): BufRingEntry {
        return BufRingEntry {
            inner: IoUringBuf { addr: a, len: n, bid: b, resv: 0 },
        };
    }

    pub fn setAddr(*_, a: u64) { _.inner.addr = a; }
    pub fn setLen(*_, n: u32) { _.inner.len = n; }
    pub fn setBid(*_, b: u16) { _.inner.bid = b; }
    pub fn addr(): u64 { return _.inner.addr; }
    pub fn len(): u32 { return _.inner.len; }
    pub fn bid(): u16 { return _.inner.bid; }
}

/// Destination fixed-file slot for `IORING_OP_OPENAT` / `IORING_OP_ACCEPT` direct descriptors
/// (`io_uring::types::DestinationSlot`).
pub struct DestinationSlot {
    pub encoded_index: u32;

    pub static fn autoTarget(): DestinationSlot {
        return DestinationSlot { encoded_index: IORING_FILE_INDEX_ALLOC as u32 };
    }

    pub static fn tryFromSlotTarget(slot: u32): DestinationSlot? {
        if (slot == 0xFFFFFFFF) {
            return null;
        }
        return DestinationSlot { encoded_index: slot + 1 };
    }

    pub fn kernelIndexArg(): u32 {
        return _.encoded_index;
    }
}

/// Builder for `IORING_OP_ASYNC_CANCEL` and `IORING_REGISTER_SYNC_CANCEL`
/// (`io_uring::types::CancelBuilder`).
pub struct CancelBuilder {
    pub flags: u32;
    pub user_data: u64;
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub opcode_filter: u8;

    pub static fn any(): CancelBuilder {
        return CancelBuilder {
            flags: IORING_ASYNC_CANCEL_ANY,
            user_data: 0,
            fd: -1,
            is_fixed_fd: false,
            opcode_filter: 0,
        };
    }

    pub static fn userData(user_data: u64): CancelBuilder {
        return CancelBuilder {
            flags: IORING_ASYNC_CANCEL_USERDATA,
            user_data: user_data,
            fd: -1,
            is_fixed_fd: false,
            opcode_filter: 0,
        };
    }

    pub static fn forFd(target: TargetFd): CancelBuilder {
        let fl = IORING_ASYNC_CANCEL_FD;
        if (target.is_fixed) {
            fl = fl | IORING_ASYNC_CANCEL_FD_FIXED;
        }
        return CancelBuilder {
            flags: fl,
            user_data: 0,
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            opcode_filter: 0,
        };
    }

    pub fn all(*_) {
        _.flags = _.flags | IORING_ASYNC_CANCEL_ALL;
    }

    pub fn withOpcode(*_, op: u8) {
        _.opcode_filter = op;
        _.flags = _.flags | IORING_ASYNC_CANCEL_OP;
    }
}

/// Futex waitv specification (`io_uring::types::FutexWaitV`).
pub struct FutexWaitV {
    pub inner: RawFutexWaitV;

    pub static fn new(val: u64, uaddr: u64, flags: u32): FutexWaitV {
        return FutexWaitV {
            inner: RawFutexWaitV { val: val, uaddr: uaddr, flags: flags, reserved: 0 },
        };
    }
}

/// NAPI tracking strategy (`io_uring::types::NapiTracking`).
pub enum NapiTracking {
    Dynamic,
    Static,
}

/// NAPI busy-polling configuration (`io_uring::types::Napi`).
pub struct Napi {
    pub inner: RawIoUringNapi;

    pub static fn new(): Napi {
        return Napi { inner: RawIoUringNapi.zeroed() };
    }

    pub fn busyPollTo(*_, usec: u32) { _.inner.busy_poll_to = usec; }
    pub fn preferBusyPoll(*_, prefer: bool) {
        if (prefer) { _.inner.prefer_busy_poll = 1; } else { _.inner.prefer_busy_poll = 0; }
    }
    pub fn tracking(*_, mode: NapiTracking) {
        if (mode == NapiTracking.Static) { _.inner.op_param = 1; } else { _.inner.op_param = 0; }
    }
}

/// Parsed `io_uring_recvmsg_out` header (`io_uring::types::RecvMsgOut`).
pub struct RecvMsgOut {
    pub header: RawRecvMsgOut;
    pub is_name_data_truncated: bool;
    pub is_control_data_truncated: bool;
    pub is_payload_truncated: bool;

    pub static fn parse(hdr: RawRecvMsgOut, expected_name_len: u32, expected_ctrl_len: u32, buf_len: usize): RecvMsgOut {
        let total_needed: usize = 16 + (expected_name_len as usize) + (expected_ctrl_len as usize) + (hdr.payloadlen as usize);
        return RecvMsgOut {
            header: hdr,
            is_name_data_truncated: hdr.namelen > expected_name_len,
            is_control_data_truncated: hdr.controllen > expected_ctrl_len,
            is_payload_truncated: total_needed > buf_len,
        };
    }

    pub fn incomingNameLen(): u32 { return _.header.namelen; }
    pub fn incomingControlLen(): u32 { return _.header.controllen; }
    pub fn incomingPayloadLen(): u32 { return _.header.payloadlen; }
    pub fn flags(): u32 { return _.header.flags; }
}
