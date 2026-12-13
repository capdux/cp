// packages/io-uring/src/squeue.cp — io_uring Submission Queue (SQ) ring buffer & Entry types
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/squeue.rs)

import { Vec } from "cap:collections";
import { IoUringSqe, IoUringSqe128 } from "./sys_structs.cp";
import {
    IOSQE_FIXED_FILE,
    IOSQE_IO_DRAIN,
    IOSQE_IO_LINK,
    IOSQE_IO_HARDLINK,
    IOSQE_ASYNC,
    IOSQE_BUFFER_SELECT,
    IOSQE_CQE_SKIP_SUCCESS,
    IORING_SQ_NEED_WAKEUP,
    IORING_SQ_CQ_OVERFLOW,
    IORING_SQ_TASKRUN,
} from "./sys_consts.cp";

/// Bitflags for `SqeEntry.flags` (`io_uring::squeue::Flags`).
pub struct SqueueFlags {
    pub bits: u8;

    pub static fn empty(): SqueueFlags { return SqueueFlags { bits: 0 }; }
    pub static fn fixedFile(): SqueueFlags { return SqueueFlags { bits: IOSQE_FIXED_FILE as u8 }; }
    pub static fn ioDrain(): SqueueFlags { return SqueueFlags { bits: IOSQE_IO_DRAIN as u8 }; }
    pub static fn ioLink(): SqueueFlags { return SqueueFlags { bits: IOSQE_IO_LINK as u8 }; }
    pub static fn ioHardlink(): SqueueFlags { return SqueueFlags { bits: IOSQE_IO_HARDLINK as u8 }; }
    pub static fn asyncExec(): SqueueFlags { return SqueueFlags { bits: IOSQE_ASYNC as u8 }; }
    pub static fn bufferSelect(): SqueueFlags { return SqueueFlags { bits: IOSQE_BUFFER_SELECT as u8 }; }
    pub static fn skipSuccess(): SqueueFlags { return SqueueFlags { bits: IOSQE_CQE_SKIP_SUCCESS as u8 }; }

    pub fn unionWith(other: SqueueFlags): SqueueFlags {
        return SqueueFlags { bits: _.bits | other.bits };
    }

    pub fn contains(other: SqueueFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }
}

/// Safe 64-byte submission queue entry wrapper (`io_uring::squeue::Entry`).
pub struct SqeEntry {
    pub raw: IoUringSqe;

    pub static fn zeroed(): SqeEntry {
        return SqeEntry { raw: IoUringSqe.zeroed() };
    }

    pub static fn fromRaw(raw: IoUringSqe): SqeEntry {
        return SqeEntry { raw: raw };
    }

    pub fn withFlags(*_, fl: SqueueFlags) {
        _.raw.flags = _.raw.flags | fl.bits;
    }

    pub fn withUserData(*_, data: u64) {
        _.raw.user_data = data;
    }

    pub fn withPersonality(*_, id: u16) {
        _.raw.personality = id;
    }

    pub fn withBufGroup(*_, bgid: u16) {
        _.raw.buf_index_or_group = bgid;
        _.raw.flags = _.raw.flags | (IOSQE_BUFFER_SELECT as u8);
    }

    pub fn getUserData(): u64 { return _.raw.user_data; }
    pub fn getOpcode(): u8 { return _.raw.opcode; }
    pub fn getFlags(): u8 { return _.raw.flags; }
}

/// Safe 128-byte submission queue entry wrapper (`io_uring::squeue::Entry128`).
pub struct SqeEntry128 {
    pub raw: IoUringSqe128;

    pub static fn zeroed(): SqeEntry128 {
        return SqeEntry128 { raw: IoUringSqe128.zeroed() };
    }

    pub fn withUserData(*_, data: u64) {
        _.raw.base.user_data = data;
    }

    pub fn withFlags(*_, fl: SqueueFlags) {
        _.raw.base.flags = _.raw.base.flags | fl.bits;
    }
}

/// Power-of-two circular Submission Queue ring buffer (`io_uring::squeue::SubmissionQueue`).
pub struct SubmissionQueue {
    pub entries: Vec<SqeEntry>;
    pub head: u32;
    pub tail: u32;
    pub synced_tail: u32;
    pub ring_mask: u32;
    pub ring_entries: u32;
    pub ring_flags: u32;
    pub dropped: u32;

    pub static fn new(requested_entries: u32): SubmissionQueue {
        let cap: u32 = 1;
        while (cap < requested_entries && cap < 32768) {
            cap = cap << 1;
        }
        if (cap < 2) { cap = 2; }
        let buf = Vec<SqeEntry>.new();
        let i: u32 = 0;
        while (i < cap) {
            buf.push(SqeEntry.zeroed());
            i += 1;
        }
        return SubmissionQueue {
            entries: buf,
            head: 0,
            tail: 0,
            synced_tail: 0,
            ring_mask: cap - 1,
            ring_entries: cap,
            ring_flags: 0,
            dropped: 0,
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

    pub fn pendingSyncCount(): usize {
        return (_.tail -% _.synced_tail) as usize;
    }

    /// Pushes a single `SqeEntry` into the ring buffer. Returns false if the queue is full.
    pub fn push(*_, entry: SqeEntry): bool {
        if (_.isFull()) {
            return false;
        }
        let slot = (_.tail & _.ring_mask) as usize;
        _.entries.data[slot] = entry;
        _.tail = _.tail +% 1;
        return true;
    }

    /// Pushes multiple entries atomically (all-or-nothing).
    pub fn pushMultiple(*_, items: []const SqeEntry): bool {
        if (_.capacity() - _.len() < items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < items.len) {
            * = _.push(items[i]);
            i += 1;
        }
        return true;
    }

    /// Publishes locally pushed SQEs to the kernel by advancing `synced_tail`.
    pub fn sync(*_) {
        _.synced_tail = _.tail;
    }

    /// Pops the oldest submitted SQE for kernel dispatch (returns null if none synced).
    pub fn popForKernel(*_): SqeEntry? {
        if (_.head == _.synced_tail) {
            return null;
        }
        let slot = (_.head & _.ring_mask) as usize;
        let entry = _.entries.data[slot];
        _.head = _.head +% 1;
        return entry;
    }

    pub fn needWakeup(): bool {
        return (_.ring_flags & IORING_SQ_NEED_WAKEUP) != 0;
    }

    pub fn cqOverflow(): bool {
        return (_.ring_flags & IORING_SQ_CQ_OVERFLOW) != 0;
    }

    pub fn taskrun(): bool {
        return (_.ring_flags & IORING_SQ_TASKRUN) != 0;
    }

    pub fn droppedCount(): u32 {
        return _.dropped;
    }
}
