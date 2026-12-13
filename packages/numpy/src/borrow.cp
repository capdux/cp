// packages/numpy/src/borrow.cp — Runtime Borrow Checker for Strided NumPy Views (borrow/mod.rs + borrow/shared.rs)

const std = @import("std");
import { BorrowError, BorrowErrorKind } from "./error.cp";

pub const MAX_BORROW_SLOTS: usize = 128;
pub const MAX_BORROW_DIMS: usize = 8;

pub struct BorrowKey {
    pub data_start: usize;
    pub data_end: usize;
    pub itemsize: usize;
    pub gcd_stride: usize;
    pub base_addr: usize;

    pub static fn init(data_addr: usize, nbytes: usize, itemsize: usize, gcd_stride: usize, base_addr: usize): BorrowKey {
        const end_addr = if (nbytes > 0) data_addr + nbytes else data_addr;
        return BorrowKey {
            data_start: data_addr,
            data_end: end_addr,
            itemsize: itemsize,
            gcd_stride: if (gcd_stride == 0) itemsize else gcd_stride,
            base_addr: if (base_addr == 0) data_addr else base_addr,
        };
    }

    pub static fn fromStrided(
        data_addr: usize,
        dims: []const usize,
        strides: []const isize,
        itemsize: usize,
        base_addr: usize,
    ): BorrowKey {
        if (dims.len == 0) {
            return BorrowKey.init(data_addr, itemsize, itemsize, itemsize, base_addr);
        }
        let min_off: isize = 0;
        let max_off: isize = 0;
        let g: usize = 0;
        let empty: bool = false;
        let i: usize = 0;
        while (i < dims.len) {
            if (dims[i] == 0) {
                empty = true;
            } else if (dims[i] > 1) {
                const span: isize = @as(isize, @intCast(dims[i] - 1)) * strides[i];
                if (span < 0) {
                    min_off = min_off + span;
                } else {
                    max_off = max_off + span;
                }
                const abs_s: usize = if (strides[i] < 0) @intCast(-strides[i]) else @intCast(strides[i]);
                g = usizeGcd(g, abs_s);
            }
            i = i + 1;
        }
        if (empty) {
            return BorrowKey.init(data_addr, 0, itemsize, itemsize, base_addr);
        }
        const start_signed: isize = @as(isize, @intCast(data_addr)) + min_off;
        const start_u: usize = if (start_signed < 0) 0 else @intCast(start_signed);
        const end_u: usize = @intCast(@as(isize, @intCast(data_addr)) + max_off + @as(isize, @intCast(itemsize)));
        return BorrowKey {
            data_start: start_u,
            data_end: end_u,
            itemsize: itemsize,
            gcd_stride: if (g == 0) itemsize else g,
            base_addr: if (base_addr == 0) start_u else base_addr,
        };
    }

    pub fn isEmpty(): bool {
        return _.data_start >= _.data_end;
    }

    pub fn overlaps(other: BorrowKey): bool {
        if (_.isEmpty() || other.isEmpty()) {
            return false;
        }
        if (_.data_end <= other.data_start || other.data_end <= _.data_start) {
            return false;
        }
        // Check GCD modular congruence when strides are larger than itemsize (disjoint interleaved slices)
        const g = usizeGcd(_.gcd_stride, other.gcd_stride);
        if (g > _.itemsize && g > other.itemsize) {
            const diff: usize = if (_.data_start >= other.data_start)
                _.data_start - other.data_start
            else
                other.data_start - _.data_start;
            const rem = diff % g;
            const dist = if (rem <= g - rem) rem else g - rem;
            const max_item = if (_.itemsize > other.itemsize) _.itemsize else other.itemsize;
            if (dist >= max_item) {
                return false;
            }
        }
        return true;
    }

    pub fn equals(other: BorrowKey): bool {
        return _.data_start == other.data_start
            && _.data_end == other.data_end
            && _.itemsize == other.itemsize
            && _.gcd_stride == other.gcd_stride;
    }
}

pub fn usizeGcd(a_in: usize, b_in: usize): usize {
    let a = a_in;
    let b = b_in;
    while (b != 0) {
        const t = a % b;
        a = b;
        b = t;
    }
    return a;
}

pub enum BorrowMode: u8 {
    Shared = 0,
    Exclusive = 1,
}

pub struct BorrowEntry {
    pub active: bool;
    pub key: BorrowKey;
    pub shared_count: usize;
    pub exclusive: bool;

    pub static fn empty(): BorrowEntry {
        return BorrowEntry {
            active: false,
            key: BorrowKey.init(0, 0, 0, 0, 0),
            shared_count: 0,
            exclusive: false,
        };
    }
}

pub struct BorrowGuard {
    pub slot: usize;
    pub mode: BorrowMode;
    pub key: BorrowKey;
    pub active: bool;

    pub static fn init(slot: usize, mode: BorrowMode, key: BorrowKey): BorrowGuard {
        return BorrowGuard { slot: slot, mode: mode, key: key, active: true };
    }
}

pub struct AcquireResult {
    pub ok: bool;
    pub guard: BorrowGuard;
    pub err: BorrowError;

    pub static fn success(guard: BorrowGuard): AcquireResult {
        return AcquireResult {
            ok: true,
            guard: guard,
            err: BorrowError.alreadyBorrowed(0),
        };
    }

