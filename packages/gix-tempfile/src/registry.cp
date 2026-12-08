// packages/gix-tempfile/src/registry.cp — Global fork-safe and signal-safe tempfile registry

const std = @import("std");
import { ForksafeTempfile, currentProcessId } from "./forksafe.cp";

pub const MAX_REGISTRY_SLOTS: usize = 2048;

/// A single slot in the fixed-capacity lock-free-friendly registry table.
struct RegistrySlot {
    pub occupied: bool = false;
    pub id: usize = 0;
    pub entry: ForksafeTempfile? = null;
}

/// Global registry state protected by an atomic spinlock that supports `tryLock()` for signal safety.
struct GlobalRegistry {
    pub lock_state: std.atomic.Value(u32) = std.atomic.Value(u32).init(0);
    pub next_id: std.atomic.Value(usize) = std.atomic.Value(usize).init(1);
    pub initialized: bool = false;
    pub slots: [MAX_REGISTRY_SLOTS]RegistrySlot = undefined;

    fn ensureInit(*_) {
        if (!_.initialized) {
            for (i of 0..MAX_REGISTRY_SLOTS) {
                _.slots[i] = RegistrySlot {};
            }
            _.initialized = true;
        }
    }

    /// Acquire the spinlock (normal non-signal path).
    pub fn lock(*_) {
        while (_.lock_state.cmpxchgWeak(0, 1, .acquire, .monotonic) != null) {
            std.atomic.spinLoopHint();
        }
        _.ensureInit();
    }

    /// Try to acquire the spinlock without blocking (async-signal-safe path).
    pub fn tryLock(*_): bool {
        if (_.lock_state.cmpxchgStrong(0, 1, .acquire, .monotonic) != null) {
            return false;
        }
        _.ensureInit();
        return true;
    }

    /// Release the spinlock.
    pub fn unlock(*_) {
        _.lock_state.store(0, .release);
    }

    /// Allocate a monotonically increasing unique tempfile handle ID.
    pub fn allocateId(*_): usize {
        return _.next_id.fetchAdd(1, .seq_cst);
    }

    /// Insert a new registered tempfile under `id`. Returns true on success.
    pub fn insert(*_, id: usize, entry: ForksafeTempfile): bool {
        _.lock();
        defer _.unlock();
        for (i of 0..MAX_REGISTRY_SLOTS) {
            if (!_.slots[i].occupied) {
                _.slots[i] = RegistrySlot {
                    occupied: true,
                    id: id,
                    entry: entry,
                };
                return true;
            }
        }
        return false;
    }

    /// Remove and return the registered tempfile for `id`, or `null` if already taken/cleaned.
    pub fn remove(*_, id: usize): ForksafeTempfile? {
        _.lock();
        defer _.unlock();
        for (i of 0..MAX_REGISTRY_SLOTS) {
            if (_.slots[i].occupied and _.slots[i].id == id) {
                const taken = _.slots[i].entry;
                _.slots[i].occupied = false;
                _.slots[i].id = 0;
                _.slots[i].entry = null;
                return taken;
            }
        }
        return null;
    }

    /// Check whether a tempfile with `id` is currently registered.
    pub fn contains(*_, id: usize): bool {
        _.lock();
        defer _.unlock();
        for (i of 0..MAX_REGISTRY_SLOTS) {
            if (_.slots[i].occupied and _.slots[i].id == id) {
                return _.slots[i].entry != null;
            }
        }
        return false;
    }

    /// Count how many tempfiles are currently registered across all processes.
    pub fn count(*_): usize {
        _.lock();
        defer _.unlock();
        let n: usize = 0;
        for (i of 0..MAX_REGISTRY_SLOTS) {
            if (_.slots[i].occupied and _.slots[i].entry != null) {
                n += 1;
            }
        }
        return n;
    }

    /// Count how many tempfiles are currently registered for `pid`.
    pub fn countForPid(*_, pid: u32): usize {
        _.lock();
        defer _.unlock();
        let n: usize = 0;
        for (i of 0..MAX_REGISTRY_SLOTS) {
            if (_.slots[i].occupied) {
                if (tf := _.slots[i].entry) {
                    if (tf.owning_process_id == pid) {
                        n += 1;
                    }
                }
            }
        }
        return n;
    }
}

let GLOBAL_REGISTRY: GlobalRegistry = GlobalRegistry {};

pub fn nextHandleId(): usize { return GLOBAL_REGISTRY.allocateId(); }
pub fn registerTempfile(id: usize, tf: ForksafeTempfile): bool { return GLOBAL_REGISTRY.insert(id, tf); }
pub fn unregisterTempfile(id: usize): ForksafeTempfile? { return GLOBAL_REGISTRY.remove(id); }
pub fn isRegistered(id: usize): bool { return GLOBAL_REGISTRY.contains(id); }
pub fn activeTempfileCount(): usize { return GLOBAL_REGISTRY.countForPid(currentProcessId()); }
pub fn totalRegisteredCount(): usize { return GLOBAL_REGISTRY.count(); }

/// Remove all tempfiles still registered on our global registry for the current PID,
/// leaking heap buffers to remain async-signal-safe. All errors are ignored.
pub fn cleanupTempfilesSignalSafe() {
    const pid = currentProcessId();
    if (!GLOBAL_REGISTRY.tryLock()) {
        return;
    }
    defer GLOBAL_REGISTRY.unlock();
    for (i of 0..MAX_REGISTRY_SLOTS) {
        if (GLOBAL_REGISTRY.slots[i].occupied) {
            if (tf := GLOBAL_REGISTRY.slots[i].entry) {
                if (tf.owning_process_id == pid) {
                    let owned = tf;
                    GLOBAL_REGISTRY.slots[i].occupied = false;
                    GLOBAL_REGISTRY.slots[i].id = 0;
                    GLOBAL_REGISTRY.slots[i].entry = null;
                    owned.dropWithoutDeallocation();
                }
            }
        }
    }
}

/// Remove all tempfiles still registered on our global registry for the current PID.
/// Must not be called from inside a signal handler; use `cleanupTempfilesSignalSafe()` there.
pub fn cleanupTempfiles() {
    const pid = currentProcessId();
    GLOBAL_REGISTRY.lock();
    defer GLOBAL_REGISTRY.unlock();
    for (i of 0..MAX_REGISTRY_SLOTS) {
        if (GLOBAL_REGISTRY.slots[i].occupied) {
            if (tf := GLOBAL_REGISTRY.slots[i].entry) {
                if (tf.owning_process_id == pid) {
                    let owned = tf;
                    GLOBAL_REGISTRY.slots[i].occupied = false;
                    GLOBAL_REGISTRY.slots[i].id = 0;
                    GLOBAL_REGISTRY.slots[i].entry = null;
                    owned.dropImpl();
                }
            }
        }
    }
}
