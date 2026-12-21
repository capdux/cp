// Shared ownership and synchronized mutation primitives mirroring `crates.io/gix-features@0.50.0/src/threading.rs`.
// Provides `OnceCell<T>`, `OwnShared<T>`, `MutableOnDemand<T>`, `Mutable<T>`, and guard helpers.

const std = @import("std");

/// A cell which can be initialized at most once (mirrors `gix_features::threading::OnceCell`).
pub struct OnceCell<T> {
    value: T?,

    pub static fn new(): OnceCell<T> {
        return OnceCell<T> { value: null };
    }

    pub fn get(): T? {
        return _.value;
    }

    pub fn isInitialized(): bool {
        return _.value != null;
    }

    /// Sets the value if empty. Returns `true` if set, `false` if already initialized.
    pub fn set(*_, val: T): bool {
        if (_.value != null) return false;
        _.value = val;
        return true;
    }

    /// Returns the stored value, initializing it with `fallback` if not yet set.
    pub fn getOrInit(*_, fallback: T): T {
        if (v := _.value) return v;
        _.value = fallback;
        return fallback;
    }

    /// Takes the value out of the cell, leaving it uninitialized.
    pub fn take(*_): T? {
        const out = _.value;
        _.value = null;
        return out;
    }
}

/// Reference-counted shared ownership handle (mirrors `OwnShared<T>` = `Arc<T>` / `Rc<T>`).
pub struct OwnShared<T> {
    alloc: std.mem.Allocator,
    val_ptr: *T,
    rc_ptr: *usize,

    pub static fn new(alloc: std.mem.Allocator, value: T): !OwnShared<T> {
        let vp = try unsafe { alloc.create(T) };
        errdefer { unsafe { alloc.destroy(vp); } }
        let rp = try unsafe { alloc.create(usize) };
        vp.* = value;
        rp.* = 1;
        return OwnShared<T> { alloc: alloc, val_ptr: vp, rc_ptr: rp };
    }

    pub fn clone(*_): OwnShared<T> {
        _.rc_ptr.* += 1;
        return OwnShared<T> { alloc: _.alloc, val_ptr: _.val_ptr, rc_ptr: _.rc_ptr };
    }

    pub fn strongCount(): usize {
        return _.rc_ptr.*;
    }

    pub fn get(): *const T {
        return _.val_ptr;
    }

    /// Copy-on-write mutable access (`Arc::make_mut` semantics): if uniquely owned returns `&mut value`,
    /// otherwise clones into a fresh allocation and decrements the old refcount.
    pub fn makeMut(*_): !*T {
        if (_.rc_ptr.* == 1) {
            return _.val_ptr;
        }
        let vp = try unsafe { _.alloc.create(T) };
        errdefer { unsafe { _.alloc.destroy(vp); } }
        let rp = try unsafe { _.alloc.create(usize) };
        vp.* = _.val_ptr.*;
        rp.* = 1;
        _.rc_ptr.* -= 1;
        _.val_ptr = vp;
        _.rc_ptr = rp;
        return _.val_ptr;
    }

    pub fn deinit(*_) {
        if (_.rc_ptr.* <= 1) {
            unsafe { _.alloc.destroy(_.val_ptr); }
            unsafe { _.alloc.destroy(_.rc_ptr); }
        } else {
            _.rc_ptr.* -= 1;
        }
    }
}

/// Read-write synchronization wrapper (mirrors `MutableOnDemand<T>` = `RwLock<T>` / `RefCell<T>`).
pub struct MutableOnDemand<T> {
    value: T,
    readers: usize,
    writing: bool,

    pub static fn new(value: T): MutableOnDemand<T> {
        return MutableOnDemand<T> { value: value, readers: 0, writing: false };
    }

    pub fn getRef(*_): *const T {
        std.debug.assert(!_.writing);
        _.readers += 1;
        return &_.value;
    }

    pub fn releaseRef(*_) {
        if (_.readers > 0) _.readers -= 1;
    }

    pub fn getMut(*_): *T {
        std.debug.assert(!_.writing and _.readers == 0);
        _.writing = true;
        return &_.value;
    }

    pub fn releaseMut(*_) {
        _.writing = false;
    }

    pub fn downgradeMutToRef(*_): *const T {
        _.writing = false;
        _.readers += 1;
        return &_.value;
    }

    pub fn intoInner(): T {
        return _.value;
    }
}

/// Exclusive mutable synchronization wrapper (mirrors `Mutable<T>` = `Mutex<T>` / `RefCell<T>`).
pub struct Mutable<T> {
    value: T,
    locked: bool,

    pub static fn new(value: T): Mutable<T> {
        return Mutable<T> { value: value, locked: false };
    }

    pub fn lock(*_): *T {
        std.debug.assert(!_.locked);
        _.locked = true;
        return &_.value;
    }

    pub fn unlock(*_) {
        _.locked = false;
    }

    pub fn isLocked(): bool {
        return _.locked;
    }

    pub fn intoInner(): T {
        return _.value;
    }
}

/// Free-function helpers matching `gix_features::threading::{get_ref, get_mut, lock, make_mut}`.
pub fn getRef<T>(v: *MutableOnDemand<T>): *const T {
    return v.getRef();
}

pub fn getMut<T>(v: *MutableOnDemand<T>): *T {
    return v.getMut();
}

pub fn lock<T>(v: *Mutable<T>): *T {
    return v.lock();
}

pub fn makeMut<T>(v: *OwnShared<T>): !*T {
    return try v.makeMut();
}