    pub static fn failure(err: BorrowError): AcquireResult {
        return AcquireResult {
            ok: false,
            guard: BorrowGuard {
                slot: 0,
                mode: BorrowMode.Shared,
                key: BorrowKey.init(0, 0, 0, 0, 0),
                active: false,
            },
            err: err,
        };
    }
}

pub struct SharedBorrowTable {
    pub entries: [MAX_BORROW_SLOTS]BorrowEntry;
    pub active_count: usize;

    pub static fn init(): SharedBorrowTable {
        let tbl = SharedBorrowTable {
            entries: std.mem.zeroes([MAX_BORROW_SLOTS]BorrowEntry),
            active_count: 0,
        };
        let i: usize = 0;
        while (i < MAX_BORROW_SLOTS) {
            tbl.entries[i] = BorrowEntry.empty();
            i = i + 1;
        }
        return tbl;
    }

    pub fn acquireShared(*_, key: BorrowKey): AcquireResult {
        // Check for any overlapping exclusive borrow
        let i: usize = 0;
        let same_slot: (usize)? = null;
        let free_slot: (usize)? = null;
        while (i < MAX_BORROW_SLOTS) {
            if (_.entries[i].active) {
                if (_.entries[i].key.overlaps(key)) {
                    if (_.entries[i].exclusive) {
                        return AcquireResult.failure(BorrowError.alreadyBorrowedMut(key.data_start));
                    }
                    if (_.entries[i].key.equals(key)) {
                        same_slot = i;
                    }
                }
            } else if (free_slot == null) {
                free_slot = i;
            }
            i = i + 1;
        }
        if (slot := same_slot) {
            _.entries[slot].shared_count = _.entries[slot].shared_count + 1;
            return AcquireResult.success(BorrowGuard.init(slot, BorrowMode.Shared, key));
        }
        if (slot := free_slot) {
            _.entries[slot] = BorrowEntry {
                active: true,
                key: key,
                shared_count: 1,
                exclusive: false,
            };
            _.active_count = _.active_count + 1;
            return AcquireResult.success(BorrowGuard.init(slot, BorrowMode.Shared, key));
        }
        return AcquireResult.failure(BorrowError.tableFull(key.data_start));
    }

    pub fn acquireExclusive(*_, key: BorrowKey, writeable: bool): AcquireResult {
        if (!writeable) {
            return AcquireResult.failure(BorrowError.notWriteable(key.data_start));
        }
        let i: usize = 0;
        let free_slot: (usize)? = null;
        while (i < MAX_BORROW_SLOTS) {
            if (_.entries[i].active) {
                if (_.entries[i].key.overlaps(key)) {
                    if (_.entries[i].exclusive) {
                        return AcquireResult.failure(BorrowError.alreadyBorrowedMut(key.data_start));
                    }
                    return AcquireResult.failure(BorrowError.alreadyBorrowed(key.data_start));
                }
            } else if (free_slot == null) {
                free_slot = i;
            }
            i = i + 1;
        }
        if (slot := free_slot) {
            _.entries[slot] = BorrowEntry {
                active: true,
                key: key,
                shared_count: 0,
                exclusive: true,
            };
            _.active_count = _.active_count + 1;
            return AcquireResult.success(BorrowGuard.init(slot, BorrowMode.Exclusive, key));
        }
        return AcquireResult.failure(BorrowError.tableFull(key.data_start));
    }

    pub fn release(*_, guard: BorrowGuard): bool {
        if (!guard.active || guard.slot >= MAX_BORROW_SLOTS) {
            return false;
        }
        if (!_.entries[guard.slot].active) {
            return false;
        }
        if (guard.mode == BorrowMode.Exclusive) {
            _.entries[guard.slot] = BorrowEntry.empty();
            if (_.active_count > 0) {
                _.active_count = _.active_count - 1;
            }
            return true;
        }
        if (_.entries[guard.slot].shared_count > 1) {
            _.entries[guard.slot].shared_count = _.entries[guard.slot].shared_count - 1;
        } else {
            _.entries[guard.slot] = BorrowEntry.empty();
            if (_.active_count > 0) {
                _.active_count = _.active_count - 1;
            }
        }
        return true;
    }

    pub fn isBorrowed(key: BorrowKey): bool {
        let i: usize = 0;
        while (i < MAX_BORROW_SLOTS) {
            if (_.entries[i].active && _.entries[i].key.overlaps(key)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    pub fn isBorrowedMut(key: BorrowKey): bool {
        let i: usize = 0;
        while (i < MAX_BORROW_SLOTS) {
            if (_.entries[i].active && _.entries[i].exclusive && _.entries[i].key.overlaps(key)) {
                return true;
            }
            i = i + 1;
        }
        return false;
    }

    pub fn sharedCount(key: BorrowKey): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < MAX_BORROW_SLOTS) {
            if (_.entries[i].active && !_.entries[i].exclusive && _.entries[i].key.overlaps(key)) {
                total = total + _.entries[i].shared_count;
            }
            i = i + 1;
        }
        return total;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < MAX_BORROW_SLOTS) {
            _.entries[i] = BorrowEntry.empty();
            i = i + 1;
        }
        _.active_count = 0;
    }
}
