// Single-flight / thundering-herd claim coalescing registry & guard tokens
// Migrated from crates.io/cached@4.2.0 (src/claim.rs)

import {
    CacheClock,
    CacheError,
    CacheVec,
    KeyHasher,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    tableCapacityFor,
} from "./traits.cp";

const std = @import("std");

// ============================================================================
// ClaimState & ClaimStats
// ============================================================================

/// Lifecycle state of an in-flight key claim.
pub enum ClaimState: u8 {
    /// Key is not currently claimed by any caller.
    Unclaimed = 0,
    /// Key is actively claimed by a single winner executing refresh work.
    Claimed = 1,
    /// Work finished normally and the claim was released.
    Completed = 2,
    /// Work was cancelled / aborted and the claim was released.
    Cancelled = 3,
    /// Claim exceeded its lease timeout and was reclaimed.
    TimedOut = 4,
}

/// Telemetry counters for `ClaimRegistry` / `ClaimTable`.
pub struct ClaimStats {
    pub total_attempts: u64,
    pub acquired: u64,
    pub coalesced: u64,
    pub released: u64,
    pub expired_leases: u64,
    pub active_claims: usize,
    pub peak_claims: usize,

    pub static fn new(): ClaimStats {
        return ClaimStats {
            total_attempts: 0,
            acquired: 0,
            coalesced: 0,
            released: 0,
            expired_leases: 0,
            active_claims: 0,
            peak_claims: 0,
        };
    }

    /// Fraction of claim attempts that were deduplicated (coalesced).
    pub fn coalesceRatio(): f64 {
        if (_.total_attempts == 0) {
            return 0.0;
        }
        return (_.coalesced as f64) / (_.total_attempts as f64);
    }

    pub fn reset(*_) {
        _.total_attempts = 0;
        _.acquired = 0;
        _.coalesced = 0;
        _.released = 0;
        _.expired_leases = 0;
        _.peak_claims = _.active_claims;
    }
}

// ============================================================================
// ClaimGuard / Claim — Active Claim Token
// ============================================================================

/// Token returned to the caller that wins a claim on a key.
///
/// Pass the guard to `registry.releaseGuard(&guard)` (or `registry.release(guard.key)`)
/// once the refresh work finishes so subsequent callers can claim the key again.
pub struct ClaimGuard {
    pub key: []u8,
    pub token_id: u64,
    pub acquired_at_ns: i64,
    pub lease_ns: i64,
    pub state: ClaimState,

    pub static fn new(key: []u8, token_id: u64, acquired_at_ns: i64, lease_ns: i64): ClaimGuard {
        return ClaimGuard {
            key: key,
            token_id: token_id,
            acquired_at_ns: acquired_at_ns,
            lease_ns: lease_ns,
            state: ClaimState.Claimed,
        };
    }

    pub fn deinit(*_) {
        freeKeyBytes(_.key);
        let empty: [0]u8 = [];
        _.key = empty[0..0];
        if (_.state == ClaimState.Claimed) {
            _.state = ClaimState.Cancelled;
        }
    }

    pub fn keySlice(): []const u8 {
        return _.key;
    }

    pub fn isActive(): bool {
        return _.state == ClaimState.Claimed;
    }

    pub fn isLeaseExpiredAt(now_ns: i64): bool {
        if (_.lease_ns <= 0) {
            return false;
        }
        return now_ns >= (_.acquired_at_ns + _.lease_ns);
    }

    pub fn markCompleted(*_) {
        _.state = ClaimState.Completed;
    }

    pub fn markCancelled(*_) {
        _.state = ClaimState.Cancelled;
    }
}

/// Alias matching upstream `cached::claim::Claim`.
pub type Claim = ClaimGuard;

// ============================================================================
// Internal Hash Table Slot for String-Keyed Claims
// ============================================================================

enum ClaimSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct ClaimSlot {
    pub state: ClaimSlotState,
    pub hash: u64,
    pub key: []u8,
    pub token_id: u64,
    pub acquired_at_ns: i64,
    pub lease_ns: i64,

