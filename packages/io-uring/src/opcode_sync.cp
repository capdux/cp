// packages/io-uring/src/opcode_sync.cp — Timer, Cancellation, Futex, MsgRing & UringCmd Opcodes
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/opcode.rs)

import { IoUringSqe } from "./sys_structs.cp";
import { SqeEntry, SqueueFlags } from "./squeue.cp";
import { TargetFd, Fd, Fixed } from "./types.cp";
import { IOSQE_FIXED_FILE, IOSQE_BUFFER_SELECT } from "./sys_consts.cp";

/// Typed builder for `IORING_OP_TIMEOUT` (opcode 11): Arm a relative or absolute kernel timer.
pub struct OpTimeout {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 11; }
    pub static fn opcodeName(): string { return "IORING_OP_TIMEOUT"; }
    pub static fn description(): string { return "Arm a relative or absolute kernel timer"; }

    pub static fn new(): OpTimeout {
        return OpTimeout {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 11;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_TIMEOUT_REMOVE` (opcode 12): Cancel or update an existing timeout.
pub struct OpTimeoutRemove {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 12; }
    pub static fn opcodeName(): string { return "IORING_OP_TIMEOUT_REMOVE"; }
    pub static fn description(): string { return "Cancel or update an existing timeout"; }

    pub static fn new(): OpTimeoutRemove {
        return OpTimeoutRemove {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 12;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_ASYNC_CANCEL` (opcode 14): Cancel an in-flight asynchronous request.
pub struct OpAsyncCancel {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 14; }
    pub static fn opcodeName(): string { return "IORING_OP_ASYNC_CANCEL"; }
    pub static fn description(): string { return "Cancel an in-flight asynchronous request"; }

    pub static fn new(): OpAsyncCancel {
        return OpAsyncCancel {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 14;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_LINK_TIMEOUT` (opcode 15): Attach a timeout to a linked SQE chain.
pub struct OpLinkTimeout {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 15; }
    pub static fn opcodeName(): string { return "IORING_OP_LINK_TIMEOUT"; }
    pub static fn description(): string { return "Attach a timeout to a linked SQE chain"; }

    pub static fn new(): OpLinkTimeout {
        return OpLinkTimeout {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 15;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_MSG_RING` (opcode 40): Post a CQE data message into another io_uring.
pub struct OpMsgRingData {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 40; }
    pub static fn opcodeName(): string { return "IORING_OP_MSG_RING"; }
    pub static fn description(): string { return "Post a CQE data message into another io_uring"; }

    pub static fn new(target: TargetFd): OpMsgRingData {
        return OpMsgRingData {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpMsgRingData {
        return OpMsgRingData.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpMsgRingData {
        return OpMsgRingData.new(TargetFd.fromFixed(fixed));
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 40;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_MSG_RING` (opcode 40): Send a fixed file descriptor to another io_uring.
pub struct OpMsgRingSendFd {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 40; }
    pub static fn opcodeName(): string { return "IORING_OP_MSG_RING"; }
    pub static fn description(): string { return "Send a fixed file descriptor to another io_uring"; }

    pub static fn new(target: TargetFd): OpMsgRingSendFd {
        return OpMsgRingSendFd {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpMsgRingSendFd {
        return OpMsgRingSendFd.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpMsgRingSendFd {
        return OpMsgRingSendFd.new(TargetFd.fromFixed(fixed));
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 40;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_URING_CMD` (opcode 46): Passthrough 16-byte device/socket uring_cmd.
pub struct OpUringCmd16 {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 46; }
    pub static fn opcodeName(): string { return "IORING_OP_URING_CMD"; }
    pub static fn description(): string { return "Passthrough 16-byte device/socket uring_cmd"; }

    pub static fn new(target: TargetFd): OpUringCmd16 {
        return OpUringCmd16 {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpUringCmd16 {
        return OpUringCmd16.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpUringCmd16 {
        return OpUringCmd16.new(TargetFd.fromFixed(fixed));
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 46;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_URING_CMD` (opcode 46): Passthrough 80-byte SQE128 uring_cmd.
pub struct OpUringCmd80 {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 46; }
    pub static fn opcodeName(): string { return "IORING_OP_URING_CMD"; }
    pub static fn description(): string { return "Passthrough 80-byte SQE128 uring_cmd"; }

    pub static fn new(target: TargetFd): OpUringCmd80 {
        return OpUringCmd80 {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpUringCmd80 {
        return OpUringCmd80.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpUringCmd80 {
        return OpUringCmd80.new(TargetFd.fromFixed(fixed));
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 46;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_WAITID` (opcode 50): Asynchronously wait for child process state change.
pub struct OpWaitId {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 50; }
    pub static fn opcodeName(): string { return "IORING_OP_WAITID"; }
    pub static fn description(): string { return "Asynchronously wait for child process state change"; }

    pub static fn new(): OpWaitId {
        return OpWaitId {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 50;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_FUTEX_WAIT` (opcode 51): Wait on a userspace futex word.
pub struct OpFutexWait {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 51; }
    pub static fn opcodeName(): string { return "IORING_OP_FUTEX_WAIT"; }
    pub static fn description(): string { return "Wait on a userspace futex word"; }

    pub static fn new(): OpFutexWait {
        return OpFutexWait {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 51;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_FUTEX_WAKE` (opcode 52): Wake waiters on a userspace futex word.
pub struct OpFutexWake {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 52; }
    pub static fn opcodeName(): string { return "IORING_OP_FUTEX_WAKE"; }
    pub static fn description(): string { return "Wake waiters on a userspace futex word"; }

    pub static fn new(): OpFutexWake {
        return OpFutexWake {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 52;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}

/// Typed builder for `IORING_OP_FUTEX_WAITV` (opcode 53): Wait on multiple futex words atomically.
pub struct OpFutexWaitV {
    pub fd: i32;
    pub is_fixed_fd: bool;
    pub addr: u64;
    pub addr2: u64;
    pub addr3: u64;
    pub len: u32;
    pub offset: u64;
    pub op_flags: u32;
    pub ioprio: u16;
    pub buf_index: u16;
    pub use_buf_group: bool;
    pub sqe_flags: u8;
    pub personality: u16;
    pub file_index: i32;
    pub user_data: u64;

    pub static fn opcode(): u8 { return 53; }
    pub static fn opcodeName(): string { return "IORING_OP_FUTEX_WAITV"; }
    pub static fn description(): string { return "Wait on multiple futex words atomically"; }

    pub static fn new(): OpFutexWaitV {
        return OpFutexWaitV {
            fd: -1, is_fixed_fd: false,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub fn setAddr(*_, a: u64) { _.addr = a; }
    pub fn setAddr2(*_, a: u64) { _.addr2 = a; }
    pub fn setAddr3(*_, a: u64) { _.addr3 = a; }
    pub fn setLen(*_, n: u32) { _.len = n; }
    pub fn setOffset(*_, off: u64) { _.offset = off; }
    pub fn setOpFlags(*_, f: u32) { _.op_flags = f; }
    pub fn setIoprio(*_, prio: u16) { _.ioprio = prio; }
    pub fn setBufIndex(*_, idx: u16) { _.buf_index = idx; }
    pub fn setBufGroup(*_, bgid: u16) { _.buf_index = bgid; _.use_buf_group = true; }
    pub fn setFlags(*_, fl: SqueueFlags) { _.sqe_flags = _.sqe_flags | fl.bits; }
    pub fn setPersonality(*_, p: u16) { _.personality = p; }
    pub fn setFileIndex(*_, idx: i32) { _.file_index = idx; }
    pub fn setUserData(*_, ud: u64) { _.user_data = ud; }

    /// Builds a kernel-ready 64-byte `SqeEntry` for submission to `SubmissionQueue`.
    pub fn build(): SqeEntry {
        let sqe = IoUringSqe.zeroed();
        sqe.opcode = 53;
        sqe.fd = _.fd;
        sqe.flags = _.sqe_flags;
        if (_.is_fixed_fd) { sqe.flags = sqe.flags | (IOSQE_FIXED_FILE as u8); }
        if (_.use_buf_group) { sqe.flags = sqe.flags | (IOSQE_BUFFER_SELECT as u8); }
        sqe.ioprio = _.ioprio;
        sqe.addr_or_splice_off_in = _.addr;
        if (_.offset != 0) { sqe.off_or_addr2 = _.offset; } else { sqe.off_or_addr2 = _.addr2; }
        sqe.len = _.len;
        sqe.op_flags = _.op_flags;
        sqe.user_data = _.user_data;
        sqe.buf_index_or_group = _.buf_index;
        sqe.personality = _.personality;
        sqe.splice_fd_in_or_file_index = _.file_index;
        sqe.addr3 = _.addr3;
        return SqeEntry.fromRaw(sqe);
    }
}
