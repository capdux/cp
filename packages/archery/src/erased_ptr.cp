// packages/archery/src/erased_ptr.cp — Type-erased raw pointer storage for SharedPointerKind
// 1:1 port of crates.io/archery@1.2.3 `src/shared_pointer/kind/erased_ptr.rs`

const std = @import("std");

/// Discriminant identifying the concrete reference-counting backend behind a `SharedPointerKind`.
pub enum PointerKindTag {
    /// Non-atomic reference counting (`RcK`, equivalent to `alloc::rc::Rc`).
    Rc,
    /// Atomic reference counting with weak count (`ArcK`, equivalent to `alloc::sync::Arc`).
    Arc,
    /// Triomphe-style atomic reference counting without weak count (`ArcTK`, equivalent to `triomphe::Arc`).
    ArcT,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Rc => "RcK",
            .Arc => "ArcK",
            .ArcT => "ArcTK",
        };
    }

    pub fn isThreadSafe(): bool {
        return switch (_) {
            .Rc => false,
            .Arc => true,
            .ArcT => true,
        };
    }

    pub fn supportsWeak(): bool {
        return switch (_) {
            .Rc => true,
            .Arc => true,
            .ArcT => false,
        };
    }
}

/// A type-erased raw pointer to a reference-counted allocation.
///
/// Centralizes the pointer representation shared by `RcK`, `ArcK`, and `ArcTK`
/// and provides the low-level primitives needed to recover typed pointers.
pub struct ErasedPtr {
    addr_val: usize;

    /// Constructs a null `ErasedPtr`.
    pub static fn nullPtr(): ErasedPtr {
        return ErasedPtr{ addr_val: 0 };
    }

    /// Constructs an `ErasedPtr` from a raw address integer.
    pub static fn fromAddr(a: usize): ErasedPtr {
        return ErasedPtr{ addr_val: a };
    }

    /// Returns the raw address integer of the stored pointer.
    pub fn addr(): usize {
        return _.addr_val;
    }

    /// Returns true if this pointer is null (`addr == 0`).
    pub fn isNull(): bool {
        return _.addr_val == 0;
    }

    /// Returns true if two `ErasedPtr` instances point to the same allocation.
    pub fn eq(other: ErasedPtr): bool {
        return _.addr_val == other.addr_val;
    }

    /// Returns true if the stored address is aligned to `alignment` (power of two).
    pub fn isAlignedTo(alignment: usize): bool {
        if (alignment == 0) return false;
        return (_.addr_val & (alignment - 1)) == 0;
    }

    /// Compares two `ErasedPtr` addresses (-1, 0, +1).
    pub fn cmp(other: ErasedPtr): i8 {
        if (_.addr_val < other.addr_val) return -1;
        if (_.addr_val > other.addr_val) return 1;
        return 0;
    }

    /// Replaces the stored address and returns the previous `ErasedPtr`.
    pub fn replace(*_, next: ErasedPtr): ErasedPtr {
        const prev = ErasedPtr{ addr_val: _.addr_val };
        _.addr_val = next.addr_val;
        return prev;
    }

    /// Clears the pointer to null and returns the previous `ErasedPtr`.
    pub fn take(*_): ErasedPtr {
        return _.replace(ErasedPtr.nullPtr());
    }

    /// Formats the pointer address as hexadecimal (`0x...`) into `out`.
    pub fn formatHex(out: []u8): []const u8 {
        return std.fmt.bufPrint(out, "0x{x}", .{_.addr_val}) catch out[0..0];
    }
}
