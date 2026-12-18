// packages/loom/src/sync_atomic_signed.cp — Signed integer atomics (AtomicIsize, AtomicI8, AtomicI16, AtomicI32)
// Ported 1:1 from crates.io/loom@0.7.3 (src/sync/atomic/int.rs)

import { Location } from "./rt_vv.cp";
import { Ordering, CasResult } from "./rt_atomic.cp";
import { Execution, ObjectId } from "./rt_execution.cp";

/// Mock `AtomicIsize` backed by loom's C11 memory model history.
pub struct AtomicIsize {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: isize): AtomicIsize {
        let bits: u64 = @bitCast(initial as i64);
        return AtomicIsize {
            object_id: exec.objects.createAtomic(bits),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): isize {
        let raw = exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
        let signed: i64 = @bitCast(raw);
        return signed as isize;
    }

    pub fn store(exec: *Execution, val: isize, order: Ordering) {
        let bits: u64 = @bitCast(val as i64);
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, bits, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: isize, order: Ordering): isize {
        let bits: u64 = @bitCast(val as i64);
        let prev = exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, bits, order, Location.unknown());
        let signed: i64 = @bitCast(prev);
        return signed as isize;
    }

    pub fn compareExchange(exec: *Execution, current: isize, new_val: isize, success: Ordering, failure: Ordering): CasResult {
        let c: u64 = @bitCast(current as i64);
        let n: u64 = @bitCast(new_val as i64);
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, c, n, success, failure, Location.unknown());
    }

    pub fn compareExchangeWeak(exec: *Execution, current: isize, new_val: isize, success: Ordering, failure: Ordering): CasResult {
        let c: u64 = @bitCast(current as i64);
        let n: u64 = @bitCast(new_val as i64);
        return exec.objects.atomics.data[_.object_id.index].compareExchangeWeak(*exec.threads, *exec.path, c, n, success, failure, Location.unknown());
    }

    pub fn fetchAdd(exec: *Execution, delta: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev +% delta, order);
        return prev;
    }

    pub fn fetchSub(exec: *Execution, delta: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev -% delta, order);
        return prev;
    }

    pub fn fetchAnd(exec: *Execution, mask: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev & mask, order);
        return prev;
    }

    pub fn fetchOr(exec: *Execution, mask: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev | mask, order);
        return prev;
    }

    pub fn fetchXor(exec: *Execution, mask: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev ^ mask, order);
        return prev;
    }

    pub fn fetchMax(exec: *Execution, val: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        let next = prev;
        if (val > next) { next = val; }
        * = _.swap(exec, next, order);
        return prev;
    }

    pub fn fetchMin(exec: *Execution, val: isize, order: Ordering): isize {
        let prev = _.unsyncLoad(exec.*);
        let next = prev;
        if (val < next) { next = val; }
        * = _.swap(exec, next, order);
        return prev;
    }

    pub fn unsyncLoad(exec: Execution): isize {
        let raw = exec.objects.atomics.data[_.object_id.index].latestValue();
        let signed: i64 = @bitCast(raw);
        return signed as isize;
    }
}

/// Mock `AtomicI32` backed by loom's C11 memory model history.
pub struct AtomicI32 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: i32): AtomicI32 {
        let bits: u64 = @bitCast(initial as i64);
        return AtomicI32 {
            object_id: exec.objects.createAtomic(bits),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): i32 {
        let raw = exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
        let signed: i64 = @bitCast(raw);
        return signed as i32;
    }

    pub fn store(exec: *Execution, val: i32, order: Ordering) {
        let bits: u64 = @bitCast(val as i64);
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, bits, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: i32, order: Ordering): i32 {
        let bits: u64 = @bitCast(val as i64);
        let prev = exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, bits, order, Location.unknown());
        let signed: i64 = @bitCast(prev);
        return signed as i32;
    }

    pub fn compareExchange(exec: *Execution, current: i32, new_val: i32, success: Ordering, failure: Ordering): CasResult {
        let c: u64 = @bitCast(current as i64);
        let n: u64 = @bitCast(new_val as i64);
        return exec.objects.atomics.data[_.object_id.index].compareExchange(*exec.threads, c, n, success, failure, Location.unknown());
    }

    pub fn compareExchangeWeak(exec: *Execution, current: i32, new_val: i32, success: Ordering, failure: Ordering): CasResult {
        let c: u64 = @bitCast(current as i64);
        let n: u64 = @bitCast(new_val as i64);
        return exec.objects.atomics.data[_.object_id.index].compareExchangeWeak(*exec.threads, *exec.path, c, n, success, failure, Location.unknown());
    }

    pub fn fetchAdd(exec: *Execution, delta: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev +% delta, order);
        return prev;
    }

    pub fn fetchSub(exec: *Execution, delta: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev -% delta, order);
        return prev;
    }

    pub fn fetchAnd(exec: *Execution, mask: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev & mask, order);
        return prev;
    }

    pub fn fetchOr(exec: *Execution, mask: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev | mask, order);
        return prev;
    }

    pub fn fetchXor(exec: *Execution, mask: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev ^ mask, order);
        return prev;
    }

    pub fn fetchMax(exec: *Execution, val: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        let next = prev;
        if (val > next) { next = val; }
        * = _.swap(exec, next, order);
        return prev;
    }

    pub fn fetchMin(exec: *Execution, val: i32, order: Ordering): i32 {
        let prev = _.unsyncLoad(exec.*);
        let next = prev;
        if (val < next) { next = val; }
        * = _.swap(exec, next, order);
        return prev;
    }

    pub fn unsyncLoad(exec: Execution): i32 {
        let raw = exec.objects.atomics.data[_.object_id.index].latestValue();
        let signed: i64 = @bitCast(raw);
        return signed as i32;
    }
}

