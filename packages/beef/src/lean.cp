// Port of `beef/src/lean.rs` — 2-word `Lean` capacity strategy (64-bit).
//
// `Lean` packs both 32-bit length (low 32 bits) and 32-bit capacity (high 32 bits)
// into the single `fat: usize` word, using a zero-sized `Field = void` for `cap`.
// Total `Cow` size on 64-bit platforms is 2 machine words (`ptr`, `fat`) — 16 bytes!

const std = @import("std");
import { Unpacked } from "./wide.cp";

export const MASK_LO: usize = @as(usize, std.math.maxInt(u32));
export const MASK_HI: usize = ~MASK_LO;

/// Error returned when a `Lean` Cow capacity or length exceeds `u32::MAX`.
export const LeanError = error {
    CapacityOutOfBounds,
    LengthOutOfBounds,
};

/// Packed `(fat, cap_field)` representation for `Lean`.
export struct LeanParts {
    fat: usize,
    cap: void,
}

/// 2-word capacity policy matching `beef::lean::internal::Lean`.
export struct Lean {
    pub const Field = void;
    pub const NonZero = usize;
    pub const IS_LEAN: bool = true;
    pub const MAX_CAPACITY: usize = MASK_LO;

    /// Masks `length` to the low 32 bits.
    pub static fn maskLen(length: usize) -> usize {
        return length & MASK_LO;
    }

    /// Extracts logical element length from the low 32 bits of `fat`.
    pub static fn len(fat: usize) -> usize {
        return fat & MASK_LO;
    }

    /// Encodes a borrowed (zero-capacity) slice of length `length`.
    pub static fn empty(length: usize) -> LeanParts {
        return LeanParts { fat: length & MASK_LO, cap: {} };
    }

    /// Packs `length` (low 32 bits) and `capacity` (high 32 bits) into `fat`.
    /// Returns `error.CapacityOutOfBounds` if `capacity > u32::MAX` or
    /// `error.LengthOutOfBounds` if `length > u32::MAX`.
    pub static fn store(length: usize, capacity: usize) -> !LeanParts {
        if ((capacity & MASK_HI) != 0) {
            return LeanError.CapacityOutOfBounds;
        }
        if ((length & MASK_HI) != 0) {
            return LeanError.LengthOutOfBounds;
        }
        const fat = ((capacity & MASK_LO) << 32) | (length & MASK_LO);
        return LeanParts { fat: fat, cap: {} };
    }

    /// Unpacks `(len, capacity)` from the packed 64-bit `fat` word.
    pub static fn unpack(fat: usize, capacity: usize) -> Unpacked {
        return Unpacked {
            len: fat & MASK_LO,
            cap: capacity,
        };
    }

    /// Returns the non-zero capacity if high 32 bits are non-zero, else `null`.
    pub static fn maybe(fat: usize, capacity: void) -> usize? {
        * = capacity;
        const c = (fat & MASK_HI) >> 32;
        if (c != 0) {
            return c;
        }
        return null;
    }

    /// Extracts raw capacity (0 if borrowed).
    pub static fn rawCapacity(fat: usize, capacity: void) -> usize {
        * = capacity;
        return (fat & MASK_HI) >> 32;
    }
}
