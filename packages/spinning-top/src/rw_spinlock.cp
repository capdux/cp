// Readers-writer spinlock implementation based on `spinning_top::rw_spinlock`.
// Supports shared readers, exclusive writers, upgradable readers,
// lock upgrades (upgradable -> exclusive), and lock downgrades (exclusive -> shared/upgradable).

const std = @import("std");
import { Spin, Backoff } from "./relax.cp";

/// Bit shift for normal shared reader count (bits 2..).
pub const RW_SHARED: usize = 1 << 2;
/// Special upgradable shared lock flag (bit 1).
pub const RW_UPGRADABLE: usize = 1 << 1;
/// Exclusive writer lock flag (bit 0).
pub const RW_EXCLUSIVE: usize = 1;

/// Raw read-preferring readers-writer spinlock backed by `std.atomic.Value(usize)`.
pub fn RawRwSpinlock(comptime R: type): type {
    return struct {
        lock: std.atomic.Value(usize),

        pub static fn init(): @This() {
            return @This(){
                .lock = std.atomic.Value(usize).init(0),
            };
        }

        /// Returns true if any lock (shared, upgradable, or exclusive) is currently held.
        pub fn isLocked(): bool {
            return _.lock.load(.monotonic) != 0;
        }

        /// Returns true if at least one normal shared reader lock is held.
        pub fn isLockedShared(): bool {
            return (_.lock.load(.monotonic) & ~(RW_EXCLUSIVE | RW_UPGRADABLE)) != 0;
        }

        /// Returns true if the upgradable reader lock is held.
        pub fn isLockedUpgradable(): bool {
            return (_.lock.load(.monotonic) & RW_UPGRADABLE) == RW_UPGRADABLE;
        }

        /// Returns true if the exclusive writer lock is held.
        pub fn isLockedExclusive(): bool {
            return (_.lock.load(.monotonic) & RW_EXCLUSIVE) == RW_EXCLUSIVE;
        }

        /// Returns the current number of normal shared readers.
        pub fn readerCount(): usize {
            return _.lock.load(.monotonic) >> 2;
        }

        fn acquireShared(*_): usize {
            const value = _.lock.fetchAdd(RW_SHARED, .acquire);
            if (value > std.math.maxInt(usize) / 2) {
                * = _.lock.fetchSub(RW_SHARED, .monotonic);
                @panic("Too many shared locks, cannot safely proceed");
            }
            return value;
        }

        /// Attempts to acquire a shared reader lock without blocking.
        pub fn tryLockShared(*_): bool {
            const value = _.acquireShared();
            const acquired = (value & RW_EXCLUSIVE) != RW_EXCLUSIVE;
            if (!acquired) {
                _.unlockShared();
            }
            return acquired;
        }

        /// Acquires a shared reader lock, spinning with relax strategy `R` if a writer holds the lock.
        pub fn lockShared(*_) {
            let relaxer = R.init();
            while (true) {
                if (_.tryLockShared()) {
                    return;
                }
                relaxer.relax();
            }
        }

        /// Releases one shared reader lock.
        pub fn unlockShared(*_) {
            * = _.lock.fetchSub(RW_SHARED, .release);
        }

        /// Attempts to acquire the exclusive writer lock without blocking.
        pub fn tryLockExclusive(*_): bool {
            return _.lock.cmpxchgStrong(0, RW_EXCLUSIVE, .acquire, .monotonic) == null;
        }

        /// Acquires the exclusive writer lock, spinning until no readers or writers remain.
        pub fn lockExclusive(*_) {
            let relaxer = R.init();
            while (true) {
                if (_.tryLockExclusive()) {
                    return;
                }
                relaxer.relax();
            }
        }

        /// Releases the exclusive writer lock.
        pub fn unlockExclusive(*_) {
            * = _.lock.rmw(.And, ~RW_EXCLUSIVE, .release);
        }

        /// Atomically downgrades an exclusive writer lock into a shared reader lock.
        pub fn downgrade(*_) {
            * = _.acquireShared();
            _.unlockExclusive();
        }

        /// Attempts to acquire the upgradable reader lock without blocking.
        pub fn tryLockUpgradable(*_): bool {
            let state = _.lock.load(.monotonic);
            while (true) {
                if ((state & (RW_EXCLUSIVE | RW_UPGRADABLE)) != 0) {
                    return false;
                }
                const next = state | RW_UPGRADABLE;
                if (prev := _.lock.cmpxchgWeak(state, next, .acquire, .monotonic)) {
                    state = prev;
                } else {
                    return true;
                }
            }
        }

        /// Acquires the upgradable reader lock, spinning until no exclusive or upgradable lock is held.
        pub fn lockUpgradable(*_) {
            let relaxer = R.init();
            while (true) {
                if (_.tryLockUpgradable()) {
                    return;
                }
                relaxer.relax();
            }
        }

        /// Releases the upgradable reader lock.
        pub fn unlockUpgradable(*_) {
            * = _.lock.rmw(.And, ~RW_UPGRADABLE, .release);
        }

        /// Attempts to upgrade an upgradable reader lock into an exclusive writer lock.
        /// Succeeds only when no other shared readers are currently active.
        pub fn tryUpgrade(*_): bool {
            return _.lock.cmpxchgStrong(RW_UPGRADABLE, RW_EXCLUSIVE, .acquire, .monotonic) == null;
        }

        /// Upgrades an upgradable reader lock into an exclusive writer lock, spinning until readers drain.
        pub fn upgrade(*_) {
            let relaxer = R.init();
            while (true) {
                if (_.tryUpgrade()) {
                    return;
                }
                relaxer.relax();
            }
        }

        /// Atomically downgrades an upgradable reader lock into a normal shared reader lock.
        pub fn downgradeUpgradable(*_) {
            * = _.acquireShared();
            _.unlockUpgradable();
        }

        /// Atomically downgrades an exclusive writer lock into an upgradable reader lock.
        pub fn downgradeToUpgradable(*_) {
            * = _.lock.rmw(.Xor, RW_UPGRADABLE | RW_EXCLUSIVE, .release);
        }
    };
}

