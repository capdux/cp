// packages/io-uring/src/ring_pool_batch.cp — Linked SQE chains, ProvidedBufferPool, FixedBufferPool, and BatchSubmitter
// Built on io-uring SubmissionQueue, CompletionQueue, and IoUring runtime

import { CpVec } from "cap:col";
import { SqeEntry, SqueueFlags } from "./squeue.cp";
import { CqeEntry } from "./cqueue.cp";
import { IoUring } from "./submit_uring.cp";
import { BufRingEntry } from "./types.cp";
import { IOSQE_IO_LINK, IOSQE_IO_HARDLINK, IORING_CQE_F_BUFFER, IORING_CQE_F_MORE, IORING_CQE_BUFFER_SHIFT } from "./sys_consts.cp";

/// Builds a linked chain of SQEs (`IOSQE_IO_LINK` / `IOSQE_IO_HARDLINK`) where each entry
/// except the final entry carries the link flag so the kernel executes them sequentially.
pub struct LinkedChainBuilder {
    pub entries: CpVec<SqeEntry>;
    pub hard_link: bool;

    pub static fn new(hard_link: bool): LinkedChainBuilder {
        return LinkedChainBuilder {
            entries: CpVec<SqeEntry>.new(),
            hard_link: hard_link,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn push(*_, entry: SqeEntry) {
        _.entries.push(entry);
    }

    pub fn len(): usize { return _.entries.len; }
    pub fn isEmpty(): bool { return _.entries.len == 0; }

    /// Applies link flags to entries `0..len-1` and pushes the entire chain atomically into `ring`.
    pub fn submitInto(*_, ring: *IoUring): bool {
        if (_.entries.len == 0) {
            return true;
        }
        let link_flag = SqueueFlags.ioLink();
        if (_.hard_link) {
            link_flag = SqueueFlags.ioHardlink();
        }
        let i: usize = 0;
        while (i + 1 < _.entries.len) {
            _.entries.data[i].withFlags(link_flag);
            i += 1;
        }
        let ok = ring.sq.pushMultiple(_.entries.data[0.._.entries.len]);
        if (ok) {
            _.entries.clear();
        }
        return ok;
    }
}

/// Userspace ring buffer pool matching Linux `IORING_REGISTER_PBUF_RING` semantics.
pub struct ProvidedBufferPool {
    pub bgid: u16;
    pub entries: CpVec<BufRingEntry>;
    pub head: u32;
    pub tail: u32;
    pub ring_mask: u32;

    pub static fn new(bgid: u16, count: u32): ProvidedBufferPool {
        let cap: u32 = 1;
        while (cap < count && cap < 32768) {
            cap = cap << 1;
        }
        if (cap < 2) { cap = 2; }
        let buf = CpVec<BufRingEntry>.new();
        let i: u32 = 0;
        while (i < cap) {
            buf.push(BufRingEntry.new(0, 0, 0));
            i += 1;
        }
        return ProvidedBufferPool {
            bgid: bgid,
            entries: buf,
            head: 0,
            tail: 0,
            ring_mask: cap - 1,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn capacity(): usize { return (_.ring_mask + 1) as usize; }
    pub fn available(): usize { return (_.tail -% _.head) as usize; }

    /// Adds a buffer descriptor to the tail of the provided buffer ring.
    pub fn addBuffer(*_, addr: u64, len: u32, bid: u16): bool {
        if (_.available() >= _.capacity()) {
            return false;
        }
        let slot = (_.tail & _.ring_mask) as usize;
        _.entries.data[slot] = BufRingEntry.new(addr, len, bid);
        _.tail = _.tail +% 1;
        return true;
    }

    /// Consumes the next available buffer from the head of the ring (kernel selection).
    pub fn acquireBuffer(*_): BufRingEntry? {
        if (_.available() == 0) {
            return null;
        }
        let slot = (_.head & _.ring_mask) as usize;
        let entry = _.entries.data[slot];
        _.head = _.head +% 1;
        return entry;
    }

    /// Encodes a CQE `flags` value indicating `bid` was selected from this buffer ring.
    pub static fn encodeCqeBufferFlags(bid: u16, more: bool): u32 {
        let fl = IORING_CQE_F_BUFFER | ((bid as u32) << (IORING_CQE_BUFFER_SHIFT as u5));
        if (more) {
            fl = fl | IORING_CQE_F_MORE;
        }
        return fl;
    }
}

/// Fixed buffer slab entry for `IORING_REGISTER_BUFFERS` (`ReadFixed` / `WriteFixed`).
pub struct FixedBufferSlot {
    pub index: u16;
    pub base_addr: u64;
    pub len: u32;
    pub in_use: bool;
}

/// Manages a fixed pool of pre-registered I/O buffers.
pub struct FixedBufferPool {
    pub slots: CpVec<FixedBufferSlot>;

    pub static fn new(count: u16, slot_size: u32): FixedBufferPool {
        let slots = CpVec<FixedBufferSlot>.new();
        let i: u16 = 0;
        while (i < count) {
            slots.push(FixedBufferSlot {
                index: i,
                base_addr: ((i as u64) + 1) * (slot_size as u64),
                len: slot_size,
                in_use: false,
            });
            i += 1;
        }
        return FixedBufferPool { slots: slots };
    }

    pub fn deinit(*_) {
        _.slots.deinit();
    }

    pub fn checkout(*_): u16? {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (!_.slots.data[i].in_use) {
                _.slots.data[i].in_use = true;
                return _.slots.data[i].index;
            }
            i += 1;
        }
        return null;
    }

    pub fn release(*_, idx: u16): bool {
        if ((idx as usize) >= _.slots.len) {
            return false;
        }
        _.slots.data[idx as usize].in_use = false;
        return true;
    }

    pub fn activeCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.data[i].in_use) { c += 1; }
            i += 1;
        }
        return c;
    }
}

/// Batched submission driver flushing SQEs when the batch threshold is reached.
pub struct BatchSubmitter {
    pub pending: CpVec<SqeEntry>;
    pub flush_threshold: usize;
    pub total_flushes: usize;
    pub total_submitted: usize;

    pub static fn new(flush_threshold: usize): BatchSubmitter {
        let th = flush_threshold;
        if (th == 0) { th = 1; }
        return BatchSubmitter {
            pending: CpVec<SqeEntry>.new(),
            flush_threshold: th,
            total_flushes: 0,
            total_submitted: 0,
        };
    }

    pub fn deinit(*_) {
        _.pending.deinit();
    }

    /// Enqueues an SQE and automatically flushes into `ring` if `flush_threshold` is reached.
    pub fn enqueue(*_, ring: *IoUring, entry: SqeEntry): usize {
        _.pending.push(entry);
        if (_.pending.len >= _.flush_threshold) {
            return _.flush(ring);
        }
        return 0;
    }

    /// Flushes all pending SQEs into `ring` and invokes `ring.submit()`.
    pub fn flush(*_, ring: *IoUring): usize {
        if (_.pending.len == 0) {
            return 0;
        }
        let i: usize = 0;
        while (i < _.pending.len) {
            if (!ring.pushSqe(_.pending.data[i])) {
                * = ring.submit();
                * = ring.pushSqe(_.pending.data[i]);
            }
            i += 1;
        }
        _.pending.clear();
        let n = ring.submit();
        _.total_flushes += 1;
        _.total_submitted += n;
        return n;
    }
}
