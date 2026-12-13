// packages/io-uring/src/opcode_fs.cp — Filesystem & Metadata Opcodes (OPENAT/2, CLOSE, STATX, RENAME, UNLINK, MKDIR, XATTR)
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/opcode.rs)

import { IoUringSqe } from "./sys_structs.cp";
import { SqeEntry, SqueueFlags } from "./squeue.cp";
import { TargetFd, Fd, Fixed } from "./types.cp";
import { IOSQE_FIXED_FILE, IOSQE_BUFFER_SELECT } from "./sys_consts.cp";

/// Typed builder for `IORING_OP_OPENAT` (opcode 18): Open file relative to directory fd.
pub struct OpOpenAt {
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

    pub static fn opcode(): u8 { return 18; }
    pub static fn opcodeName(): string { return "IORING_OP_OPENAT"; }
    pub static fn description(): string { return "Open file relative to directory fd"; }

    pub static fn new(target: TargetFd): OpOpenAt {
        return OpOpenAt {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpOpenAt {
        return OpOpenAt.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpOpenAt {
        return OpOpenAt.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 18;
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

/// Typed builder for `IORING_OP_CLOSE` (opcode 19): Close a file descriptor or fixed file slot.
pub struct OpClose {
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

    pub static fn opcode(): u8 { return 19; }
    pub static fn opcodeName(): string { return "IORING_OP_CLOSE"; }
    pub static fn description(): string { return "Close a file descriptor or fixed file slot"; }

    pub static fn new(target: TargetFd): OpClose {
        return OpClose {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpClose {
        return OpClose.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpClose {
        return OpClose.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 19;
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

/// Typed builder for `IORING_OP_FILES_UPDATE` (opcode 20): Update registered fixed file table slots.
pub struct OpFilesUpdate {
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

    pub static fn opcode(): u8 { return 20; }
    pub static fn opcodeName(): string { return "IORING_OP_FILES_UPDATE"; }
    pub static fn description(): string { return "Update registered fixed file table slots"; }

    pub static fn new(): OpFilesUpdate {
        return OpFilesUpdate {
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
        sqe.opcode = 20;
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

/// Typed builder for `IORING_OP_STATX` (opcode 21): Query extended file status metadata.
pub struct OpStatx {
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

    pub static fn opcode(): u8 { return 21; }
    pub static fn opcodeName(): string { return "IORING_OP_STATX"; }
    pub static fn description(): string { return "Query extended file status metadata"; }

    pub static fn new(target: TargetFd): OpStatx {
        return OpStatx {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpStatx {
        return OpStatx.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpStatx {
        return OpStatx.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 21;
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

/// Typed builder for `IORING_OP_OPENAT2` (opcode 28): Open file with extended open_how flags.
pub struct OpOpenAt2 {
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

    pub static fn opcode(): u8 { return 28; }
    pub static fn opcodeName(): string { return "IORING_OP_OPENAT2"; }
    pub static fn description(): string { return "Open file with extended open_how flags"; }

    pub static fn new(target: TargetFd): OpOpenAt2 {
        return OpOpenAt2 {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpOpenAt2 {
        return OpOpenAt2.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpOpenAt2 {
        return OpOpenAt2.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 28;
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

/// Typed builder for `IORING_OP_RENAMEAT` (opcode 35): Rename a file relative to directory fds.
pub struct OpRenameAt {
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

    pub static fn opcode(): u8 { return 35; }
    pub static fn opcodeName(): string { return "IORING_OP_RENAMEAT"; }
    pub static fn description(): string { return "Rename a file relative to directory fds"; }

    pub static fn new(target: TargetFd): OpRenameAt {
        return OpRenameAt {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpRenameAt {
        return OpRenameAt.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpRenameAt {
        return OpRenameAt.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 35;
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

/// Typed builder for `IORING_OP_UNLINKAT` (opcode 36): Remove a directory entry relative to dirfd.
pub struct OpUnlinkAt {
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

    pub static fn opcode(): u8 { return 36; }
    pub static fn opcodeName(): string { return "IORING_OP_UNLINKAT"; }
    pub static fn description(): string { return "Remove a directory entry relative to dirfd"; }

    pub static fn new(target: TargetFd): OpUnlinkAt {
        return OpUnlinkAt {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpUnlinkAt {
        return OpUnlinkAt.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpUnlinkAt {
        return OpUnlinkAt.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 36;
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

/// Typed builder for `IORING_OP_MKDIRAT` (opcode 37): Create a directory relative to dirfd.
pub struct OpMkdirAt {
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

    pub static fn opcode(): u8 { return 37; }
    pub static fn opcodeName(): string { return "IORING_OP_MKDIRAT"; }
    pub static fn description(): string { return "Create a directory relative to dirfd"; }

    pub static fn new(target: TargetFd): OpMkdirAt {
        return OpMkdirAt {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpMkdirAt {
        return OpMkdirAt.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpMkdirAt {
        return OpMkdirAt.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 37;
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

/// Typed builder for `IORING_OP_SYMLINKAT` (opcode 38): Create a symbolic link relative to dirfd.
pub struct OpSymlinkAt {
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

    pub static fn opcode(): u8 { return 38; }
    pub static fn opcodeName(): string { return "IORING_OP_SYMLINKAT"; }
    pub static fn description(): string { return "Create a symbolic link relative to dirfd"; }

    pub static fn new(target: TargetFd): OpSymlinkAt {
        return OpSymlinkAt {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpSymlinkAt {
        return OpSymlinkAt.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpSymlinkAt {
        return OpSymlinkAt.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 38;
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

/// Typed builder for `IORING_OP_LINKAT` (opcode 39): Create a hard link relative to dirfds.
pub struct OpLinkAt {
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

    pub static fn opcode(): u8 { return 39; }
    pub static fn opcodeName(): string { return "IORING_OP_LINKAT"; }
    pub static fn description(): string { return "Create a hard link relative to dirfds"; }

    pub static fn new(target: TargetFd): OpLinkAt {
        return OpLinkAt {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpLinkAt {
        return OpLinkAt.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpLinkAt {
        return OpLinkAt.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 39;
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

/// Typed builder for `IORING_OP_FSETXATTR` (opcode 41): Set extended attribute on an open fd.
pub struct OpFsetXattr {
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

    pub static fn opcode(): u8 { return 41; }
    pub static fn opcodeName(): string { return "IORING_OP_FSETXATTR"; }
    pub static fn description(): string { return "Set extended attribute on an open fd"; }

    pub static fn new(target: TargetFd): OpFsetXattr {
        return OpFsetXattr {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFsetXattr {
        return OpFsetXattr.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFsetXattr {
        return OpFsetXattr.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 41;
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

/// Typed builder for `IORING_OP_SETXATTR` (opcode 42): Set extended attribute by path.
pub struct OpSetXattr {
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

    pub static fn opcode(): u8 { return 42; }
    pub static fn opcodeName(): string { return "IORING_OP_SETXATTR"; }
    pub static fn description(): string { return "Set extended attribute by path"; }

    pub static fn new(): OpSetXattr {
        return OpSetXattr {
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
        sqe.opcode = 42;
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

/// Typed builder for `IORING_OP_FGETXATTR` (opcode 43): Get extended attribute from an open fd.
pub struct OpFgetXattr {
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

    pub static fn opcode(): u8 { return 43; }
    pub static fn opcodeName(): string { return "IORING_OP_FGETXATTR"; }
    pub static fn description(): string { return "Get extended attribute from an open fd"; }

    pub static fn new(target: TargetFd): OpFgetXattr {
        return OpFgetXattr {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFgetXattr {
        return OpFgetXattr.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFgetXattr {
        return OpFgetXattr.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 43;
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

/// Typed builder for `IORING_OP_GETXATTR` (opcode 44): Get extended attribute by path.
pub struct OpGetXattr {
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

    pub static fn opcode(): u8 { return 44; }
    pub static fn opcodeName(): string { return "IORING_OP_GETXATTR"; }
    pub static fn description(): string { return "Get extended attribute by path"; }

    pub static fn new(): OpGetXattr {
        return OpGetXattr {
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
        sqe.opcode = 44;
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

/// Typed builder for `IORING_OP_FIXED_FD_INSTALL` (opcode 54): Install a direct fixed file into regular fd table.
pub struct OpFixedFdInstall {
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

    pub static fn opcode(): u8 { return 54; }
    pub static fn opcodeName(): string { return "IORING_OP_FIXED_FD_INSTALL"; }
    pub static fn description(): string { return "Install a direct fixed file into regular fd table"; }

    pub static fn new(target: TargetFd): OpFixedFdInstall {
        return OpFixedFdInstall {
            fd: target.fd_value,
            is_fixed_fd: target.is_fixed,
            addr: 0, addr2: 0, addr3: 0, len: 0, offset: 0,
            op_flags: 0, ioprio: 0, buf_index: 0, use_buf_group: false,
            sqe_flags: 0, personality: 0, file_index: 0, user_data: 0,
        };
    }

    pub static fn withFd(fd: Fd): OpFixedFdInstall {
        return OpFixedFdInstall.new(TargetFd.fromFd(fd));
    }

    pub static fn withFixed(fixed: Fixed): OpFixedFdInstall {
        return OpFixedFdInstall.new(TargetFd.fromFixed(fixed));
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
        sqe.opcode = 54;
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
