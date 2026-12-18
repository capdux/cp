// packages/cxx/src/unique_ptr.cp — Binding to C++ std::unique_ptr<T>
// Ported 1:1 from crates.io/cxx@1.0.206 (src/unique_ptr.rs & src/memory.rs)

import { CpVec } from "cap:collections";

/// Global monotonic allocation ID counter for `UniquePtr` ownership tracking.
let g_unique_ptr_next_id: u64 = 1;

/// Allocation & destruction diagnostics for `UniquePtr<T>`.
pub struct UniquePtrStats {
    pub allocations: u64;
    pub releases: u64;
    pub resets: u64;
}

let g_unique_stats: UniquePtrStats = UniquePtrStats {
    allocations: 0,
    releases: 0,
    resets: 0,
};

/// Returns global `UniquePtr` lifecycle statistics.
pub fn uniquePtrStats(): UniquePtrStats {
    return g_unique_stats;
}

/// Binding to C++ `std::unique_ptr<T>` (mirrors `cxx::UniquePtr<T>`).
///
/// Enforces single-owner semantics: moving or `take()` / `release()` leaves the source
/// pointer null (`isNull() == true`), matching C++ `std::unique_ptr` semantics.
pub struct UniquePtr<T> {
    pub slot: T?;
    pub alloc_id: u64;

    /// Constructs a null `UniquePtr<T>` (mirrors `UniquePtr::null()`).
    pub static fn nullPtr(): UniquePtr<T> {
        return UniquePtr<T> {
            slot: null,
            alloc_id: 0,
        };
    }

    /// Allocates and wraps `value` inside a new non-null `UniquePtr<T>` (mirrors `UniquePtr::new`).
    pub static fn new(value: T): UniquePtr<T> {
        const next_id = g_unique_ptr_next_id;
        g_unique_ptr_next_id += 1;
        g_unique_stats.allocations += 1;
        return UniquePtr<T> {
            slot: value,
            alloc_id: next_id,
        };
    }

    /// Returns true if the `UniquePtr` does not currently own a value (`ptr == nullptr`).
    pub fn isNull(): bool {
        return _.slot == null;
    }

    /// Returns true if the `UniquePtr` owns a value (`bool(ptr)` in C++).
    pub fn isNonNull(): bool {
        return _.slot != null;
    }

    /// Returns the unique allocation identifier (0 if null).
    pub fn id(): u64 {
        return _.alloc_id;
    }

    /// Returns a copy of the owned value if non-null (mirrors `UniquePtr::as_ref`).
    pub fn asRef(): T? {
        return _.slot;
    }

    /// Replaces the owned value in-place if non-null, returning `true` on success.
    pub fn setValue(*_, value: T): bool {
        if (_.slot == null) {
            return false;
        }
        _.slot = value;
        return true;
    }

    /// Resets the pointer to null, dropping any previously owned value (`std::unique_ptr::reset()`).
    pub fn reset(*_) {
        if (_.slot != null) {
            g_unique_stats.resets += 1;
        }
        _.slot = null;
        _.alloc_id = 0;
    }

    /// Replaces the owned value with `new_value` (`std::unique_ptr::reset(ptr)`).
    pub fn resetWith(*_, new_value: T) {
        if (_.slot != null) {
            g_unique_stats.resets += 1;
        }
        const next_id = g_unique_ptr_next_id;
        g_unique_ptr_next_id += 1;
        g_unique_stats.allocations += 1;
        _.slot = new_value;
        _.alloc_id = next_id;
    }

    /// Releases ownership and returns the inner value, leaving `UniquePtr` null (`std::unique_ptr::release()`).
    pub fn release(*_): T? {
        const val = _.slot;
        if (val != null) {
            g_unique_stats.releases += 1;
        }
        _.slot = null;
        _.alloc_id = 0;
        return val;
    }

    /// Alias for `release()` returning the inner value and leaving this pointer null.
    pub fn take(*_): T? {
        return _.release();
    }

    /// Transfers ownership from `other` into this `UniquePtr`, leaving `other` null.
    pub fn moveFrom(*_, other: *UniquePtr<T>) {
        if (_.slot != null) {
            g_unique_stats.resets += 1;
        }
        _.slot = other.slot;
        _.alloc_id = other.alloc_id;
        other.slot = null;
        other.alloc_id = 0;
    }

    /// Swaps ownership between two `UniquePtr<T>` instances (`std::unique_ptr::swap`).
    pub fn swapWith(*_, other: *UniquePtr<T>) {
        const tmp_slot = _.slot;
        const tmp_id = _.alloc_id;
        _.slot = other.slot;
        _.alloc_id = other.alloc_id;
        other.slot = tmp_slot;
        other.alloc_id = tmp_id;
    }

    /// Unwraps the owned value or returns `fallback` if null.
    pub fn unwrapOr(fallback: T): T {
        if (v := _.slot) {
            return v;
        }
        return fallback;
    }
}

/// Target descriptor mirroring `cxx::memory::UniquePtrTarget` / `SharedPtrTarget` ABI traits.
pub struct SmartPtrTargetSpec {
    pub cpp_type_name: string;
    pub supports_unique_ptr: bool;
    pub supports_shared_ptr: bool;
    pub supports_weak_ptr: bool;
    pub is_opaque: bool;

    pub static fn trivial(cpp_name: string): SmartPtrTargetSpec {
        return SmartPtrTargetSpec {
            cpp_type_name: cpp_name,
            supports_unique_ptr: true,
            supports_shared_ptr: true,
            supports_weak_ptr: true,
            is_opaque: false,
        };
    }

    pub static fn opaqueTarget(cpp_name: string): SmartPtrTargetSpec {
        return SmartPtrTargetSpec {
            cpp_type_name: cpp_name,
            supports_unique_ptr: true,
            supports_shared_ptr: true,
            supports_weak_ptr: true,
            is_opaque: true,
        };
    }
}
