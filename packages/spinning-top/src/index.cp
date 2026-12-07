// Source: crates.io/spinning_top@0.4.0 (https://github.com/rust-osdev/spinning_top, MIT OR Apache-2.0) | Upstream LOC: 758 -> CP LOC: 690 (91.0%)
// Simple atomic spinlocks (Spinlock / BackoffSpinlock Mutex and RwSpinlock / BackoffRwSpinlock)
// using `std.atomic` with Acquire/Release memory ordering, upgradable reader guards, and lock downgrade.

export { Spin, Backoff } from "./relax.cp";
export {
    RawSpinlock,
    MappedSpinlockGuard,
    SpinlockWith,
    Spinlock,
    BackoffSpinlock,
} from "./spinlock.cp";
export {
    RW_SHARED,
    RW_UPGRADABLE,
    RW_EXCLUSIVE,
    RawRwSpinlock,
    RwSpinlockWith,
    RwSpinlock,
    BackoffRwSpinlock,
} from "./rw_spinlock.cp";
