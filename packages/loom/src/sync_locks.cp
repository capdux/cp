// packages/loom/src/sync_locks.cp — Public loom::sync primitives (LoomMutex, LoomRwLock, Condvar, Notify, Arc, Barrier, MPSC)
// Ported 1:1 from crates.io/loom@0.7.3 (src/sync/{mutex,rwlock,condvar,notify,arc,barrier,mpsc}.rs)

import { Location } from "./rt_vv.cp";
import { Execution, ObjectId } from "./rt_execution.cp";

/// Mock `LoomMutex` backed by loom's runtime `RtMutex`.
pub struct LoomMutex {
    pub object_id: ObjectId;
    pub value: i64;

    pub static fn new(exec: *Execution, value: i64): LoomMutex {
        return LoomMutex {
            object_id: exec.objects.createMutex(true),
            value: value,
        };
    }

    pub fn tryLock(exec: *Execution): bool {
        return exec.objects.mutexes.data[_.object_id.index].tryLock(*exec.threads);
    }

    pub fn lock(exec: *Execution): bool {
        return exec.objects.mutexes.data[_.object_id.index].lock(*exec.threads, Location.unknown());
    }

    pub fn unlock(exec: *Execution): bool {
        return exec.objects.mutexes.data[_.object_id.index].unlock(*exec.threads);
    }

    pub fn isLocked(exec: Execution): bool {
        return exec.objects.mutexes.data[_.object_id.index].isLocked();
    }

    pub fn getValue(): i64 {
        return _.value;
    }

    pub fn setValue(*_, v: i64) {
        _.value = v;
    }
}

/// Mock `LoomRwLock` backed by loom's runtime `RtRwLock`.
pub struct LoomRwLock {
    pub object_id: ObjectId;
    pub value: i64;

    pub static fn new(exec: *Execution, value: i64): LoomRwLock {
        return LoomRwLock {
            object_id: exec.objects.createRwLock(),
            value: value,
        };
    }

    pub fn tryRead(exec: *Execution): bool {
        return exec.objects.rwlocks.data[_.object_id.index].tryRead(*exec.threads);
    }

    pub fn read(exec: *Execution): bool {
        return exec.objects.rwlocks.data[_.object_id.index].readLock(*exec.threads, Location.unknown());
    }

    pub fn readUnlock(exec: *Execution): bool {
        return exec.objects.rwlocks.data[_.object_id.index].readUnlock(*exec.threads);
    }

    pub fn tryWrite(exec: *Execution): bool {
        return exec.objects.rwlocks.data[_.object_id.index].tryWrite(*exec.threads);
    }

    pub fn write(exec: *Execution): bool {
        return exec.objects.rwlocks.data[_.object_id.index].writeLock(*exec.threads, Location.unknown());
    }

    pub fn writeUnlock(exec: *Execution): bool {
        return exec.objects.rwlocks.data[_.object_id.index].writeUnlock(*exec.threads);
    }

    pub fn readerCount(exec: Execution): usize {
        return exec.objects.rwlocks.data[_.object_id.index].reader_count;
    }
}

/// Timeout indicator returned by `Condvar::waitTimeout`.
pub struct WaitTimeoutResult {
    pub timed_out: bool;

    pub static fn new(timed_out: bool): WaitTimeoutResult {
        return WaitTimeoutResult { timed_out: timed_out };
    }

    pub fn timedOut(): bool {
        return _.timed_out;
    }
}

/// Mock `Condvar` backed by loom's runtime `RtCondvar`.
pub struct Condvar {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution): Condvar {
        return Condvar {
            object_id: exec.objects.createCondvar(),
        };
    }

    pub fn wait(exec: *Execution, mutex: LoomMutex): bool {
        return exec.objects.condvars.data[_.object_id.index].wait(
            *exec.threads,
            *exec.path,
            *exec.objects.mutexes.data[mutex.object_id.index],
            Location.unknown(),
        );
    }

    pub fn notifyOne(exec: *Execution): bool {
        return exec.objects.condvars.data[_.object_id.index].notifyOne(*exec.threads);
    }

    pub fn notifyAll(exec: *Execution): usize {
        return exec.objects.condvars.data[_.object_id.index].notifyAll(*exec.threads);
    }
}

/// Mock `Notify` backed by loom's runtime `RtNotify`.
pub struct Notify {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution): Notify {
        return Notify {
            object_id: exec.objects.createNotify(true),
        };
    }

    pub fn notify(exec: *Execution) {
        exec.objects.notifies.data[_.object_id.index].notify(*exec.threads);
    }

    pub fn wait(exec: *Execution): bool {
        return exec.objects.notifies.data[_.object_id.index].wait(*exec.threads, *exec.path, Location.unknown());
    }
}

/// Mock `Arc` with Release-Acquire reference counting tracked by loom's `RtArc`.
pub struct Arc {
    pub object_id: ObjectId;
    pub value: i64;

    pub static fn new(exec: *Execution, value: i64): Arc {
        return Arc {
            object_id: exec.objects.createArc(),
            value: value,
        };
    }

    pub fn cloneRef(exec: *Execution): Arc {
        * = exec.objects.arcs.data[_.object_id.index].refInc(*exec.threads);
        return Arc {
            object_id: _.object_id,
            value: _.value,
        };
    }

    /// Drops this Arc handle. Returns true if the strong count reached zero (final drop).
    pub fn dropRef(exec: *Execution): bool {
        return exec.objects.arcs.data[_.object_id.index].refDec(*exec.threads);
    }

    pub fn strongCount(exec: Execution): usize {
        return exec.objects.arcs.data[_.object_id.index].strongCount();
    }
}

/// Mock `Barrier` synchronizing `n` threads at a rendezvous point.
pub struct Barrier {
    pub threshold: usize;
    pub arrived: usize;
    pub generation: usize;

    pub static fn new(n: usize): Barrier {
        return Barrier {
            threshold: n,
            arrived: 0,
            generation: 0,
        };
    }

    /// Registers a thread arriving at the barrier. Returns true for the leader thread that completes the barrier.
    pub fn wait(*_, exec: *Execution): bool {
        * = exec.threads.stepActive();
        _.arrived += 1;
        if (_.arrived >= _.threshold) {
            _.arrived = 0;
            _.generation += 1;
            return true;
        }
        return false;
    }
}

/// Mock MPSC channel sender backed by `RtChannel`.
pub struct ChannelSender {
    pub object_id: ObjectId;

    pub fn sendValue(exec: *Execution, value: i64): bool {
        return exec.objects.channels.data[_.object_id.index].sendMsg(*exec.threads, value);
    }

    pub fn close(exec: *Execution) {
        exec.objects.channels.data[_.object_id.index].close();
    }
}

/// Mock MPSC channel receiver backed by `RtChannel`.
pub struct ChannelReceiver {
    pub object_id: ObjectId;

    pub fn tryRecv(exec: *Execution): i64? {
        return exec.objects.channels.data[_.object_id.index].tryRecv(*exec.threads);
    }

    pub fn len(exec: Execution): usize {
        return exec.objects.channels.data[_.object_id.index].len();
    }
}

/// Pair of `(ChannelSender, ChannelReceiver)` created by `mpscChannel`.
pub struct ChannelPair {
    pub sender: ChannelSender;
    pub receiver: ChannelReceiver;
}

/// Creates a new loom-tracked MPSC channel pair.
pub fn mpscChannel(exec: *Execution): ChannelPair {
    let oid = exec.objects.createChannel();
    return ChannelPair {
        sender: ChannelSender { object_id: oid },
        receiver: ChannelReceiver { object_id: oid },
    };
}
