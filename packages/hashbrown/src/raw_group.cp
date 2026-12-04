// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// SwissTable parallel control-byte Group implementations:
// - `Group` (64-bit word SWAR generic backend, `src/raw/generic.rs`)
// - `GroupSse2` (16-byte SSE2-compatible backend, `src/raw/sse2.rs`)
// - `GroupNeon` (8-byte NEON-compatible backend, `src/raw/neon.rs`)

import {
    EMPTY,
    DELETED,
    BitMask,
    BitMask16,
    BITMASK_MASK,
} from "./raw_bitmask.cp";

/// Compile-time feature flag: enables SIMD-emulated SSE2/NEON group structs.
pub const FEATURE_SIMD_GROUPS: bool = true;

/// Width in bytes of the default portable SWAR `Group`.
pub const GENERIC_GROUP_WIDTH: usize = 8;

/// Width in bytes of the SSE2 128-bit `GroupSse2`.
pub const SSE2_GROUP_WIDTH: usize = 16;

/// Width in bytes of the ARM NEON 64-bit `GroupNeon`.
pub const NEON_GROUP_WIDTH: usize = 8;

/// Selects which SwissTable `Group` backend is active.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GroupBackend {
    /// Portable 64-bit SWAR word group (8 control bytes per group).
    Generic,
    /// x86/x86_64 SSE2 16-byte group (16 control bytes per group).
    Sse2,
    /// ARM/AArch64 NEON 8-byte group (8 control bytes per group).
    Neon,
}

/// Replicates a single byte across all 8 bytes of a `u64` word.
///
/// Mirrors `hashbrown::raw::generic::repeat`.
pub fn repeatByte(byte: u8): u64 {
    let b = byte as u64;
    return b * 0x0101_0101_0101_0101;
}

/// Packs 8 control bytes in little-endian order into a `u64` group word.
pub fn packBytes8(b0: u8, b1: u8, b2: u8, b3: u8, b4: u8, b5: u8, b6: u8, b7: u8): u64 {
    return (b0 as u64)
        | ((b1 as u64) << 8)
        | ((b2 as u64) << 16)
        | ((b3 as u64) << 24)
        | ((b4 as u64) << 32)
        | ((b5 as u64) << 40)
        | ((b6 as u64) << 48)
        | ((b7 as u64) << 56);
}

/// Returns a full group of 8 `EMPTY` bytes, suitable as the initial control
/// array for an empty hash table (`Group::static_empty()`).
pub fn staticEmptyBytes(): [8]u8 {
    let out: [8]u8 = [EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY];
    return out;
}

/// Returns a full group of 16 `EMPTY` bytes for SSE2-width tables.
pub fn staticEmptyBytes16(): [16]u8 {
    let out: [16]u8 = [
        EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY,
        EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY,
    ];
    return out;
}

// ============================================================================
// Generic 64-bit SWAR Group (src/raw/generic.rs)
// ============================================================================

