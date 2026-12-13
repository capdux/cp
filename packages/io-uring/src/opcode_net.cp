// packages/io-uring/src/opcode_net.cp — Networking & Polling Opcodes (SOCKET, BIND, LISTEN, ACCEPT, CONNECT, SEND/RECV, ZC, POLL)
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/opcode.rs)

import { IoUringSqe } from "./sys_structs.cp";
import { SqeEntry, SqueueFlags } from "./squeue.cp";
import { TargetFd, Fd, Fixed } from "./types.cp";
import { IOSQE_FIXED_FILE, IOSQE_BUFFER_SELECT } from "./sys_consts.cp";

/// Typed builder for `IORING_OP_POLL_ADD` (opcode 6): Poll file descriptor for readiness events.
pub struct OpPollAdd {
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

    pub static fn opcode(): u8 { return 6; }
    pub static fn opcodeName(): string { return "IORING_OP_POLL_ADD"; }
    pub static fn description(): string { return "Poll file descriptor for readiness events"; }

    pub static fn new(target: TargetFd): OpPollAdd {
        return OpPollAdd {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpPollAdd {
        return OpPollAdd.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpPollAdd {
        return OpPollAdd.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 6;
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

/// Typed builder for `IORING_OP_POLL_REMOVE` (opcode 7): Cancel or update an active poll request.
pub struct OpPollRemove {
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

    pub static fn opcode(): u8 { return 7; }
    pub static fn opcodeName(): string { return "IORING_OP_POLL_REMOVE"; }
    pub static fn description(): string { return "Cancel or update an active poll request"; }

    pub static fn new(): OpPollRemove {
        return OpPollRemove {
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
        sqe.opcode = 7;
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

/// Typed builder for `IORING_OP_SENDMSG` (opcode 9): Send message on socket using msghdr.
pub struct OpSendMsg {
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

    pub static fn opcode(): u8 { return 9; }
    pub static fn opcodeName(): string { return "IORING_OP_SENDMSG"; }
    pub static fn description(): string { return "Send message on socket using msghdr"; }

    pub static fn new(target: TargetFd): OpSendMsg {
        return OpSendMsg {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSendMsg {
        return OpSendMsg.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSendMsg {
        return OpSendMsg.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 9;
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

/// Typed builder for `IORING_OP_RECVMSG` (opcode 10): Receive message from socket using msghdr.
pub struct OpRecvMsg {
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

    pub static fn opcode(): u8 { return 10; }
    pub static fn opcodeName(): string { return "IORING_OP_RECVMSG"; }
    pub static fn description(): string { return "Receive message from socket using msghdr"; }

    pub static fn new(target: TargetFd): OpRecvMsg {
        return OpRecvMsg {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRecvMsg {
        return OpRecvMsg.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRecvMsg {
        return OpRecvMsg.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 10;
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

/// Typed builder for `IORING_OP_ACCEPT` (opcode 13): Accept a single incoming socket connection.
pub struct OpAccept {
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

    pub static fn opcode(): u8 { return 13; }
    pub static fn opcodeName(): string { return "IORING_OP_ACCEPT"; }
    pub static fn description(): string { return "Accept a single incoming socket connection"; }

    pub static fn new(target: TargetFd): OpAccept {
        return OpAccept {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpAccept {
        return OpAccept.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpAccept {
        return OpAccept.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 13;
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

/// Typed builder for `IORING_OP_ACCEPT` (opcode 13): Multishot accept for incoming connections.
pub struct OpAcceptMulti {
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

    pub static fn opcode(): u8 { return 13; }
    pub static fn opcodeName(): string { return "IORING_OP_ACCEPT"; }
    pub static fn description(): string { return "Multishot accept for incoming connections"; }

    pub static fn new(target: TargetFd): OpAcceptMulti {
        return OpAcceptMulti {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpAcceptMulti {
        return OpAcceptMulti.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpAcceptMulti {
        return OpAcceptMulti.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 13;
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

/// Typed builder for `IORING_OP_CONNECT` (opcode 16): Initiate a connection on a socket.
pub struct OpConnect {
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

    pub static fn opcode(): u8 { return 16; }
    pub static fn opcodeName(): string { return "IORING_OP_CONNECT"; }
    pub static fn description(): string { return "Initiate a connection on a socket"; }

    pub static fn new(target: TargetFd): OpConnect {
        return OpConnect {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpConnect {
        return OpConnect.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpConnect {
        return OpConnect.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 16;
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

/// Typed builder for `IORING_OP_SEND` (opcode 26): Send bytes on a connected socket.
pub struct OpSend {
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

    pub static fn opcode(): u8 { return 26; }
    pub static fn opcodeName(): string { return "IORING_OP_SEND"; }
    pub static fn description(): string { return "Send bytes on a connected socket"; }

    pub static fn new(target: TargetFd): OpSend {
        return OpSend {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSend {
        return OpSend.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSend {
        return OpSend.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 26;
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

/// Typed builder for `IORING_OP_RECV` (opcode 27): Receive bytes from a connected socket.
pub struct OpRecv {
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

    pub static fn opcode(): u8 { return 27; }
    pub static fn opcodeName(): string { return "IORING_OP_RECV"; }
    pub static fn description(): string { return "Receive bytes from a connected socket"; }

    pub static fn new(target: TargetFd): OpRecv {
        return OpRecv {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRecv {
        return OpRecv.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRecv {
        return OpRecv.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 27;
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

/// Typed builder for `IORING_OP_RECV` (opcode 27): Multishot receive using provided buffer ring.
pub struct OpRecvMulti {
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

    pub static fn opcode(): u8 { return 27; }
    pub static fn opcodeName(): string { return "IORING_OP_RECV"; }
    pub static fn description(): string { return "Multishot receive using provided buffer ring"; }

    pub static fn new(target: TargetFd): OpRecvMulti {
        return OpRecvMulti {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRecvMulti {
        return OpRecvMulti.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRecvMulti {
        return OpRecvMulti.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 27;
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

/// Typed builder for `IORING_OP_EPOLL_CTL` (opcode 29): Control interface for an epoll descriptor.
pub struct OpEpollCtl {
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

    pub static fn opcode(): u8 { return 29; }
    pub static fn opcodeName(): string { return "IORING_OP_EPOLL_CTL"; }
    pub static fn description(): string { return "Control interface for an epoll descriptor"; }

    pub static fn new(target: TargetFd): OpEpollCtl {
        return OpEpollCtl {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpEpollCtl {
        return OpEpollCtl.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpEpollCtl {
        return OpEpollCtl.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 29;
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

/// Typed builder for `IORING_OP_SHUTDOWN` (opcode 34): Shut down part of a full-duplex connection.
pub struct OpShutdown {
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

    pub static fn opcode(): u8 { return 34; }
    pub static fn opcodeName(): string { return "IORING_OP_SHUTDOWN"; }
    pub static fn description(): string { return "Shut down part of a full-duplex connection"; }

    pub static fn new(target: TargetFd): OpShutdown {
        return OpShutdown {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpShutdown {
        return OpShutdown.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpShutdown {
        return OpShutdown.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 34;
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

/// Typed builder for `IORING_OP_SOCKET` (opcode 45): Create a new socket endpoint.
pub struct OpSocket {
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

    pub static fn opcode(): u8 { return 45; }
    pub static fn opcodeName(): string { return "IORING_OP_SOCKET"; }
    pub static fn description(): string { return "Create a new socket endpoint"; }

    pub static fn new(): OpSocket {
        return OpSocket {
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
        sqe.opcode = 45;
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

/// Typed builder for `IORING_OP_SEND_ZC` (opcode 47): Zero-copy send on a connected socket.
pub struct OpSendZc {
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

    pub static fn opcode(): u8 { return 47; }
    pub static fn opcodeName(): string { return "IORING_OP_SEND_ZC"; }
    pub static fn description(): string { return "Zero-copy send on a connected socket"; }

    pub static fn new(target: TargetFd): OpSendZc {
        return OpSendZc {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSendZc {
        return OpSendZc.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSendZc {
        return OpSendZc.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 47;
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

/// Typed builder for `IORING_OP_SENDMSG_ZC` (opcode 48): Zero-copy sendmsg on a socket.
pub struct OpSendMsgZc {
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

    pub static fn opcode(): u8 { return 48; }
    pub static fn opcodeName(): string { return "IORING_OP_SENDMSG_ZC"; }
    pub static fn description(): string { return "Zero-copy sendmsg on a socket"; }

    pub static fn new(target: TargetFd): OpSendMsgZc {
        return OpSendMsgZc {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSendMsgZc {
        return OpSendMsgZc.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSendMsgZc {
        return OpSendMsgZc.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 48;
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

/// Typed builder for `IORING_OP_RECVMSG` (opcode 10): Multishot recvmsg using provided buffer ring.
pub struct OpRecvMsgMulti {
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

    pub static fn opcode(): u8 { return 10; }
    pub static fn opcodeName(): string { return "IORING_OP_RECVMSG"; }
    pub static fn description(): string { return "Multishot recvmsg using provided buffer ring"; }

    pub static fn new(target: TargetFd): OpRecvMsgMulti {
        return OpRecvMsgMulti {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRecvMsgMulti {
        return OpRecvMsgMulti.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRecvMsgMulti {
        return OpRecvMsgMulti.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 10;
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

/// Typed builder for `IORING_OP_BIND` (opcode 56): Bind a name/address to a socket.
pub struct OpBind {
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

    pub static fn opcode(): u8 { return 56; }
    pub static fn opcodeName(): string { return "IORING_OP_BIND"; }
    pub static fn description(): string { return "Bind a name/address to a socket"; }

    pub static fn new(target: TargetFd): OpBind {
        return OpBind {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpBind {
        return OpBind.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpBind {
        return OpBind.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 56;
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

/// Typed builder for `IORING_OP_LISTEN` (opcode 57): Listen for incoming connections on a socket.
pub struct OpListen {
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

    pub static fn opcode(): u8 { return 57; }
    pub static fn opcodeName(): string { return "IORING_OP_LISTEN"; }
    pub static fn description(): string { return "Listen for incoming connections on a socket"; }

    pub static fn new(target: TargetFd): OpListen {
        return OpListen {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpListen {
        return OpListen.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpListen {
        return OpListen.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 57;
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

/// Typed builder for `IORING_OP_RECV` (opcode 27): Bundled multishot receive across multiple buffers.
pub struct OpRecvBundle {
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

    pub static fn opcode(): u8 { return 27; }
    pub static fn opcodeName(): string { return "IORING_OP_RECV"; }
    pub static fn description(): string { return "Bundled multishot receive across multiple buffers"; }

    pub static fn new(target: TargetFd): OpRecvBundle {
        return OpRecvBundle {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRecvBundle {
        return OpRecvBundle.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRecvBundle {
        return OpRecvBundle.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 27;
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

/// Typed builder for `IORING_OP_SEND` (opcode 26): Bundled send from a provided buffer group.
pub struct OpSendBundle {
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

    pub static fn opcode(): u8 { return 26; }
    pub static fn opcodeName(): string { return "IORING_OP_SEND"; }
    pub static fn description(): string { return "Bundled send from a provided buffer group"; }

    pub static fn new(target: TargetFd): OpSendBundle {
        return OpSendBundle {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSendBundle {
        return OpSendBundle.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSendBundle {
        return OpSendBundle.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 26;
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