/// Readers-writer spinlock protecting a value of type `T` with `RawRwSpinlock(R)`.
pub fn RwSpinlockWith(comptime R: type, comptime T: type): type {
    const Raw = RawRwSpinlock(R);

    return struct {
        const Self = @This();

        raw: Raw,
        data: T,

        /// Shared read guard (multiple may coexist concurrently).
        pub struct RwReadGuard {
            lock_ptr: *Self,
            held: bool,

            pub fn get(): *const T {
                return &_.lock_ptr.data;
            }

            pub fn load(): T {
                return _.lock_ptr.data;
            }

            pub fn unlock(*_) {
                if (_.held) {
                    _.held = false;
                    _.lock_ptr.raw.unlockShared();
                }
            }

            pub fn isHeld(): bool {
                return _.held;
            }
        }

        /// Exclusive write guard (sole holder of the lock).
        pub struct RwWriteGuard {
            lock_ptr: *Self,
            held: bool,

            pub fn get(): *const T {
                return &_.lock_ptr.data;
            }

            pub fn getMut(*_): *T {
                return &_.lock_ptr.data;
            }

            pub fn load(): T {
                return _.lock_ptr.data;
            }

            pub fn store(*_, value: T) {
                _.lock_ptr.data = value;
            }

            pub fn unlock(*_) {
                if (_.held) {
                    _.held = false;
                    _.lock_ptr.raw.unlockExclusive();
                }
            }

            /// Atomically downgrades this write guard into a shared `ReadGuard`.
            pub fn downgrade(*_): RwReadGuard {
                _.held = false;
                _.lock_ptr.raw.downgrade();
                return RwReadGuard{ .lock_ptr = _.lock_ptr, .held = true };
            }

            /// Atomically downgrades this write guard into an `UpgradableReadGuard`.
            pub fn downgradeToUpgradable(*_): UpgradableReadGuard {
                _.held = false;
                _.lock_ptr.raw.downgradeToUpgradable();
                return UpgradableReadGuard{ .lock_ptr = _.lock_ptr, .held = true };
            }

            pub fn isHeld(): bool {
                return _.held;
            }
        }

        /// Upgradable read guard (coexists with shared readers; can upgrade to a `WriteGuard`).
        pub struct UpgradableReadGuard {
            lock_ptr: *Self,
            held: bool,

            pub fn get(): *const T {
                return &_.lock_ptr.data;
            }

            pub fn load(): T {
                return _.lock_ptr.data;
            }

            pub fn unlock(*_) {
                if (_.held) {
                    _.held = false;
                    _.lock_ptr.raw.unlockUpgradable();
                }
            }

            /// Upgrades this guard to an exclusive `WriteGuard`, spinning until all readers finish.
            pub fn upgrade(*_): RwWriteGuard {
                _.held = false;
                _.lock_ptr.raw.upgrade();
                return RwWriteGuard{ .lock_ptr = _.lock_ptr, .held = true };
            }

            /// Attempts to upgrade to an exclusive `RwWriteGuard` without blocking.
            /// If other readers remain, returns `null` and keeps this upgradable guard held.
            pub fn tryUpgrade(*_): RwWriteGuard? {
                if (_.lock_ptr.raw.tryUpgrade()) {
                    _.held = false;
                    return RwWriteGuard{ .lock_ptr = _.lock_ptr, .held = true };
                }
                return null;
            }

            /// Downgrades this upgradable guard into a normal shared `RwReadGuard`.
            pub fn downgrade(*_): RwReadGuard {
                _.held = false;
                _.lock_ptr.raw.downgradeUpgradable();
                return RwReadGuard{ .lock_ptr = _.lock_ptr, .held = true };
            }

            pub fn isHeld(): bool {
                return _.held;
            }
        }

        pub static fn init(value: T): Self {
            return Self{
                .raw = Raw.init(),
                .data = value,
            };
        }

        pub fn read(*_): RwReadGuard {
            _.raw.lockShared();
            return RwReadGuard{ .lock_ptr = _, .held = true };
        }

        pub fn tryRead(*_): RwReadGuard? {
            if (_.raw.tryLockShared()) {
                return RwReadGuard{ .lock_ptr = _, .held = true };
            }
            return null;
        }

        pub fn write(*_): RwWriteGuard {
            _.raw.lockExclusive();
            return RwWriteGuard{ .lock_ptr = _, .held = true };
        }

        pub fn tryWrite(*_): RwWriteGuard? {
            if (_.raw.tryLockExclusive()) {
                return RwWriteGuard{ .lock_ptr = _, .held = true };
            }
            return null;
        }

        pub fn upgradableRead(*_): UpgradableReadGuard {
            _.raw.lockUpgradable();
            return UpgradableReadGuard{ .lock_ptr = _, .held = true };
        }

        pub fn tryUpgradableRead(*_): UpgradableReadGuard? {
            if (_.raw.tryLockUpgradable()) {
                return UpgradableReadGuard{ .lock_ptr = _, .held = true };
            }
            return null;
        }

        pub fn isLocked(): bool {
            return _.raw.isLocked();
        }

        pub fn isLockedExclusive(): bool {
            return _.raw.isLockedExclusive();
        }

        pub fn readerCount(): usize {
            return _.raw.readerCount();
        }

        pub fn getMut(*_): *T {
            return &_.data;
        }

        pub fn intoInner(): T {
            return _.data;
        }
    };
}

/// Readers-writer spinlock using rapid `Spin` relaxation.
pub fn RwSpinlock(comptime T: type): type {
    return RwSpinlockWith(Spin, T);
}

/// Readers-writer spinlock using exponential `Backoff` relaxation.
pub fn BackoffRwSpinlock(comptime T: type): type {
    return RwSpinlockWith(Backoff, T);
}
