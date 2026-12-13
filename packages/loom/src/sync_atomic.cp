// packages/loom/src/sync_atomic.cp — Public loom::sync::atomic typed wrappers
// Ported 1:1 from crates.io/loom@0.7.3 (src/sync/atomic/{atomic,bool,int,ptr,mod}.rs)

import { Location } from "./rt_vv.cp";
import { Ordering, CasResult } from "./rt_atomic.cp";
import { Execution, ObjectId } from "./rt_execution.cp";

/// Hint to the loom scheduler that the current thread is spinning in a loop.
pub fn spinLoopHint(exec: *Execution) {
    exec.threads.yieldActive();
    * = exec.schedule();
}

/// Executes an atomic memory fence with the specified `Ordering`.
pub fn fence(exec: *Execution, order: Ordering) {
    exec.fence(order);
}

/// Mock `AtomicBool` backed by loom's C11 memory model history.
pub struct AtomicBool {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: bool): AtomicBool {
        let v: u64 = 0;
        if (initial) { v = 1; }
        return AtomicBool {
            object_id: exec.objects.createAtomic(v),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): bool {
        let raw = exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
        return raw != 0;
    }

    pub fn store(exec: *Execution, val: bool, order: Ordering) {
        let v: u64 = 0;
        if (val) { v = 1; }
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, v, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: bool, order: Ordering): bool {
        let v: u64 = 0;
        if (val) { v = 1; }
        let prev = exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, v, order, Location.unknown());
        return prev != 0;
    }

    pub fn compareExchange(exec: *Execution, current: bool, new_val: bool, success: Ordering, failure: Ordering): CasResult {
        let c: u64 = 0;
        if (current) { c = 1; }
        let n: u64 = 0;
        if (new_val) { n = 1; }
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, c, n, success, failure, Location.unknown());
    }

    pub fn compareExchangeWeak(exec: *Execution, current: bool, new_val: bool, success: Ordering, failure: Ordering): CasResult {
        let c: u64 = 0;
        if (current) { c = 1; }
        let n: u64 = 0;
        if (new_val) { n = 1; }
        return exec.objects.atomics.data[_.object_id.index].compareExchangeWeak(*exec.threads, *exec.path, c, n, success, failure, Location.unknown());
    }

    pub fn fetchAnd(exec: *Execution, val: bool, order: Ordering): bool {
        let v: u64 = 0;
        if (val) { v = 1; }
        let prev = exec.objects.atomics.data[_.object_id.index].fetchAnd(*exec.threads, v, order, Location.unknown());
        return prev != 0;
    }

    pub fn fetchOr(exec: *Execution, val: bool, order: Ordering): bool {
        let v: u64 = 0;
        if (val) { v = 1; }
        let prev = exec.objects.atomics.data[_.object_id.index].fetchOr(*exec.threads, v, order, Location.unknown());
        return prev != 0;
    }

    pub fn fetchXor(exec: *Execution, val: bool, order: Ordering): bool {
        let v: u64 = 0;
        if (val) { v = 1; }
        let prev = exec.objects.atomics.data[_.object_id.index].fetchXor(*exec.threads, v, order, Location.unknown());
        return prev != 0;
    }

    pub fn unsyncLoad(exec: Execution): bool {
        return exec.objects.atomics.data[_.object_id.index].latestValue() != 0;
    }
}