/// Abstraction over a group of 8 control bytes which can be scanned in parallel
/// using 64-bit word SWAR bit hacks.
///
/// Mirrors `hashbrown::raw::generic::Group`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Group {
    /// Packed 8 control bytes (lane `i` lives at bits `8*i .. 8*i+8`).
    pub word: u64,

    /// Number of control bytes in a `Group` (`8`).
    pub static fn width(): usize {
        return GENERIC_GROUP_WIDTH;
    }

    /// Creates a `Group` filled with `EMPTY` control bytes.
    pub static fn staticEmpty(): Group {
        return Group { word: repeatByte(EMPTY) };
    }

    /// Creates a `Group` with every lane set to `byte`.
    pub static fn splat(byte: u8): Group {
        return Group { word: repeatByte(byte) };
    }

    /// Loads 8 control bytes starting at `offset` from a control byte slice.
    /// Wraps safely if `ctrl.len` is smaller than `offset + 8` by padding with `EMPTY`.
    pub static fn load(ctrl: []u8, offset: usize): Group {
        let word: u64 = 0;
        let i: usize = 0;
        while (i < GENERIC_GROUP_WIDTH) {
            let idx = offset + i;
            let b: u8 = if (idx < ctrl.len) { ctrl[idx] } else { EMPTY };
            word = word | ((b as u64) << ((i * 8) as u64));
            i = i + 1;
        }
        return Group { word: word };
    }

    /// Loads 8 control bytes from an aligned group boundary `offset` in `ctrl`.
    pub static fn loadAligned(ctrl: []u8, offset: usize): Group {
        return Group.load(ctrl, offset);
    }

    /// Stores the 8 control bytes of this group back into `ctrl` starting at `offset`.
    pub fn storeAligned(ctrl: []u8, offset: usize) {
        let i: usize = 0;
        while (i < GENERIC_GROUP_WIDTH) {
            let idx = offset + i;
            if (idx < ctrl.len) {
                ctrl[idx] = ((_.word >> ((i * 8) as u64)) & 0xFF) as u8;
            }
            i = i + 1;
        }
    }

    /// Reads the control byte at lane `idx` (`0..8`).
    pub fn lane(idx: usize): u8 {
        return ((_.word >> ((idx * 8) as u64)) & 0xFF) as u8;
    }

    /// Returns a `BitMask` indicating all bytes in the group which *may*
    /// have the given value `byte`.
    ///
    /// Uses the Stanford bit-hack formula:
    /// `cmp = word ^ repeat(byte); (cmp.wrapping_sub(0x01...) & !cmp & 0x80...)`.
    pub fn matchByte(byte: u8): BitMask {
        let cmp = _.word ^ repeatByte(byte);
        let ones = repeatByte(0x01);
        let sub = cmp -% ones;
        let not_cmp = cmp ^ 0xFFFF_FFFF_FFFF_FFFF;
        let high = repeatByte(0x80);
        return BitMask.new(sub & not_cmp & high);
    }

    /// Returns a `BitMask` indicating all bytes in the group which are `EMPTY` (`0xFF`).
    ///
    /// Since the high bit is set iff the byte is `EMPTY` (`1111_1111`) or `DELETED`
    /// (`1000_0000`), checking `word & (word << 1) & 0x80...` isolates `EMPTY`.
    pub fn matchEmpty(): BitMask {
        return BitMask.new(_.word & (_.word << 1) & BITMASK_MASK);
    }

    /// Returns a `BitMask` indicating all bytes in the group which are `EMPTY` or `DELETED`.
    ///
    /// A byte is `EMPTY` or `DELETED` iff its high bit (`0x80`) is set.
    pub fn matchEmptyOrDeleted(): BitMask {
        return BitMask.new(_.word & BITMASK_MASK);
    }

    /// Returns a `BitMask` indicating all bytes in the group which are full (`0x00..=0x7F`).
    pub fn matchFull(): BitMask {
        return _.matchEmptyOrDeleted().invert();
    }

    /// Performs the in-place rehash transformation on all 8 bytes in the group:
    /// - `EMPTY => EMPTY` (`0xFF`)
    /// - `DELETED => EMPTY` (`0xFF`)
    /// - `FULL => DELETED` (`0x80`)
    pub fn convertSpecialToEmptyAndFullToDeleted(): Group {
        let not_word = _.word ^ 0xFFFF_FFFF_FFFF_FFFF;
        let full = not_word & BITMASK_MASK;
        let not_full = full ^ 0xFFFF_FFFF_FFFF_FFFF;
        return Group { word: not_full +% (full >> 7) };
    }
}

// ============================================================================
// SSE2 16-Byte Group (src/raw/sse2.rs)
// ============================================================================

/// Abstraction over a group of 16 control bytes matching x86/x86_64 SSE2
/// `Group(__m128i)` semantics (`src/raw/sse2.rs`).
///
/// Provides exact 16-lane `matchByte`, `matchEmpty`, `matchEmptyOrDeleted`,
/// `matchFull`, and `convertSpecialToEmptyAndFullToDeleted` returning dense
/// 16-bit `BitMask16` results with zero false positives.
@cfg(FEATURE_SIMD_GROUPS)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GroupSse2 {
    /// Lower 8 control bytes (lanes `0..8`).
    pub lo: u64,
    /// Upper 8 control bytes (lanes `8..16`).
    pub hi: u64,

    /// Number of control bytes in a `GroupSse2` (`16`).
    pub static fn width(): usize {
        return SSE2_GROUP_WIDTH;
    }

    /// Returns a 16-byte group filled with `EMPTY`.
    pub static fn staticEmpty(): GroupSse2 {
        let e = repeatByte(EMPTY);
        return GroupSse2 { lo: e, hi: e };
    }

    /// Creates a 16-byte group with every lane set to `byte`.
    pub static fn splat(byte: u8): GroupSse2 {
        let r = repeatByte(byte);
        return GroupSse2 { lo: r, hi: r };
    }

    /// Loads 16 control bytes from `ctrl` starting at `offset`.
    pub static fn load(ctrl: []u8, offset: usize): GroupSse2 {
        let g_lo = Group.load(ctrl, offset);
        let g_hi = Group.load(ctrl, offset + 8);
        return GroupSse2 { lo: g_lo.word, hi: g_hi.word };
    }

    /// Loads 16 aligned control bytes from `ctrl` starting at `offset`.
    pub static fn loadAligned(ctrl: []u8, offset: usize): GroupSse2 {
        return GroupSse2.load(ctrl, offset);
    }

    /// Stores all 16 control bytes back into `ctrl` starting at `offset`.
    pub fn storeAligned(ctrl: []u8, offset: usize) {
        let g_lo = Group { word: _.lo };
        let g_hi = Group { word: _.hi };
        g_lo.storeAligned(ctrl, offset);
        g_hi.storeAligned(ctrl, offset + 8);
    }

    /// Reads the control byte at lane `idx` (`0..16`).
    pub fn lane(idx: usize): u8 {
        if (idx < 8) {
            return ((_.lo >> ((idx * 8) as u64)) & 0xFF) as u8;
        }
        return ((_.hi >> (((idx - 8) * 8) as u64)) & 0xFF) as u8;
    }

    /// Returns a dense 16-bit `BitMask16` with bit `i` set iff lane `i == byte`.
    /// Unlike generic SWAR `matchByte`, SSE2 `_mm_cmpeq_epi8` has zero false positives.
    pub fn matchByte(byte: u8): BitMask16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < SSE2_GROUP_WIDTH) {
            if (_.lane(i) == byte) {
                mask = mask | (((1 as u32) << (i as u32)) as u16);
            }
            i = i + 1;
        }
        return BitMask16.new(mask);
    }

    /// Returns a `BitMask16` indicating all lanes equal to `EMPTY`.
    pub fn matchEmpty(): BitMask16 {
        return _.matchByte(EMPTY);
    }

    /// Returns a `BitMask16` indicating all lanes that are `EMPTY` or `DELETED`.
    pub fn matchEmptyOrDeleted(): BitMask16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < SSE2_GROUP_WIDTH) {
            if ((_.lane(i) & 0x80) != 0) {
                mask = mask | (((1 as u32) << (i as u32)) as u16);
            }
            i = i + 1;
        }
        return BitMask16.new(mask);
    }

    /// Returns a `BitMask16` indicating all full lanes (`0x00..=0x7F`).
    pub fn matchFull(): BitMask16 {
        return _.matchEmptyOrDeleted().invert();
    }

    /// Performs the in-place rehash transformation on all 16 lanes:
    /// `EMPTY => EMPTY`, `DELETED => EMPTY`, `FULL => DELETED`.
    pub fn convertSpecialToEmptyAndFullToDeleted(): GroupSse2 {
        let g_lo = Group { word: _.lo };
        let g_hi = Group { word: _.hi };
        return GroupSse2 {
            lo: g_lo.convertSpecialToEmptyAndFullToDeleted().word,
            hi: g_hi.convertSpecialToEmptyAndFullToDeleted().word,
        };
    }
}

