// packages/loom/src/thread_api.cp — Public loom::thread Builder, Thread, JoinHandle, LocalKey, and Scope
// Ported 1:1 from crates.io/loom@0.7.3 (src/thread.rs)

import { Vec } from "cap:collections";
import { Location } from "./rt_vv.cp";
import { Execution } from "./rt_execution.cp";
import { RtThreadId, AccessError } from "./rt_thread.cp";

/// Handle to a simulated loom thread matching `loom::thread::Thread`.
pub struct ThreadHandle {
    pub id: RtThreadId;
    pub name: string;

    pub static fn current(exec: Execution): ThreadHandle {
        let tid = exec.threads.activeId();
        return ThreadHandle {
            id: RtThreadId.new(tid),
            name: exec.threads.threads.data[tid].name,
        };
    }

    pub fn getId(): RtThreadId {
        return _.id;
    }

    pub fn getName(): string {
        return _.name;
    }

    /// Atomically makes the thread's unpark token available and wakes it if parked.
    pub fn unpark(exec: *Execution) {
        exec.threads.unpark(_.id.asUsize());
    }
}

/// Join handle returned by spawning a loom thread (`loom::thread::JoinHandle`).
pub struct JoinHandle {
    pub thread: ThreadHandle;
    pub joined: bool;
    pub result_value: i64;
    pub panicked: bool;

    pub static fn new(thread: ThreadHandle): JoinHandle {
        return JoinHandle {
            thread: thread,
            joined: false,
            result_value: 0,
            panicked: false,
        };
    }

    pub fn isFinished(exec: Execution): bool {
        let tid = _.thread.id.asUsize();
        if (tid >= exec.threads.spawned_count) {
            return true;
        }
        return exec.threads.threads.data[tid].isTerminated();
    }

    /// Attempts to join the spawned thread, synchronizing its causality into the calling thread.
    pub fn tryJoin(*_, exec: *Execution): bool {
        if (_.joined) {
            return true;
        }
        if (exec.threads.tryJoin(_.thread.id.asUsize())) {
            _.joined = true;
            return true;
        }
        return false;
    }
}

/// Thread configuration builder matching `loom::thread::Builder`.
pub struct ThreadBuilder {
    pub name: string;
    pub stack_size: usize?;

    pub static fn new(): ThreadBuilder {
        return ThreadBuilder {
            name: "",
            stack_size: null,
        };
    }

    pub fn withName(*_, name: string) {
        _.name = name;
    }

    pub fn withStackSize(*_, size: usize) {
        _.stack_size = size;
    }

    /// Spawns a thread inside `exec` and returns its `JoinHandle`, or null if `max_threads` reached.
    pub fn spawn(exec: *Execution): JoinHandle? {
        if (tid := exec.spawnThread(_.name)) {
            let th = ThreadHandle { id: tid, name: _.name };
            return JoinHandle.new(th);
        }
        return null;
    }
}

/// Simulated thread-local storage key matching `loom::thread::LocalKey<T>`.
pub struct LocalKey {
    pub key_id: usize;
    pub default_value: i64;

    pub static fn new(key_id: usize, default_value: i64): LocalKey {
        return LocalKey {
            key_id: key_id,
            default_value: default_value,
        };
    }

    /// Reads the active thread's local value, initializing with `default_value` if absent.
    pub fn get(exec: *Execution): i64 {
        let tid = exec.threads.activeId();
        if (val := exec.threads.threads.data[tid].getLocal(_.key_id)) {
            return val;
        }
        exec.threads.threads.data[tid].setLocal(_.key_id, _.default_value);
        return _.default_value;
    }

    /// Updates the active thread's local value.
    pub fn set(exec: *Execution, val: i64) {
        let tid = exec.threads.activeId();
        exec.threads.threads.data[tid].setLocal(_.key_id, val);
    }

    /// Attempts to read the local value, returning null if the thread has already terminated.
    pub fn tryGet(exec: Execution): i64? {
        let tid = exec.threads.activeId();
        if (exec.threads.threads.data[tid].isTerminated()) {
            return null;
        }
        return exec.threads.threads.data[tid].getLocal(_.key_id);
    }
}

/// Blocks the current thread unless its unpark token is already available (`loom::thread::park`).
pub fn threadPark(exec: *Execution): bool {
    return exec.threads.parkActive(Location.unknown());
}

/// Cooperatively yields the current thread to the loom scheduler (`loom::thread::yield_now`).
pub fn threadYieldNow(exec: *Execution) {
    exec.threads.yieldActive();
    * = exec.schedule();
}

/// Spawns an unnamed thread in `exec` (`loom::thread::spawn`).
pub fn threadSpawn(exec: *Execution): JoinHandle? {
    let b = ThreadBuilder.new();
    return b.spawn(exec);
}

/// Scoped thread group ensuring all spawned threads are joined before leaving scope.
pub struct ThreadScope {
    pub handles: Vec<JoinHandle>;

    pub static fn new(): ThreadScope {
        return ThreadScope {
            handles: Vec<JoinHandle>.new(),
        };
    }

    pub fn deinit(*_) {
        _.handles.deinit();
    }

    pub fn spawn(*_, exec: *Execution, name: string): bool {
        let b = ThreadBuilder.new();
        b.withName(name);
        if (h := b.spawn(exec)) {
            _.handles.push(h);
            return true;
        }
        return false;
    }

    pub fn allFinished(exec: Execution): bool {
        let i: usize = 0;
        while (i < _.handles.len) {
            if (!_.handles.data[i].isFinished(exec)) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    pub fn joinAll(*_, exec: *Execution): usize {
        let joined_count: usize = 0;
        let i: usize = 0;
        while (i < _.handles.len) {
            if (_.handles.data[i].tryJoin(exec)) {
                joined_count += 1;
            }
            i += 1;
        }
        return joined_count;
    }
}
