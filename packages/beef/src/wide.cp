// Port of `beef/src/wide.rs` — 3-word `Wide` capacity strategy.
//
// `Wide` stores length in `fat: usize` and capacity in `cap: usize`
// (where `cap == 0` encodes a borrowed or zero-capacity slice, and
// `cap > 0` encodes an owned heap allocation of `cap` elements).
// Total `Cow` size is 3 machine words (`ptr`, `fat`, `cap`).

const std = @import("std");

/// Packed `(fat, cap_field)` representation returned by capacity policies.
export struct WideParts {
    fat: usize,
    cap: usize,
}

/// Unpacked `(len, capacity)` pair extracted from an owned `Cow`.
export struct Unpacked {
    len: usize,
    cap: usize,
}

/// 3-word capacity policy matching `beef::wide::internal::Wide`.
export struct Wide {
    pub const Field = usize;
    pub const NonZero = usize;
    pub const IS_LEAN: bool = false;
    pub const MAX_CAPACITY: usize = std.math.maxInt(usize);

    /// Extracts logical element length from the `fat` word.
    pub static fn len(fat: usize) -> usize {
        return fat;
    }

    /// Encodes a borrowed (zero-capacity) slice of length `length`.
    pub static fn empty(length: usize) -> WideParts {
        return WideParts { fat: length, cap: 0 };
    }

    /// Encodes an owned buffer of length `length` and allocation `capacity`.
    /// When `capacity == 0`, the representation collapses to borrowed/empty.
    pub static fn store(length: usize, capacity: usize) -> !WideParts {
        return WideParts { fat: length, cap: capacity };
    }

    /// Unpacks `(len, cap)` for a verified non-zero capacity.
    pub static fn unpack(fat: usize, capacity: usize) -> Unpacked {
        return Unpacked { len: fat, cap: capacity };
    }

    /// Returns the non-zero owned capacity, or `null` if borrowed / zero-capacity.
    pub static fn maybe(fat: usize, capacity: usize) -> usize? {
        * = fat;
        if (capacity != 0) {
            return capacity;
        }
        return null;
    }

    /// Extracts raw capacity (0 if borrowed).
    pub static fn rawCapacity(fat: usize, capacity: usize) -> usize {
        * = fat;
        return capacity;
    }

    /// Masks length for const initialization.
    pub static fn maskLen(length: usize) -> usize {
        return length;
    }
}
