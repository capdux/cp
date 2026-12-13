// packages/io-uring/src/cqueue.cp — io_uring Completion Queue (CQ) ring buffer & Entry helpers
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/cqueue.rs)

import { Vec } from "cap:collections";
import { IoUringCqe, IoUringCqe32 } from "./sys_structs.cp";
import {
    IORING_CQE_F_BUFFER,
    IORING_CQE_F_MORE,
    IORING_CQE_F_SOCK_NONEMPTY,
    IORING_CQE_F_NOTIF,
    IORING_CQE_F_BUF_MORE,
    IORING_CQE_BUFFER_SHIFT,
} from "./sys_consts.cp";

/// Extracts the selected buffer ID from CQE flags if `IORING_CQE_F_BUFFER` is set
/// (`io_uring::cqueue::buffer_select`).
pub fn cqeBufferSelect(flags: u32): u16? {
    if ((flags & IORING_CQE_F_BUFFER) != 0) {
        return ((flags >> (IORING_CQE_BUFFER_SHIFT as u5)) & 0xFFFF) as u16;
    }
    return null;
}

/// Returns true if more CQEs will follow for this multishot SQE (`IORING_CQE_F_MORE`).
pub fn cqeMore(flags: u32): bool {
    return (flags & IORING_CQE_F_MORE) != 0;
}

/// Returns true if the socket still has unread data (`IORING_CQE_F_SOCK_NONEMPTY`).
pub fn cqeSockNonEmpty(flags: u32): bool {
    return (flags & IORING_CQE_F_SOCK_NONEMPTY) != 0;
}

/// Returns true if this CQE is a zero-copy notification (`IORING_CQE_F_NOTIF`).
pub fn cqeNotif(flags: u32): bool {
    return (flags & IORING_CQE_F_NOTIF) != 0;
}

/// Returns true if the selected buffer will be reused by subsequent multishot ops (`IORING_CQE_F_BUF_MORE`).
pub fn cqeBufMore(flags: u32): bool {
    return (flags & IORING_CQE_F_BUF_MORE) != 0;
}

/// Safe 16-byte completion queue entry wrapper (`io_uring::cqueue::Entry`).
pub struct CqeEntry {
    pub raw: IoUringCqe;

    pub static fn new(user_data: u64, res: i32, cqe_flags: u32): CqeEntry {
        return CqeEntry { raw: IoUringCqe.new(user_data, res, cqe_flags) };
    }

    pub static fn zeroed(): CqeEntry {
        return CqeEntry { raw: IoUringCqe.zeroed() };
    }

    pub fn result(): i32 { return _.raw.res; }
    pub fn userData(): u64 { return _.raw.user_data; }
    pub fn flags(): u32 { return _.raw.flags; }
    pub fn bufferId(): u16? { return cqeBufferSelect(_.raw.flags); }
    pub fn hasMore(): bool { return cqeMore(_.raw.flags); }
    pub fn isNotif(): bool { return cqeNotif(_.raw.flags); }
}

/// Safe 32-byte completion queue entry wrapper (`io_uring::cqueue::Entry32`).
pub struct CqeEntry32 {
    pub raw: IoUringCqe32;

    pub static fn zeroed(): CqeEntry32 {
        return CqeEntry32 { raw: IoUringCqe32.zeroed() };
    }

    pub fn result(): i32 { return _.raw.base.res; }
    pub fn userData(): u64 { return _.raw.base.user_data; }
    pub fn flags(): u32 { return _.raw.base.flags; }
    pub fn bigCqe0(): u64 { return _.raw.big_cqe[0]; }
    pub fn bigCqe1(): u64 { return _.raw.big_cqe[1]; }
}

/// Power-of-two circular Completion Queue ring buffer (`io_uring::cqueue::CompletionQueue`).
pub struct CompletionQueue {
    pub entries: Vec<CqeEntry>;
    pub head: u32;
    pub tail: u32;
    pub ring_mask: u32;
    pub ring_entries: u32;
    pub overflow: u32;

    pub static fn new(requested_entries: u32): CompletionQueue {
        let cap: u32 = 1;
        while (cap < requested_entries && cap < 65536) {
            cap = cap << 1;
        }
        if (cap < 2) { cap = 2; }
        let buf = Vec<CqeEntry>.new();
        let i: u32 = 0;
        while (i < cap) {
            buf.push(CqeEntry.zeroed());
            i += 1;
        }
        return CompletionQueue {
            entries: buf,
            head: 0,
            tail: 0,
            ring_mask: cap - 1,
            ring_entries: cap,
            overflow: 0,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn capacity(): usize { return _.ring_entries as usize; }

    pub fn len(): usize {
        return (_.tail -% _.head) as usize;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn isFull(): bool {
        return _.len() >= _.capacity();
    }

    /// Appends a completed CQE from the kernel into the completion ring.
    /// Increments `overflow` if the ring is full.
    pub fn pushFromKernel(*_, entry: CqeEntry): bool {
        if (_.isFull()) {
            _.overflow += 1;
            return false;
        }
        let slot = (_.tail & _.ring_mask) as usize;
        _.entries.data[slot] = entry;
        _.tail = _.tail +% 1;
        return true;
    }

    /// Peeks the next available CQE without advancing `head`.
    pub fn peek(): CqeEntry? {
        if (_.isEmpty()) {
            return null;
        }
        let slot = (_.head & _.ring_mask) as usize;
        return _.entries.data[slot];
    }

    /// Consumes and returns the next available CQE, or null if empty.
    pub fn next(*_): CqeEntry? {
        if (_.isEmpty()) {
            return null;
        }
        let slot = (_.head & _.ring_mask) as usize;
        let entry = _.entries.data[slot];
        _.head = _.head +% 1;
        return entry;
    }

    pub fn overflowCount(): u32 {
        return _.overflow;
    }
}
