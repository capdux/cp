// packages/rocksdb/src/txn_lock_manager.cp — Striped LockManager & Wait-For Graph Deadlock Detector

const std = @import("std");
import { Status, RocksError, fnv1aHash64, bytesEqual } from "./error.cp";

pub const MAX_LOCK_ENTRIES: usize = 64;
pub const MAX_WAIT_EDGES: usize = 64;

pub struct LockEntry {
    pub occupied: bool;
    pub exclusive: bool;
    pub cf_id: u32;
    pub owner_txn: u64;
    pub key_hash: u64;
    pub key_buf: [64]u8;
    pub key_len: usize;
}

pub struct WaitEdge {
    pub waiter_txn: u64;
    pub holder_txn: u64;
}

pub struct StripedLockManager {
    pub entries: [MAX_LOCK_ENTRIES]LockEntry;
    pub lock_count: usize;
    pub wait_edges: [MAX_WAIT_EDGES]WaitEdge;
    pub wait_count: usize;
    pub max_locks: usize;
    pub deadlocks_detected: u64;

    pub static fn init(max_locks: usize): StripedLockManager {
        let m = std.mem.zeroes(StripedLockManager);
        m.max_locks = if (max_locks == 0 || max_locks > MAX_LOCK_ENTRIES) MAX_LOCK_ENTRIES else max_locks;
        return m;
    }

    pub fn tryLock(*_, txn_id: u64, cf_id: u32, key: []const u8, exclusive: bool): Status {
        let h = fnv1aHash64(key);
        let free_slot: (usize)? = null;
        let i: usize = 0;
        while (i < MAX_LOCK_ENTRIES) {
            if (_.entries[i].occupied) {
                if (_.entries[i].cf_id == cf_id && _.entries[i].key_hash == h && bytesEqual(_.entries[i].key_buf[0.._.entries[i].key_len], key)) {
                    if (_.entries[i].owner_txn == txn_id) {
                        if (exclusive) { _.entries[i].exclusive = true; }
                        return Status.ok();
                    }
                    if (_.entries[i].exclusive || exclusive) {
                        if (_.wouldDeadlock(txn_id, _.entries[i].owner_txn)) {
                            _.deadlocks_detected += 1;
                            return Status.fail(RocksError.busy("Resource busy: deadlock detected"));
                        }
                        return Status.fail(RocksError.timedOut("Operation timed out: lock held by another transaction"));
                    }
                }
            } else if (free_slot == null) {
                free_slot = i;
            }
            i += 1;
        }
        if (_.lock_count >= _.max_locks) {
            return Status.fail(RocksError.busy("Resource busy: lock limit reached"));
        }
        if (slot := free_slot) {
            let kn = if (key.len < 64) key.len else 64;
            _.entries[slot].occupied = true;
            _.entries[slot].exclusive = exclusive;
            _.entries[slot].cf_id = cf_id;
            _.entries[slot].owner_txn = txn_id;
            _.entries[slot].key_hash = h;
            @memcpy(_.entries[slot].key_buf[0..kn], key[0..kn]);
            _.entries[slot].key_len = kn;
            _.lock_count += 1;
            return Status.ok();
        }
        return Status.fail(RocksError.busy("Resource busy: no lock slots"));
    }

    pub fn unlockTxn(*_, txn_id: u64) {
        let i: usize = 0;
        while (i < MAX_LOCK_ENTRIES) {
            if (_.entries[i].occupied && _.entries[i].owner_txn == txn_id) {
                _.entries[i].occupied = false;
                if (_.lock_count > 0) { _.lock_count -= 1; }
            }
            i += 1;
        }
        // Remove wait edges involving txn_id
        let w: usize = 0;
        let kept: usize = 0;
        while (w < _.wait_count) {
            if (_.wait_edges[w].waiter_txn != txn_id && _.wait_edges[w].holder_txn != txn_id) {
                _.wait_edges[kept] = _.wait_edges[w];
                kept += 1;
            }
            w += 1;
        }
        _.wait_count = kept;
    }

    pub fn recordWait(*_, waiter: u64, holder: u64) {
        if (_.wait_count < MAX_WAIT_EDGES) {
            _.wait_edges[_.wait_count] = WaitEdge { waiter_txn: waiter, holder_txn: holder };
            _.wait_count += 1;
        }
    }

    pub fn wouldDeadlock(waiter: u64, holder: u64): bool {
        let cur = holder;
        let depth: usize = 0;
        while (depth < 16) {
            if (cur == waiter) { return true; }
            let found: bool = false;
            let i: usize = 0;
            while (i < _.wait_count) {
                if (_.wait_edges[i].waiter_txn == cur) {
                    cur = _.wait_edges[i].holder_txn;
                    found = true;
                    break;
                }
                i += 1;
            }
            if (!found) { return false; }
            depth += 1;
        }
        return false;
    }
}