    pub static fn empty(): ClaimSlot {
        let e: [0]u8 = [];
        return ClaimSlot {
            state: ClaimSlotState.Empty,
            hash: 0,
            key: e[0..0],
            token_id: 0,
            acquired_at_ns: 0,
            lease_ns: 0,
        };
    }
}

// ============================================================================
// ClaimRegistry / ClaimTable — String-Keyed Single-Flight Coalescing Table
// ============================================================================

/// Set of keys that currently have refresh work in flight.
///
/// Mirrors `cached::claim::ClaimRegistry`:
/// - `claim(key)` atomically inserts `key` and returns a `ClaimGuard` if unclaimed, or `null` if
///   another caller already owns the claim (so losers can serve stale data immediately without
///   blocking).
/// - Optional lease duration allows automatic reclamation of abandoned claims.
pub struct ClaimRegistry {
    pub slots: []ClaimSlot,
    pub slot_cap: usize,
    pub active_len: usize,
    pub tombstone_len: usize,
    pub next_token_id: u64,
    pub default_lease_ns: i64,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: ClaimStats,

    pub static fn new(): ClaimRegistry {
        return ClaimRegistry.withCapacity(16);
    }

    pub static fn withCapacity(capacity: usize): ClaimRegistry {
        const cap = tableCapacityFor(capacity);
        let buf = unsafe { std.heap.page_allocator.alloc(ClaimSlot, cap) } catch {
            let empty: [0]ClaimSlot = [];
            return ClaimRegistry {
                slots: empty[0..0],
                slot_cap: 0,
                active_len: 0,
                tombstone_len: 0,
                next_token_id: 1,
                default_lease_ns: 0,
                hasher: KeyHasher.defaultHasher(),
                clock: CacheClock.system(),
                stats: ClaimStats.new(),
            };
        };
        let i: usize = 0;
        while (i < cap) {
            buf[i] = ClaimSlot.empty();
            i += 1;
        }
        return ClaimRegistry {
            slots: buf,
            slot_cap: cap,
            active_len: 0,
            tombstone_len: 0,
            next_token_id: 1,
            default_lease_ns: 0,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: ClaimStats.new(),
        };
    }

    pub static fn withLeaseNs(lease_ns: i64): ClaimRegistry {
        let reg = ClaimRegistry.new();
        reg.default_lease_ns = lease_ns;
        return reg;
    }