/// Mock `AtomicI16` backed by loom's C11 memory model history.
pub struct AtomicI16 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: i16): AtomicI16 {
        let bits: u64 = @bitCast(initial as i64);
        return AtomicI16 {
            object_id: exec.objects.createAtomic(bits),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): i16 {
        let raw = exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
        let signed: i64 = @bitCast(raw);
        return signed as i16;
    }

    pub fn store(exec: *Execution, val: i16, order: Ordering) {
        let bits: u64 = @bitCast(val as i64);
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, bits, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: i16, order: Ordering): i16 {
        let bits: u64 = @bitCast(val as i64);
        let prev = exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, bits, order, Location.unknown());
        let signed: i64 = @bitCast(prev);
        return signed as i16;
    }

    pub fn fetchAdd(exec: *Execution, delta: i16, order: Ordering): i16 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev +% delta, order);
        return prev;
    }

    pub fn fetchSub(exec: *Execution, delta: i16, order: Ordering): i16 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev -% delta, order);
        return prev;
    }

    pub fn fetchAnd(exec: *Execution, mask: i16, order: Ordering): i16 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev & mask, order);
        return prev;
    }

    pub fn fetchOr(exec: *Execution, mask: i16, order: Ordering): i16 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev | mask, order);
        return prev;
    }

    pub fn fetchXor(exec: *Execution, mask: i16, order: Ordering): i16 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev ^ mask, order);
        return prev;
    }

    pub fn unsyncLoad(exec: Execution): i16 {
        let raw = exec.objects.atomics.data[_.object_id.index].latestValue();
        let signed: i64 = @bitCast(raw);
        return signed as i16;
    }
}

/// Mock `AtomicI8` backed by loom's C11 memory model history.
pub struct AtomicI8 {
    pub object_id: ObjectId;

    pub static fn new(exec: *Execution, initial: i8): AtomicI8 {
        let bits: u64 = @bitCast(initial as i64);
        return AtomicI8 {
            object_id: exec.objects.createAtomic(bits),
        };
    }

    pub fn load(exec: *Execution, order: Ordering): i8 {
        let raw = exec.objects.atomics.data[_.object_id.index].load(*exec.threads, *exec.path, order, Location.unknown());
        let signed: i64 = @bitCast(raw);
        return signed as i8;
    }

    pub fn store(exec: *Execution, val: i8, order: Ordering) {
        let bits: u64 = @bitCast(val as i64);
        exec.objects.atomics.data[_.object_id.index].store(*exec.threads, bits, order, Location.unknown());
    }

    pub fn swap(exec: *Execution, val: i8, order: Ordering): i8 {
        let bits: u64 = @bitCast(val as i64);
        let prev = exec.objects.atomics.data[_.object_id.index].swap(*exec.threads, bits, order, Location.unknown());
        let signed: i64 = @bitCast(prev);
        return signed as i8;
    }

    pub fn fetchAdd(exec: *Execution, delta: i8, order: Ordering): i8 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev +% delta, order);
        return prev;
    }

    pub fn fetchSub(exec: *Execution, delta: i8, order: Ordering): i8 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev -% delta, order);
        return prev;
    }

    pub fn fetchAnd(exec: *Execution, mask: i8, order: Ordering): i8 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev & mask, order);
        return prev;
    }

    pub fn fetchOr(exec: *Execution, mask: i8, order: Ordering): i8 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev | mask, order);
        return prev;
    }

    pub fn fetchXor(exec: *Execution, mask: i8, order: Ordering): i8 {
        let prev = _.unsyncLoad(exec.*);
        * = _.swap(exec, prev ^ mask, order);
        return prev;
    }

    pub fn unsyncLoad(exec: Execution): i8 {
        let raw = exec.objects.atomics.data[_.object_id.index].latestValue();
        let signed: i64 = @bitCast(raw);
        return signed as i8;
    }
}
