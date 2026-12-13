// packages/io-uring/src/opcode_io.cp — File & Buffer I/O Opcodes (NOP, READ/WRITE, READV/WRITEV, FSYNC, SPLICE, BUFFERS)
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/opcode.rs)

import { IoUringSqe } from "./sys_structs.cp";
import { SqeEntry, SqueueFlags } from "./squeue.cp";
import { TargetFd, Fd, Fixed } from "./types.cp";
import { IOSQE_FIXED_FILE, IOSQE_BUFFER_SELECT } from "./sys_consts.cp";

/// Typed builder for `IORING_OP_NOP` (opcode 0): No-op request completing immediately.
pub struct OpNop {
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

    pub static fn opcode(): u8 { return 0; }
    pub static fn opcodeName(): string { return "IORING_OP_NOP"; }
    pub static fn description(): string { return "No-op request completing immediately"; }

    pub static fn new(target: TargetFd): OpNop {
        return OpNop {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpNop {
        return OpNop.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpNop {
        return OpNop.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 0;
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

/// Typed builder for `IORING_OP_READV` (opcode 1): Vectored read (preadv2) into iovec array.
pub struct OpReadv {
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

    pub static fn opcode(): u8 { return 1; }
    pub static fn opcodeName(): string { return "IORING_OP_READV"; }
    pub static fn description(): string { return "Vectored read (preadv2) into iovec array"; }

    pub static fn new(target: TargetFd): OpReadv {
        return OpReadv {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpReadv {
        return OpReadv.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpReadv {
        return OpReadv.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 1;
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

/// Typed builder for `IORING_OP_WRITEV` (opcode 2): Vectored write (pwritev2) from iovec array.
pub struct OpWritev {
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

    pub static fn opcode(): u8 { return 2; }
    pub static fn opcodeName(): string { return "IORING_OP_WRITEV"; }
    pub static fn description(): string { return "Vectored write (pwritev2) from iovec array"; }

    pub static fn new(target: TargetFd): OpWritev {
        return OpWritev {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpWritev {
        return OpWritev.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpWritev {
        return OpWritev.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 2;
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

/// Typed builder for `IORING_OP_FSYNC` (opcode 3): Synchronize file data and metadata to disk.
pub struct OpFsync {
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

    pub static fn opcode(): u8 { return 3; }
    pub static fn opcodeName(): string { return "IORING_OP_FSYNC"; }
    pub static fn description(): string { return "Synchronize file data and metadata to disk"; }

    pub static fn new(target: TargetFd): OpFsync {
        return OpFsync {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFsync {
        return OpFsync.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFsync {
        return OpFsync.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 3;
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

/// Typed builder for `IORING_OP_READ_FIXED` (opcode 4): Read into pre-registered fixed buffer.
pub struct OpReadFixed {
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

    pub static fn opcode(): u8 { return 4; }
    pub static fn opcodeName(): string { return "IORING_OP_READ_FIXED"; }
    pub static fn description(): string { return "Read into pre-registered fixed buffer"; }

    pub static fn new(target: TargetFd): OpReadFixed {
        return OpReadFixed {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpReadFixed {
        return OpReadFixed.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpReadFixed {
        return OpReadFixed.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 4;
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

/// Typed builder for `IORING_OP_WRITE_FIXED` (opcode 5): Write from pre-registered fixed buffer.
pub struct OpWriteFixed {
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

    pub static fn opcode(): u8 { return 5; }
    pub static fn opcodeName(): string { return "IORING_OP_WRITE_FIXED"; }
    pub static fn description(): string { return "Write from pre-registered fixed buffer"; }

    pub static fn new(target: TargetFd): OpWriteFixed {
        return OpWriteFixed {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpWriteFixed {
        return OpWriteFixed.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpWriteFixed {
        return OpWriteFixed.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 5;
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

/// Typed builder for `IORING_OP_SYNC_FILE_RANGE` (opcode 8): Sync a specific byte range of a file.
pub struct OpSyncFileRange {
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

    pub static fn opcode(): u8 { return 8; }
    pub static fn opcodeName(): string { return "IORING_OP_SYNC_FILE_RANGE"; }
    pub static fn description(): string { return "Sync a specific byte range of a file"; }

    pub static fn new(target: TargetFd): OpSyncFileRange {
        return OpSyncFileRange {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSyncFileRange {
        return OpSyncFileRange.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSyncFileRange {
        return OpSyncFileRange.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 8;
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

/// Typed builder for `IORING_OP_FALLOCATE` (opcode 17): Preallocate or punch holes in file space.
pub struct OpFallocate {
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

    pub static fn opcode(): u8 { return 17; }
    pub static fn opcodeName(): string { return "IORING_OP_FALLOCATE"; }
    pub static fn description(): string { return "Preallocate or punch holes in file space"; }

    pub static fn new(target: TargetFd): OpFallocate {
        return OpFallocate {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFallocate {
        return OpFallocate.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFallocate {
        return OpFallocate.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 17;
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

/// Typed builder for `IORING_OP_READ` (opcode 22): Asynchronous positional read (pread).
pub struct OpRead {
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

    pub static fn opcode(): u8 { return 22; }
    pub static fn opcodeName(): string { return "IORING_OP_READ"; }
    pub static fn description(): string { return "Asynchronous positional read (pread)"; }

    pub static fn new(target: TargetFd): OpRead {
        return OpRead {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRead {
        return OpRead.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRead {
        return OpRead.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 22;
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

/// Typed builder for `IORING_OP_WRITE` (opcode 23): Asynchronous positional write (pwrite).
pub struct OpWrite {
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

    pub static fn opcode(): u8 { return 23; }
    pub static fn opcodeName(): string { return "IORING_OP_WRITE"; }
    pub static fn description(): string { return "Asynchronous positional write (pwrite)"; }

    pub static fn new(target: TargetFd): OpWrite {
        return OpWrite {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpWrite {
        return OpWrite.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpWrite {
        return OpWrite.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 23;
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

/// Typed builder for `IORING_OP_FADVISE` (opcode 24): Declare access pattern for file data.
pub struct OpFadvise {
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

    pub static fn opcode(): u8 { return 24; }
    pub static fn opcodeName(): string { return "IORING_OP_FADVISE"; }
    pub static fn description(): string { return "Declare access pattern for file data"; }

    pub static fn new(target: TargetFd): OpFadvise {
        return OpFadvise {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFadvise {
        return OpFadvise.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFadvise {
        return OpFadvise.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 24;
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

/// Typed builder for `IORING_OP_MADVISE` (opcode 25): Give advice about memory usage.
pub struct OpMadvise {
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

    pub static fn opcode(): u8 { return 25; }
    pub static fn opcodeName(): string { return "IORING_OP_MADVISE"; }
    pub static fn description(): string { return "Give advice about memory usage"; }

    pub static fn new(): OpMadvise {
        return OpMadvise {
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
        sqe.opcode = 25;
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

/// Typed builder for `IORING_OP_SPLICE` (opcode 30): Zero-copy data transfer between pipe and fd.
pub struct OpSplice {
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

    pub static fn opcode(): u8 { return 30; }
    pub static fn opcodeName(): string { return "IORING_OP_SPLICE"; }
    pub static fn description(): string { return "Zero-copy data transfer between pipe and fd"; }

    pub static fn new(target: TargetFd): OpSplice {
        return OpSplice {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSplice {
        return OpSplice.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSplice {
        return OpSplice.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 30;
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

/// Typed builder for `IORING_OP_PROVIDE_BUFFERS` (opcode 31): Register automatic selection buffers.
pub struct OpProvideBuffers {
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

    pub static fn opcode(): u8 { return 31; }
    pub static fn opcodeName(): string { return "IORING_OP_PROVIDE_BUFFERS"; }
    pub static fn description(): string { return "Register automatic selection buffers"; }

    pub static fn new(): OpProvideBuffers {
        return OpProvideBuffers {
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
        sqe.opcode = 31;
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

/// Typed builder for `IORING_OP_REMOVE_BUFFERS` (opcode 32): Unregister automatic selection buffers.
pub struct OpRemoveBuffers {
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

    pub static fn opcode(): u8 { return 32; }
    pub static fn opcodeName(): string { return "IORING_OP_REMOVE_BUFFERS"; }
    pub static fn description(): string { return "Unregister automatic selection buffers"; }

    pub static fn new(): OpRemoveBuffers {
        return OpRemoveBuffers {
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
        sqe.opcode = 32;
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

/// Typed builder for `IORING_OP_TEE` (opcode 33): Duplicate data between two pipes without consuming.
pub struct OpTee {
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

    pub static fn opcode(): u8 { return 33; }
    pub static fn opcodeName(): string { return "IORING_OP_TEE"; }
    pub static fn description(): string { return "Duplicate data between two pipes without consuming"; }

    pub static fn new(target: TargetFd): OpTee {
        return OpTee {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpTee {
        return OpTee.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpTee {
        return OpTee.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 33;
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

/// Typed builder for `IORING_OP_READ_MULTISHOT` (opcode 49): Multishot read using provided buffer ring.
pub struct OpReadMulti {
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

    pub static fn opcode(): u8 { return 49; }
    pub static fn opcodeName(): string { return "IORING_OP_READ_MULTISHOT"; }
    pub static fn description(): string { return "Multishot read using provided buffer ring"; }

    pub static fn new(target: TargetFd): OpReadMulti {
        return OpReadMulti {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpReadMulti {
        return OpReadMulti.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpReadMulti {
        return OpReadMulti.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 49;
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

/// Typed builder for `IORING_OP_FTRUNCATE` (opcode 55): Truncate file to a specified length.
pub struct OpFtruncate {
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

    pub static fn opcode(): u8 { return 55; }
    pub static fn opcodeName(): string { return "IORING_OP_FTRUNCATE"; }
    pub static fn description(): string { return "Truncate file to a specified length"; }

    pub static fn new(target: TargetFd): OpFtruncate {
        return OpFtruncate {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFtruncate {
        return OpFtruncate.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFtruncate {
        return OpFtruncate.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 55;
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