/// Mock `AtomicUsize` backed by loom's C11 memory model history.
pub struct AtomicUsize {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: usize): AtomicUsize {
        return AtomicUsize {
            object_id: exec.objects.createAtomic(initial as u64),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown()) as usize;
    }

    pub fn store(exec: *Execution, val: usize, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, val as u64, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, val as u64, order, Location.unknown()) as usize;
    }

    pub fn compareExchange(exec: *Execution, current: usize, new_val: usize, success: Ordering, failure: Ordering): CasResult {
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, current as u64, new_val as u64, success, failure, Location.unknown());
    }

    pub fn compareExchangeWeak(exec: *Execution, current: usize, new_val: usize, success: Ordering, failure: Ordering): CasResult {
        return exec.objects.atomics.data[_.object_id.index].compareExchangeWeak(*exec.threads, *exec.path, current as u64, new_val as u64, success, failure, Location.unknown());
    }

    pub fn fetchAdd(exec: *Execution, delta: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchAdd(*exec.threads, delta as u64, order, Location.unknown()) as usize;
    }

    pub fn fetchSub(exec: *Execution, delta: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchSub(*exec.threads, delta as u64, order, Location.unknown()) as usize;
    }

    pub fn fetchAnd(exec: *Execution, mask: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchAnd(*exec.threads, mask as u64, order, Location.unknown()) as usize;
    }

    pub fn fetchOr(exec: *Execution, mask: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchOr(*exec.threads, mask as u64, order, Location.unknown()) as usize;
    }

    pub fn fetchXor(exec: *Execution, mask: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchXor(*exec.threads, mask as u64, order, Location.unknown()) as usize;
    }

    pub fn fetchMax(exec: *Execution, val: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchMax(*exec.threads, val as u64, order, Location.unknown()) as usize;
    }

    pub fn fetchMin(exec: *Execution, val: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].fetchMin(*exec.threads, val as u64, order, Location.unknown()) as usize;
    }

    pub fn unsyncLoad(exec: Execution): usize {
        return exec.objects.atomics.data[_.object_id.index].latestValue() as usize;
    }
}

/// Mock `AtomicU32` backed by loom's C11 memory model history.
pub struct AtomicU32 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: u32): AtomicU32 {
        return AtomicU32 {
            object_id: exec.objects.createAtomic(initial as u64),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): u32 {
        return (exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown()) & 0xFFFFFFFF) as u32;
    }

    pub fn store(exec: *Execution, val: u32, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, val as u64, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: u32, order: Ordering): u32 {
        return (exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, val as u64, order, Location.unknown()) & 0xFFFFFFFF) as u32;
    }

    pub fn compareExchange(exec: *Execution, current: u32, new_val: u32, success: Ordering, failure: Ordering): CasResult {
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, current as u64, new_val as u64, success, failure, Location.unknown());
    }

    pub fn fetchAdd(exec: *Execution, delta: u32, order: Ordering): u32 {
        let prev = exec.objects.atomics.data[_.object_id.index].latestValue() as u32;
        * = _.swap(exec, prev +% delta, order);
        return prev;
    }

    pub fn fetchSub(exec: *Execution, delta: u32, order: Ordering): u32 {
        let prev = exec.objects.atomics.data[_.object_id.index].latestValue() as u32;
        * = _.swap(exec, prev -% delta, order);
        return prev;
    }

    pub fn fetchAnd(exec: *Execution, mask: u32, order: Ordering): u32 {
        return (exec.objects.atomics.data[_.object_id.index].fetchAnd(*exec.threads, mask as u64, order, Location.unknown()) & 0xFFFFFFFF) as u32;
    }

    pub fn fetchOr(exec: *Execution, mask: u32, order: Ordering): u32 {
        return (exec.objects.atomics.data[_.object_id.index].fetchOr(*exec.threads, mask as u64, order, Location.unknown()) & 0xFFFFFFFF) as u32;
    }

    pub fn fetchXor(exec: *Execution, mask: u32, order: Ordering): u32 {
        return (exec.objects.atomics.data[_.object_id.index].fetchXor(*exec.threads, mask as u64, order, Location.unknown()) & 0xFFFFFFFF) as u32;
    }
}

/// Mock `AtomicU64` backed by loom's C11 memory model history.
pub struct AtomicU64 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: u64): AtomicU64 {
        return AtomicU64 {
            object_id: exec.objects.createAtomic(initial),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
    }

