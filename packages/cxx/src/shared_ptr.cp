// packages/cxx/src/shared_ptr.cp — Binding to C++ std::shared_ptr<T> and std::weak_ptr<T>
// Ported 1:1 from crates.io/cxx@1.0.206 (src/shared_ptr.rs & src/weak_ptr.rs)

import { CpVec } from "cap:collections";

/// Control block entry storing strong and weak reference counts for a `SharedPtr` / `WeakPtr` arena.
pub struct ControlBlock<T> {
    pub value: T?;
    pub strong_count: usize;
    pub weak_count: usize;
    pub alive: bool;

    pub static fn create(val: T): ControlBlock<T> {
        return ControlBlock<T> {
            value: val,
            strong_count: 1,
            weak_count: 0,
            alive: true,
        };
    }

    pub fn isExpired(): bool {
        return !_.alive || _.strong_count == 0;
    }
}

/// Reference-counted control-block arena backing `SharedPtr<T>` and `WeakPtr<T>` handles.
/// Provides deterministic strong/weak reference counting without raw pointer UB.
pub struct SharedPtrArena<T> {
    pub blocks: CpVec<ControlBlock<T> >;
    pub total_created: usize;
    pub total_destroyed: usize;

    pub static fn new(): SharedPtrArena<T> {
        return SharedPtrArena<T> {
            blocks: CpVec<ControlBlock<T> >.new(),
            total_created: 0,
            total_destroyed: 0,
        };
    }

    pub fn deinit(*_) {
        _.blocks.deinit();
    }

    /// Allocates a new `SharedPtr<T>` owning `value` with `strong_count = 1, weak_count = 0`.
    pub fn makeShared(*_, value: T): SharedPtr<T> {
        const handle_id = _.blocks.len + 1;
        _.blocks.push(ControlBlock<T>.create(value));
        _.total_created += 1;
        return SharedPtr<T> { block_id: handle_id };
    }

    /// Clones a `SharedPtr<T>`, incrementing its strong reference count.
    pub fn cloneShared(*_, ptr: SharedPtr<T>): SharedPtr<T> {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return SharedPtr<T>.nullPtr();
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            if (blk.alive && blk.strong_count > 0) {
                blk.strong_count += 1;
                return SharedPtr<T> { block_id: ptr.block_id };
            }
        }
        return SharedPtr<T>.nullPtr();
    }

    /// Releases a `SharedPtr<T>` handle, decrementing `strong_count` and destroying the value at 0.
    pub fn dropShared(*_, ptr: *SharedPtr<T>) {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            ptr.block_id = 0;
            return;
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            if (blk.strong_count > 0) {
                blk.strong_count -= 1;
                if (blk.strong_count == 0 && blk.alive) {
                    blk.alive = false;
                    blk.value = null;
                    _.total_destroyed += 1;
                }
            }
        }
        ptr.block_id = 0;
    }

    /// Downgrades a `SharedPtr<T>` to a `WeakPtr<T>` (mirrors `SharedPtr::downgrade`).
    pub fn downgrade(*_, ptr: SharedPtr<T>): WeakPtr<T> {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return WeakPtr<T>.nullPtr();
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            if (blk.alive && blk.strong_count > 0) {
                blk.weak_count += 1;
                return WeakPtr<T> { block_id: ptr.block_id };
            }
        }
        return WeakPtr<T>.nullPtr();
    }

    /// Clones a `WeakPtr<T>`, incrementing its weak reference count.
    pub fn cloneWeak(*_, ptr: WeakPtr<T>): WeakPtr<T> {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return WeakPtr<T>.nullPtr();
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            blk.weak_count += 1;
            return WeakPtr<T> { block_id: ptr.block_id };
        }
        return WeakPtr<T>.nullPtr();
    }

    /// Releases a `WeakPtr<T>` handle, decrementing `weak_count`.
    pub fn dropWeak(*_, ptr: *WeakPtr<T>) {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            ptr.block_id = 0;
            return;
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            if (blk.weak_count > 0) {
                blk.weak_count -= 1;
            }
        }
        ptr.block_id = 0;
    }

    /// Attempts to upgrade a `WeakPtr<T>` into a `SharedPtr<T>` (mirrors `WeakPtr::upgrade`).
    /// Returns a null `SharedPtr<T>` if the target has already expired.
    pub fn upgrade(*_, ptr: WeakPtr<T>): SharedPtr<T> {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return SharedPtr<T>.nullPtr();
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            if (blk.alive && blk.strong_count > 0) {
                blk.strong_count += 1;
                return SharedPtr<T> { block_id: ptr.block_id };
            }
        }
        return SharedPtr<T>.nullPtr();
    }

    /// Returns the value held by `ptr`, or `null` if null/expired (`SharedPtr::as_ref`).
    pub fn get(ptr: SharedPtr<T>): T? {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return null;
        }
        if (blk := _.blocks.get(ptr.block_id - 1)) {
            if (blk.alive) {
                return blk.value;
            }
        }
        return null;
    }

    /// Updates the stored value in-place if `ptr` is valid and alive.
    pub fn set(*_, ptr: SharedPtr<T>, value: T): bool {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return false;
        }
        if (blk := _.blocks.getMut(ptr.block_id - 1)) {
            if (blk.alive) {
                blk.value = value;
                return true;
            }
        }
        return false;
    }

    /// Returns the current strong reference count for `ptr` (`std::shared_ptr::use_count`).
    pub fn strongCount(ptr: SharedPtr<T>): usize {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return 0;
        }
        if (blk := _.blocks.get(ptr.block_id - 1)) {
            return blk.strong_count;
        }
        return 0;
    }

    /// Returns the current weak reference count for `ptr`.
    pub fn weakCount(ptr: SharedPtr<T>): usize {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return 0;
        }
        if (blk := _.blocks.get(ptr.block_id - 1)) {
            return blk.weak_count;
        }
        return 0;
    }

    /// Returns true if the `WeakPtr<T>` has expired (`std::weak_ptr::expired`).
    pub fn isWeakExpired(ptr: WeakPtr<T>): bool {
        if (ptr.block_id == 0 || ptr.block_id > _.blocks.len) {
            return true;
        }
        if (blk := _.blocks.get(ptr.block_id - 1)) {
            return blk.isExpired();
        }
        return true;
    }

    /// Returns true if two `SharedPtr<T>` handles refer to the same control block.
    pub fn ptrEq(a: SharedPtr<T>, b: SharedPtr<T>): bool {
        return a.block_id == b.block_id;
    }

    /// Returns the number of currently live objects in this arena.
    pub fn liveObjects(): usize {
        if (_.total_created <= _.total_destroyed) {
            return 0;
        }
        return _.total_created - _.total_destroyed;
    }
}

/// Binding to C++ `std::shared_ptr<T>` (mirrors `cxx::SharedPtr<T>`).
pub struct SharedPtr<T> {
    pub block_id: usize;

    pub static fn nullPtr(): SharedPtr<T> {
        return SharedPtr<T> { block_id: 0 };
    }

    pub fn isNull(): bool {
        return _.block_id == 0;
    }

    pub fn isNonNull(): bool {
        return _.block_id != 0;
    }

    pub fn id(): usize {
        return _.block_id;
    }
}

/// Binding to C++ `std::weak_ptr<T>` (mirrors `cxx::WeakPtr<T>`).
pub struct WeakPtr<T> {
    pub block_id: usize;

    pub static fn nullPtr(): WeakPtr<T> {
        return WeakPtr<T> { block_id: 0 };
    }

    pub fn isNull(): bool {
        return _.block_id == 0;
    }

    pub fn id(): usize {
        return _.block_id;
    }
}