    pub static fn withClock(clock: CacheClock): ClaimRegistry {
        let reg = ClaimRegistry.new();
        reg.clock = clock;
        return reg;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slot_cap) {
            if (_.slots[i].state == ClaimSlotState.Occupied) {
                freeKeyBytes(_.slots[i].key);
            }
            i += 1;
        }
        if (_.slot_cap > 0) {
            unsafe { std.heap.page_allocator.free(_.slots); }
        }
        let empty: [0]ClaimSlot = [];
        _.slots = empty[0..0];
        _.slot_cap = 0;
        _.active_len = 0;
        _.tombstone_len = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_slots = unsafe { std.heap.page_allocator.alloc(ClaimSlot, new_cap) } catch return false;
        let i: usize = 0;
        while (i < new_cap) {
            new_slots[i] = ClaimSlot.empty();
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slot_cap) {
            if (_.slots[j].state == ClaimSlotState.Occupied) {
                let idx = (_.slots[j].hash as usize) & idx_mask;
                while (new_slots[idx].state == ClaimSlotState.Occupied) {
                    idx = (idx + 1) & idx_mask;
                }
                new_slots[idx] = _.slots[j];
            }
            j += 1;
        }
        if (_.slot_cap > 0) {
            unsafe { std.heap.page_allocator.free(_.slots); }
        }
        _.slots = new_slots;
        _.slot_cap = new_cap;
        _.tombstone_len = 0;
        return true;
    }

    fn maybeGrow(*_): bool {
        if (_.slot_cap == 0) {
            return _.rehash(16);
        }
        if ((_.active_len + _.tombstone_len + 1) * 4 >= _.slot_cap * 3) {
            const target = if (_.active_len * 2 >= _.slot_cap) (_.slot_cap * 2) else _.slot_cap;
            return _.rehash(target);
        }
        return true;
    }

    fn findSlotIndex(key: []const u8, hash: u64): usize? {
        if (_.slot_cap == 0) {
            return null;
        }
        const idx_mask = _.slot_cap - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slot_cap) {
            const st = _.slots[idx].state;
            if (st == ClaimSlotState.Empty) {
                return null;
            }
            if (st == ClaimSlotState.Occupied && _.slots[idx].hash == hash && keysEqual(_.slots[idx].key, key)) {
                return idx;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    fn isSlotLeaseExpired(idx: usize, now_ns: i64): bool {
        const lease = _.slots[idx].lease_ns;
        if (lease <= 0) {
            return false;
        }
        return now_ns >= (_.slots[idx].acquired_at_ns + lease);
    }

    /// Attempts to claim `key` using the registry's default lease.
    /// Returns a `ClaimGuard` if this caller won the claim, or `null` if already claimed.
    pub fn claim(*_, key: []const u8): ClaimGuard? {
        return _.claimWithLeaseNs(key, _.default_lease_ns);
    }

    /// Alias for `claim`.
    pub fn tryClaim(*_, key: []const u8): ClaimGuard? {
        return _.claimWithLeaseNs(key, _.default_lease_ns);
    }

    /// Attempts to claim `key` with an explicit lease duration in nanoseconds (`0` = no lease timeout).
    pub fn claimWithLeaseNs(*_, key: []const u8, lease_ns: i64): ClaimGuard? {
        _.stats.total_attempts += 1;
        if (!_.maybeGrow()) {
            return null;
        }
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(key);
        const idx_mask = _.slot_cap - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slot_cap) {
            const st = _.slots[idx].state;
            if (st == ClaimSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const slot_key = cloneKeyBytes(key) catch return null;
                const guard_key = cloneKeyBytes(key) catch {
                    freeKeyBytes(slot_key);
                    return null;
                };
                if (first_tombstone != null) {
                    _.tombstone_len -= 1;
                }
                const tok = _.next_token_id;
                _.next_token_id += 1;
                _.slots[target] = ClaimSlot {
                    state: ClaimSlotState.Occupied,
                    hash: hash,
                    key: slot_key,
                    token_id: tok,
                    acquired_at_ns: now_ns,
                    lease_ns: lease_ns,
                };
                _.active_len += 1;
                _.stats.acquired += 1;
                _.stats.active_claims = _.active_len;
                if (_.active_len > _.stats.peak_claims) {
                    _.stats.peak_claims = _.active_len;
                }
                return ClaimGuard.new(guard_key, tok, now_ns, lease_ns);
            }
            if (st == ClaimSlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (_.slots[idx].hash == hash && keysEqual(_.slots[idx].key, key)) {
                // Already present: check if its lease has expired.
                if (_.isSlotLeaseExpired(idx, now_ns)) {
                    const guard_key = cloneKeyBytes(key) catch return null;
                    const tok = _.next_token_id;
                    _.next_token_id += 1;
                    _.slots[idx].token_id = tok;
                    _.slots[idx].acquired_at_ns = now_ns;
                    _.slots[idx].lease_ns = lease_ns;
                    _.stats.expired_leases += 1;
                    _.stats.acquired += 1;
                    return ClaimGuard.new(guard_key, tok, now_ns, lease_ns);
                }
                _.stats.coalesced += 1;
                return null;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    /// Returns `true` if `key` currently has an active (non-expired) claim.
    pub fn isClaimed(key: []const u8): bool {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlotIndex(key, hash)) {
            const now_ns = _.clock.nowNs();
            return !_.isSlotLeaseExpired(idx, now_ns);
        }
        return false;
    }

    /// Returns the current `ClaimState` for `key`.
    pub fn stateOf(key: []const u8): ClaimState {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlotIndex(key, hash)) {
            const now_ns = _.clock.nowNs();
            if (_.isSlotLeaseExpired(idx, now_ns)) {
                return ClaimState.TimedOut;
            }
            return ClaimState.Claimed;
        }
        return ClaimState.Unclaimed;
    }

    /// Releases the claim on `key`, returning `true` if a claim was present.
    pub fn release(*_, key: []const u8): bool {
        const hash = _.hasher.hashBytes(key);
        if (idx := _.findSlotIndex(key, hash)) {
            freeKeyBytes(_.slots[idx].key);
            _.slots[idx] = ClaimSlot.empty();
            _.slots[idx].state = ClaimSlotState.Tombstone;
            _.active_len -= 1;
            _.tombstone_len += 1;
            _.stats.released += 1;
            _.stats.active_claims = _.active_len;
            return true;
        }
        return false;
    }

    /// Releases the claim only if the active slot's `token_id` matches `guard.token_id`.
    /// Prevents a slow/timed-out worker from accidentally releasing a newer winner's claim.
    pub fn releaseGuard(*_, guard: *ClaimGuard): bool {
        if (!guard.isActive()) {
            return false;
        }
        const hash = _.hasher.hashBytes(guard.key);
        if (idx := _.findSlotIndex(guard.key, hash)) {
            if (_.slots[idx].token_id == guard.token_id) {
                freeKeyBytes(_.slots[idx].key);
                _.slots[idx] = ClaimSlot.empty();
                _.slots[idx].state = ClaimSlotState.Tombstone;
                _.active_len -= 1;
                _.tombstone_len += 1;
                _.stats.released += 1;
                _.stats.active_claims = _.active_len;
                guard.markCompleted();
                return true;
            }
        }
        guard.markCancelled();
        return false;
    }

    /// Reclaims all claims whose lease has expired, returning the count removed.
    pub fn pruneExpiredLeases(*_): usize {
        const now_ns = _.clock.nowNs();
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.slot_cap) {
            if (_.slots[i].state == ClaimSlotState.Occupied && _.isSlotLeaseExpired(i, now_ns)) {
                freeKeyBytes(_.slots[i].key);
                _.slots[i] = ClaimSlot.empty();
                _.slots[i].state = ClaimSlotState.Tombstone;
                _.active_len -= 1;
                _.tombstone_len += 1;
                _.stats.expired_leases += 1;
                removed += 1;
            }
            i += 1;
        }
        _.stats.active_claims = _.active_len;
        return removed;
    }

    pub fn len(): usize {
        return _.active_len;
    }

    pub fn claimCount(): usize {
        return _.active_len;
    }

    pub fn isEmpty(): bool {
        return _.active_len == 0;
    }

    pub fn peakClaims(): usize {
        return _.stats.peak_claims;
    }

    pub fn getStats(): ClaimStats {
        return _.stats;
    }
}

/// Alias matching requested `ClaimTable`.
pub type ClaimTable = ClaimRegistry;

// ============================================================================
// ClaimTableU64 — Fast Integer-Keyed Single-Flight Coalescing Table
// ============================================================================

struct ClaimSlotU64 {
    pub state: ClaimSlotState,
    pub key: u64,
    pub token_id: u64,
    pub acquired_at_ns: i64,
    pub lease_ns: i64,

    pub static fn empty(): ClaimSlotU64 {
        return ClaimSlotU64 {
            state: ClaimSlotState.Empty,
            key: 0,
            token_id: 0,
            acquired_at_ns: 0,
            lease_ns: 0,
        };
    }
}

/// Allocation-free `u64`-keyed claim registry for high-frequency numeric single-flight coalescing.
pub struct ClaimTableU64 {
    pub slots: []ClaimSlotU64,
    pub slot_cap: usize,
    pub active_len: usize,
    pub tombstone_len: usize,
    pub next_token_id: u64,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: ClaimStats,

    pub static fn new(): ClaimTableU64 {
        return ClaimTableU64.withCapacity(16);
    }

    pub static fn withCapacity(capacity: usize): ClaimTableU64 {
        const cap = tableCapacityFor(capacity);
        let buf = unsafe { std.heap.page_allocator.alloc(ClaimSlotU64, cap) } catch {
            let empty: [0]ClaimSlotU64 = [];
            return ClaimTableU64 {
                slots: empty[0..0],
                slot_cap: 0,
                active_len: 0,
                tombstone_len: 0,
                next_token_id: 1,
                hasher: KeyHasher.defaultHasher(),
                clock: CacheClock.system(),
                stats: ClaimStats.new(),
            };
        };
        let i: usize = 0;
        while (i < cap) {
            buf[i] = ClaimSlotU64.empty();
            i += 1;
        }
        return ClaimTableU64 {
            slots: buf,
            slot_cap: cap,
            active_len: 0,
            tombstone_len: 0,
            next_token_id: 1,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: ClaimStats.new(),
        };
    }

    pub fn deinit(*_) {
        if (_.slot_cap > 0) {
            unsafe { std.heap.page_allocator.free(_.slots); }
        }
        let empty: [0]ClaimSlotU64 = [];
        _.slots = empty[0..0];
        _.slot_cap = 0;
        _.active_len = 0;
        _.tombstone_len = 0;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_slots = unsafe { std.heap.page_allocator.alloc(ClaimSlotU64, new_cap) } catch return false;
        let i: usize = 0;
        while (i < new_cap) {
            new_slots[i] = ClaimSlotU64.empty();
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slot_cap) {
            if (_.slots[j].state == ClaimSlotState.Occupied) {
                const h = _.hasher.hashU64(_.slots[j].key);
                let idx = (h as usize) & idx_mask;
                while (new_slots[idx].state == ClaimSlotState.Occupied) {
                    idx = (idx + 1) & idx_mask;
                }
                new_slots[idx] = _.slots[j];
            }
            j += 1;
        }
        if (_.slot_cap > 0) {
            unsafe { std.heap.page_allocator.free(_.slots); }
        }
        _.slots = new_slots;
        _.slot_cap = new_cap;
        _.tombstone_len = 0;
        return true;
    }

    /// Claims numeric key `key`, returning a non-zero `token_id` if acquired or `null` if busy.
    pub fn claim(*_, key: u64): u64? {
        _.stats.total_attempts += 1;
        if (_.slot_cap == 0) {
            if (!_.rehash(16)) return null;
        } else if ((_.active_len + _.tombstone_len + 1) * 4 >= _.slot_cap * 3) {
            const target = if (_.active_len * 2 >= _.slot_cap) (_.slot_cap * 2) else _.slot_cap;
            if (!_.rehash(target)) return null;
        }
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slot_cap - 1;
        let idx = (h as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slot_cap) {
            const st = _.slots[idx].state;
            if (st == ClaimSlotState.Empty) {
                const target = first_tombstone ?? idx;
                if (first_tombstone != null) {
                    _.tombstone_len -= 1;
                }
                const tok = _.next_token_id;
                _.next_token_id += 1;
                _.slots[target] = ClaimSlotU64 {
                    state: ClaimSlotState.Occupied,
                    key: key,
                    token_id: tok,
                    acquired_at_ns: _.clock.nowNs(),
                    lease_ns: 0,
                };
                _.active_len += 1;
                _.stats.acquired += 1;
                _.stats.active_claims = _.active_len;
                if (_.active_len > _.stats.peak_claims) {
                    _.stats.peak_claims = _.active_len;
                }
                return tok;
            }
            if (st == ClaimSlotState.Tombstone) {
                if (first_tombstone == null) {
                    first_tombstone = idx;
                }
            } else if (_.slots[idx].key == key) {
                _.stats.coalesced += 1;
                return null;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    pub fn isClaimed(key: u64): bool {
        if (_.slot_cap == 0) return false;
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slot_cap - 1;
        let idx = (h as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slot_cap) {
            const st = _.slots[idx].state;
            if (st == ClaimSlotState.Empty) return false;
            if (st == ClaimSlotState.Occupied && _.slots[idx].key == key) return true;
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return false;
    }

    pub fn release(*_, key: u64): bool {
        if (_.slot_cap == 0) return false;
        const h = _.hasher.hashU64(key);
        const idx_mask = _.slot_cap - 1;
        let idx = (h as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slot_cap) {
            const st = _.slots[idx].state;
            if (st == ClaimSlotState.Empty) return false;
            if (st == ClaimSlotState.Occupied && _.slots[idx].key == key) {
                _.slots[idx].state = ClaimSlotState.Tombstone;
                _.active_len -= 1;
                _.tombstone_len += 1;
                _.stats.released += 1;
                _.stats.active_claims = _.active_len;
                return true;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.active_len;
    }

    pub fn isEmpty(): bool {
        return _.active_len == 0;
    }
}