    pub fn store(exec: *Execution, val: u64, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, val, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: u64, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, val, order, Location.unknown());
    }

    pub fn compareExchange(exec: *Execution, current: u64, new_val: u64, success: Ordering, failure: Ordering): CasResult {
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, current, new_val, success, failure, Location.unknown());
    }

    pub fn fetchAdd(exec: *Execution, delta: u64, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].fetchAdd(*exec.threads, delta, order, Location.unknown());
    }

    pub fn fetchSub(exec: *Execution, delta: u64, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].fetchSub(*exec.threads, delta, order, Location.unknown());
    }

    pub fn fetchAnd(exec: *Execution, mask: u64, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].fetchAnd(*exec.threads, mask, order, Location.unknown());
    }

    pub fn fetchOr(exec: *Execution, mask: u64, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].fetchOr(*exec.threads, mask, order, Location.unknown());
    }

    pub fn fetchXor(exec: *Execution, mask: u64, order: Ordering): u64 {
        return exec.objects.atomics.data[_.object_id.index].fetchXor(*exec.threads, mask, order, Location.unknown());
    }
}

/// Mock `AtomicU8` backed by loom's C11 memory model history.
pub struct AtomicU8 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: u8): AtomicU8 {
        return AtomicU8 { object_id: exec.objects.createAtomic(initial as u64) };
    }

    pub fn load(exec: *Execution, order: Ordering): u8 {
        return (exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown()) & 0xFF) as u8;
    }

    pub fn store(exec: *Execution, val: u8, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, val as u64, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: u8, order: Ordering): u8 {
        return (exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, val as u64, order, Location.unknown()) & 0xFF) as u8;
    }

    pub fn fetchAdd(exec: *Execution, delta: u8, order: Ordering): u8 {
        let prev = (exec.objects.atomics.data[_.object_id.index].latestValue() & 0xFF) as u8;
        * = _.swap(exec, prev +% delta, order);
        return prev;
    }
}

/// Mock `AtomicU16` backed by loom's C11 memory model history.
pub struct AtomicU16 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: u16): AtomicU16 {
        return AtomicU16 { object_id: exec.objects.createAtomic(initial as u64) };
    }

    pub fn load(exec: *Execution, order: Ordering): u16 {
        return (exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown()) & 0xFFFF) as u16;
    }

    pub fn store(exec: *Execution, val: u16, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, val as u64, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: u16, order: Ordering): u16 {
        return (exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, val as u64, order, Location.unknown()) & 0xFFFF) as u16;
    }
}

/// Mock `AtomicI64` backed by loom's C11 memory model history.
pub struct AtomicI64 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: i64): AtomicI64 {
        return AtomicI64 { object_id: exec.objects.createAtomic(@bitCast(initial)) };
    }

    pub fn load(exec: *Execution, order: Ordering): i64 {
        let raw = exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
        return @bitCast(raw);
    }

    pub fn store(exec: *Execution, val: i64, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, @bitCast(val), order, Location.unknown());
    }

    pub fn fetchAdd(exec: *Execution, delta: i64, order: Ordering): i64 {
        let prev = _.load(exec, Ordering.Relaxed);
        _.store(exec, prev +% delta, order);
        return prev;
    }
}

/// Mock `AtomicPtr` storing raw pointer addresses as `usize` under loom's C11 model.
pub struct AtomicPtr {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial_addr: usize): AtomicPtr {
        return AtomicPtr { object_id: exec.objects.createAtomic(initial_addr as u64) };
    }

    pub fn load(exec: *Execution, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown()) as usize;
    }

    pub fn store(exec: *Execution, addr: usize, order: Ordering) {
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, addr as u64, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, addr: usize, order: Ordering): usize {
        return exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, addr as u64, order, Location.unknown()) as usize;
    }

    pub fn compareExchange(exec: *Execution, current: usize, new_addr: usize, success: Ordering, failure: Ordering): CasResult {
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, current as u64, new_addr as u64, success, failure, Location.unknown());
    }
}