// ============================================================================
// ARM NEON 8-Byte Group (src/raw/neon.rs)
// ============================================================================

/// Abstraction over a group of 8 control bytes matching ARM/AArch64 NEON
/// `Group(uint8x8_t)` semantics (`src/raw/neon.rs`).
///
/// Uses exact per-byte comparison (matching `vceq_u8`) and returns a 64-bit
/// sparse `BitMask` (`BITMASK_STRIDE = 8`, `BITMASK_ITER_MASK = 0x8080_8080_8080_8080`).
@cfg(FEATURE_SIMD_GROUPS)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GroupNeon {
    /// Packed 8 control bytes mirroring NEON `uint8x8_t`.
    pub word: u64,

    /// Number of control bytes in a `GroupNeon` (`8`).
    pub static fn width(): usize {
        return NEON_GROUP_WIDTH;
    }

    /// Returns an 8-byte group filled with `EMPTY`.
    pub static fn staticEmpty(): GroupNeon {
        return GroupNeon { word: repeatByte(EMPTY) };
    }

    /// Loads 8 control bytes from `ctrl` starting at `offset`.
    pub static fn load(ctrl: []u8, offset: usize): GroupNeon {
        return GroupNeon { word: Group.load(ctrl, offset).word };
    }

    /// Loads 8 aligned control bytes from `ctrl` starting at `offset`.
    pub static fn loadAligned(ctrl: []u8, offset: usize): GroupNeon {
        return GroupNeon.load(ctrl, offset);
    }

    /// Stores the 8 control bytes back into `ctrl` starting at `offset`.
    pub fn storeAligned(ctrl: []u8, offset: usize) {
        let g = Group { word: _.word };
        g.storeAligned(ctrl, offset);
    }

    /// Exact byte match mirroring NEON `vceq_u8(self.0, vdup_n_u8(byte))`.
    pub fn matchByte(byte: u8): BitMask {
        let out: u64 = 0;
        let i: usize = 0;
        while (i < NEON_GROUP_WIDTH) {
            let b = ((_.word >> ((i * 8) as u64)) & 0xFF) as u8;
            if (b == byte) {
                out = out | ((0x80 as u64) << ((i * 8) as u64));
            }
            i = i + 1;
        }
        return BitMask.new(out);
    }

    /// Matches all `EMPTY` bytes (`vceq_u8(self.0, vdup_n_u8(EMPTY))`).
    pub fn matchEmpty(): BitMask {
        return _.matchByte(EMPTY);
    }

    /// Matches all `EMPTY` or `DELETED` bytes (`vcltz_s8(vreinterpret_s8_u8(self.0))`).
    pub fn matchEmptyOrDeleted(): BitMask {
        return BitMask.new(_.word & BITMASK_MASK);
    }

    /// Matches all full bytes (`vcgez_s8(vreinterpret_s8_u8(self.0))`).
    pub fn matchFull(): BitMask {
        return _.matchEmptyOrDeleted().invert();
    }

    /// Performs the in-place rehash transformation mirroring NEON
    /// `convert_special_to_empty_and_full_to_deleted`.
    pub fn convertSpecialToEmptyAndFullToDeleted(): GroupNeon {
        let g = Group { word: _.word };
        return GroupNeon { word: g.convertSpecialToEmptyAndFullToDeleted().word };
    }
}
