// lzma-rust2/src/filter_bcj.cp
// BCJ (Branch/Call/Jump) 8-architecture instruction filters, XZ filter config,
// StreamFilter, BcjReader, and BcjWriter
// matching crates.io/lzma-rust2@0.26.0 (src/filter.rs, src/filter/bcj.rs,
// and src/filter/bcj/{x86,arm,ia64,ppc,sparc,riscv}.rs).

const std = @import("std");
import { readU32LE, readU32BE, writeU32LE, writeU32BE } from "cap:bin";
import { LzmaErrorSet } from "./error.cp";
import { DeltaCoder, validateDeltaDistance } from "./filter_delta.cp";

/// Default sliding window buffer size for `BcjReader` and `BcjWriter` (4 KiB).
pub const BCJ_FILTER_BUF_SIZE: usize = 4096;

/// XZ filter ID constants matching the `.xz` File Format specification.
pub const XZ_FILTER_ID_DELTA: u64 = 0x03;
pub const XZ_FILTER_ID_X86: u64 = 0x04;
pub const XZ_FILTER_ID_POWERPC: u64 = 0x05;
pub const XZ_FILTER_ID_IA64: u64 = 0x06;
pub const XZ_FILTER_ID_ARM: u64 = 0x07;
pub const XZ_FILTER_ID_ARMTHUMB: u64 = 0x08;
pub const XZ_FILTER_ID_SPARC: u64 = 0x09;
pub const XZ_FILTER_ID_ARM64: u64 = 0x0A;
pub const XZ_FILTER_ID_RISCV: u64 = 0x0B;
pub const XZ_FILTER_ID_LZMA2: u64 = 0x21;

/// Supported filter types in the XZ filter chain (`lzma_rust2::filter::FilterType`).
pub enum FilterType: u8 {
    Delta = 0,
    BcjX86 = 1,
    BcjPpc = 2,
    BcjIa64 = 3,
    BcjArm = 4,
    BcjArmThumb = 5,
    BcjSparc = 6,
    BcjArm64 = 7,
    BcjRiscv = 8,
    Lzma2 = 9,

    /// Converts an XZ VLI filter ID (`0x03..=0x0B`, `0x21`) into a `FilterType`.
    pub static fn fromXzId(id: u64): !FilterType {
        return switch (id) {
            XZ_FILTER_ID_DELTA => FilterType.Delta,
            XZ_FILTER_ID_X86 => FilterType.BcjX86,
            XZ_FILTER_ID_POWERPC => FilterType.BcjPpc,
            XZ_FILTER_ID_IA64 => FilterType.BcjIa64,
            XZ_FILTER_ID_ARM => FilterType.BcjArm,
            XZ_FILTER_ID_ARMTHUMB => FilterType.BcjArmThumb,
            XZ_FILTER_ID_SPARC => FilterType.BcjSparc,
            XZ_FILTER_ID_ARM64 => FilterType.BcjArm64,
            XZ_FILTER_ID_RISCV => FilterType.BcjRiscv,
            XZ_FILTER_ID_LZMA2 => FilterType.Lzma2,
            else => LzmaErrorSet.UnsupportedFilter,
        };
    }

    /// Returns the XZ VLI filter ID corresponding to this filter type.
    pub fn toXzId(): u64 {
        return switch (_) {
            FilterType.Delta => XZ_FILTER_ID_DELTA,
            FilterType.BcjX86 => XZ_FILTER_ID_X86,
            FilterType.BcjPpc => XZ_FILTER_ID_POWERPC,
            FilterType.BcjIa64 => XZ_FILTER_ID_IA64,
            FilterType.BcjArm => XZ_FILTER_ID_ARM,
            FilterType.BcjArmThumb => XZ_FILTER_ID_ARMTHUMB,
            FilterType.BcjSparc => XZ_FILTER_ID_SPARC,
            FilterType.BcjArm64 => XZ_FILTER_ID_ARM64,
            FilterType.BcjRiscv => XZ_FILTER_ID_RISCV,
            FilterType.Lzma2 => XZ_FILTER_ID_LZMA2,
        };
    }

    /// Returns true if this filter type is one of the 8 BCJ executable filters.
    pub fn isBcj(): bool {
        return switch (_) {
            FilterType.BcjX86,
            FilterType.BcjPpc,
            FilterType.BcjIa64,
            FilterType.BcjArm,
            FilterType.BcjArmThumb,
            FilterType.BcjSparc,
            FilterType.BcjArm64,
            FilterType.BcjRiscv,
            => true,
            else => false,
        };
    }

    /// Converts a BCJ `FilterType` into its `BcjKind`, or `null` for Delta/LZMA2.
    pub fn toBcjKind(): BcjKind? {
        return switch (_) {
            FilterType.BcjX86 => BcjKind.X86,
            FilterType.BcjPpc => BcjKind.PowerPc,
            FilterType.BcjIa64 => BcjKind.Ia64,
            FilterType.BcjArm => BcjKind.Arm,
            FilterType.BcjArmThumb => BcjKind.ArmThumb,
            FilterType.BcjSparc => BcjKind.Sparc,
            FilterType.BcjArm64 => BcjKind.Arm64,
            FilterType.BcjRiscv => BcjKind.RiscV,
            else => null,
        };
    }

    /// Returns a human-readable filter name.
    pub fn name(): []const u8 {
        return switch (_) {
            FilterType.Delta => "delta",
            FilterType.BcjX86 => "bcj-x86",
            FilterType.BcjPpc => "bcj-ppc",
            FilterType.BcjIa64 => "bcj-ia64",
            FilterType.BcjArm => "bcj-arm",
            FilterType.BcjArmThumb => "bcj-arm-thumb",
            FilterType.BcjSparc => "bcj-sparc",
            FilterType.BcjArm64 => "bcj-arm64",
            FilterType.BcjRiscv => "bcj-riscv",
            FilterType.Lzma2 => "lzma2",
        };
    }
}

/// Configuration for a filter in an XZ filter chain (`lzma_rust2::filter::FilterConfig`).
pub struct FilterConfig {
    pub filter_type: FilterType,
    pub property: u32,

    /// Creates a new Delta filter configuration with `distance` (`1..=256`).
    pub static fn newDelta(distance: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.Delta,
            property: distance,
        };
    }

    /// Creates a new BCJ x86 filter configuration with `start_pos`.
    pub static fn newBcjX86(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjX86,
            property: start_pos,
        };
    }

    /// Creates a new BCJ ARM filter configuration with `start_pos`.
    pub static fn newBcjArm(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjArm,
            property: start_pos,
        };
    }

    /// Creates a new BCJ ARM Thumb filter configuration with `start_pos`.
    pub static fn newBcjArmThumb(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjArmThumb,
            property: start_pos,
        };
    }

    /// Creates a new BCJ ARM64 filter configuration with `start_pos`.
    pub static fn newBcjArm64(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjArm64,
            property: start_pos,
        };
    }

    /// Creates a new BCJ IA-64 filter configuration with `start_pos`.
    pub static fn newBcjIa64(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjIa64,
            property: start_pos,
        };
    }

    /// Creates a new BCJ PowerPC filter configuration with `start_pos`.
    pub static fn newBcjPpc(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjPpc,
            property: start_pos,
        };
    }

    /// Creates a new BCJ SPARC filter configuration with `start_pos`.
    pub static fn newBcjSparc(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjSparc,
            property: start_pos,
        };
    }

    /// Creates a new BCJ RISC-V filter configuration with `start_pos`.
    pub static fn newBcjRiscV(start_pos: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.BcjRiscv,
            property: start_pos,
        };
    }

    /// Creates a new LZMA2 filter configuration with `dict_size`.
    pub static fn newLzma2(dict_size: u32): FilterConfig {
        return FilterConfig {
            filter_type: FilterType.Lzma2,
            property: dict_size,
        };
    }

    /// Validates the filter configuration's property alignment and bounds.
    pub fn validate(): !void {
        switch (_.filter_type) {
            FilterType.Delta => {
                * = try validateDeltaDistance(_.property as usize);
            },
            FilterType.BcjX86 => {},
            FilterType.BcjArmThumb, FilterType.BcjRiscv => {
                if ((_.property & 1) != 0) return LzmaErrorSet.UnsupportedProperties;
            },
            FilterType.BcjArm,
            FilterType.BcjArm64,
            FilterType.BcjPpc,
            FilterType.BcjSparc,
            => {
                if ((_.property & 3) != 0) return LzmaErrorSet.UnsupportedProperties;
            },
            FilterType.BcjIa64 => {
                if ((_.property & 15) != 0) return LzmaErrorSet.UnsupportedProperties;
            },
            FilterType.Lzma2 => {
                if (_.property < 4096) return LzmaErrorSet.DictSizeTooSmall;
            },
        }
    }
}

/// Architecture selector for the 8 BCJ branch/call/jump converters.
pub enum BcjKind: u8 {
    X86 = 0,
    Arm = 1,
    ArmThumb = 2,
    Arm64 = 3,
    Ia64 = 4,
    PowerPc = 5,
    Sparc = 6,
    RiscV = 7,

    /// Required start-offset alignment in bytes for this architecture.
    pub fn alignment(): usize {
        return switch (_) {
            BcjKind.X86 => 1,
            BcjKind.ArmThumb => 2,
            BcjKind.RiscV => 2,
            BcjKind.Arm => 4,
            BcjKind.Arm64 => 4,
            BcjKind.PowerPc => 4,
            BcjKind.Sparc => 4,
            BcjKind.Ia64 => 16,
        };
    }

    /// Minimum number of bytes required for a single conversion step.
    pub fn minChunkSize(): usize {
        return switch (_) {
            BcjKind.X86 => 5,
            BcjKind.Arm => 4,
            BcjKind.ArmThumb => 4,
            BcjKind.Arm64 => 4,
            BcjKind.PowerPc => 4,
            BcjKind.Sparc => 4,
            BcjKind.RiscV => 8,
            BcjKind.Ia64 => 16,
        };
    }

    /// Internal initial position bias added to `start_offset`.
    pub fn startOffsetBias(): usize {
        return switch (_) {
            BcjKind.X86 => 5,
            BcjKind.Arm => 8,
            BcjKind.ArmThumb => 4,
            BcjKind.Arm64 => 0,
            BcjKind.Ia64 => 0,
            BcjKind.PowerPc => 0,
            BcjKind.Sparc => 0,
            BcjKind.RiscV => 0,
        };
    }

    /// Returns the XZ filter ID (`0x04..=0x0B`) for this BCJ architecture.
    pub fn xzFilterId(): u64 {
        return switch (_) {
            BcjKind.X86 => XZ_FILTER_ID_X86,
            BcjKind.PowerPc => XZ_FILTER_ID_POWERPC,
            BcjKind.Ia64 => XZ_FILTER_ID_IA64,
            BcjKind.Arm => XZ_FILTER_ID_ARM,
            BcjKind.ArmThumb => XZ_FILTER_ID_ARMTHUMB,
            BcjKind.Sparc => XZ_FILTER_ID_SPARC,
            BcjKind.Arm64 => XZ_FILTER_ID_ARM64,
            BcjKind.RiscV => XZ_FILTER_ID_RISCV,
        };
    }

    /// Maps an XZ filter ID (`0x04..=0x0B`) to a `BcjKind`.
    pub static fn fromXzFilterId(id: u64): !BcjKind {
        return switch (id) {
            XZ_FILTER_ID_X86 => BcjKind.X86,
            XZ_FILTER_ID_POWERPC => BcjKind.PowerPc,
            XZ_FILTER_ID_IA64 => BcjKind.Ia64,
            XZ_FILTER_ID_ARM => BcjKind.Arm,
            XZ_FILTER_ID_ARMTHUMB => BcjKind.ArmThumb,
            XZ_FILTER_ID_SPARC => BcjKind.Sparc,
            XZ_FILTER_ID_ARM64 => BcjKind.Arm64,
            XZ_FILTER_ID_RISCV => BcjKind.RiscV,
            else => LzmaErrorSet.UnsupportedFilter,
        };
    }

    /// Converts this `BcjKind` to the corresponding `FilterType`.
    pub fn toFilterType(): FilterType {
        return switch (_) {
            BcjKind.X86 => FilterType.BcjX86,
            BcjKind.Arm => FilterType.BcjArm,
            BcjKind.ArmThumb => FilterType.BcjArmThumb,
            BcjKind.Arm64 => FilterType.BcjArm64,
            BcjKind.Ia64 => FilterType.BcjIa64,
            BcjKind.PowerPc => FilterType.BcjPpc,
            BcjKind.Sparc => FilterType.BcjSparc,
            BcjKind.RiscV => FilterType.BcjRiscv,
        };
    }

    /// Returns the short canonical architecture name.
    pub fn name(): []const u8 {
        return switch (_) {
            BcjKind.X86 => "x86",
            BcjKind.Arm => "arm",
            BcjKind.ArmThumb => "arm-thumb",
            BcjKind.Arm64 => "arm64",
            BcjKind.Ia64 => "ia64",
            BcjKind.PowerPc => "ppc",
            BcjKind.Sparc => "sparc",
            BcjKind.RiscV => "riscv",
        };
    }
}

// ============================================================================
// Internal little-endian / big-endian 32-bit helpers (using cap:bin)
// ============================================================================

fn loadU32LE(buf: []const u8, off: usize): u32 {
    if (v := readU32LE(buf, off)) {
        return v;
    }
    return 0;
}

fn loadU32BE(buf: []const u8, off: usize): u32 {
    if (v := readU32BE(buf, off)) {
        return v;
    }
    return 0;
}

fn storeU32LE(buf: []u8, off: usize, v: u32) {
    * = writeU32LE(buf, off, v);
}

fn storeU32BE(buf: []u8, off: usize, v: u32) {
    * = writeU32BE(buf, off, v);
}

// ============================================================================
// 1. x86 BCJ Converter (src/filter/bcj/x86.rs)
// ============================================================================

const X86_MASK_TO_ALLOWED: [8]bool = [true, true, true, false, true, false, false, false];
const X86_MASK_TO_BIT_NUM: [8]u8 = [0, 1, 2, 2, 3, 3, 3, 3];

fn testX86MsByte(b: u8): bool {
    return b == 0x00 or b == 0xFF;
}

/// Converts x86 relative `CALL` (`0xE8`) and `JMP` (`0xE9`) 32-bit offsets
/// between relative and absolute addresses in place.
///
/// `pos_ptr` must be initialized to `start_offset +% 5`, and `prev_mask_ptr` to `0`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjX86Code(buf: []u8, pos_ptr: *usize, prev_mask_ptr: *u32, is_encoder: bool): usize {
    const len = buf.len;
    if (len < 5) {
        return 0;
    }
    const end = len - 5;
    let prev_pos: isize = -1;
    let prev_mask: u32 = prev_mask_ptr.*;
    let i: usize = 0;

    while (i <= end) {
        const b = buf[i];
        if (b != 0xE9 and b != 0xE8) {
            i += 1;
            continue;
        }

        prev_pos = @as(isize, @intCast(i)) -% prev_pos;
        if ((prev_pos & ~@as(isize, 3)) != 0) {
            prev_mask = 0;
        } else {
            const shift_amt: u5 = @intCast(prev_pos - 1);
            prev_mask = (prev_mask << shift_amt) & 7;
            if (prev_mask != 0) {
                const bit_num: usize = X86_MASK_TO_BIT_NUM[prev_mask as usize] as usize;
                if (!X86_MASK_TO_ALLOWED[prev_mask as usize] or testX86MsByte(buf[i + 4 - bit_num])) {
                    prev_pos = @intCast(i);
                    prev_mask = (prev_mask << 1) | 1;
                    i += 1;
                    continue;
                }
            }
        }

        prev_pos = @intCast(i);
        if (testX86MsByte(buf[i + 4])) {
            let src: u32 = loadU32LE(buf, i + 1);
            let dest: u32 = 0;
            const cur_p: u32 = @truncate(pos_ptr.* +% i);

            while (true) {
                if (is_encoder) {
                    dest = src +% cur_p;
                } else {
                    dest = src -% cur_p;
                }

                if (prev_mask == 0) {
                    break;
                }

                const index: u32 = (X86_MASK_TO_BIT_NUM[prev_mask as usize] as u32) * 8;
                const check_shift: u5 = @intCast(24 - index);
                const check_byte: u8 = @truncate((dest >> check_shift) & 0xFF);
                if (!testX86MsByte(check_byte)) {
                    break;
                }

                const xor_shift: u5 = @intCast(32 - index);
                src = dest ^ ((@as(u32, 1) << xor_shift) -% 1);
            }

            buf[i + 1] = @truncate(dest);
            buf[i + 2] = @truncate(dest >> 8);
            buf[i + 3] = @truncate(dest >> 16);
            buf[i + 4] = if (((dest >> 24) & 1) != 0) 0xFF else 0x00;
            i += 4;
        } else {
            prev_mask = (prev_mask << 1) | 1;
        }
        i += 1;
    }

    prev_pos = @as(isize, @intCast(i)) -% prev_pos;
    if ((prev_pos & ~@as(isize, 3)) != 0) {
        prev_mask = 0;
    } else {
        const tail_shift: u5 = @intCast(prev_pos - 1);
        prev_mask = prev_mask << tail_shift;
    }

    prev_mask_ptr.* = prev_mask;
    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 2. ARM BCJ Converter (src/filter/bcj/arm.rs)
// ============================================================================

/// Converts 32-bit ARM `BL` (`0xEBxxxxxx`) instruction offsets in place.
///
/// `pos_ptr` must be initialized to `start_offset +% 8`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjArmCode(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    const len = buf.len;
    if (len < 4) {
        return 0;
    }
    const end = len - 4;
    let i: usize = 0;

    while (i <= end) {
        if (buf[i + 3] == 0xEB) {
            const b2: u32 = buf[i + 2] as u32;
            const b1: u32 = buf[i + 1] as u32;
            const b0: u32 = buf[i] as u32;

            const src: u32 = ((b2 << 16) | (b1 << 8) | b0) << 2;
            const p: u32 = @truncate(pos_ptr.* +% i);
            const dest_raw: u32 = if (is_encoder) (src +% p) else (src -% p);
            const dest: u32 = dest_raw >> 2;

            buf[i + 2] = @truncate((dest >> 16) & 0xFF);
            buf[i + 1] = @truncate((dest >> 8) & 0xFF);
            buf[i] = @truncate(dest & 0xFF);
        }
        i += 4;
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 3. ARM Thumb BCJ Converter (src/filter/bcj/arm.rs)
// ============================================================================

/// Converts 32-bit ARM Thumb `BL` instruction pair offsets in place.
///
/// `pos_ptr` must be initialized to `start_offset +% 4`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjArmThumbCode(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    const len = buf.len;
    if (len < 4) {
        return 0;
    }
    const end = len - 4;
    let i: usize = 0;

    while (i <= end) {
        const b1: u32 = buf[i + 1] as u32;
        const b3: u32 = buf[i + 3] as u32;

        if ((b3 & 0xF8) == 0xF8 and (b1 & 0xF8) == 0xF0) {
            const b2: u32 = buf[i + 2] as u32;
            const b0: u32 = buf[i] as u32;

            const src_half: u32 =
                ((b1 & 0x07) << 19) |
                ((b0 & 0xFF) << 11) |
                ((b3 & 0x07) << 8) |
                (b2 & 0xFF);
            const src: u32 = src_half << 1;

            const p: u32 = @truncate(pos_ptr.* +% i);
            const dest_raw: u32 = if (is_encoder) (src +% p) else (src -% p);
            const dest: u32 = dest_raw >> 1;

            buf[i + 1] = @truncate(0xF0 | ((dest >> 19) & 0x07));
            buf[i] = @truncate(dest >> 11);
            buf[i + 3] = @truncate(0xF8 | ((dest >> 8) & 0x07));
            buf[i + 2] = @truncate(dest & 0xFF);
            i += 2;
        }
        i += 2;
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 4. ARM64 (AArch64) BCJ Converter (src/filter/bcj/arm.rs)
// ============================================================================

/// Converts AArch64 `BL` and `ADRP` instruction offsets in place.
///
/// `pos_ptr` must be initialized to `start_offset`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjArm64Code(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    const len = buf.len;
    if (len < 4) {
        return 0;
    }
    const end = len - 4;
    let i: usize = 0;

    while (i <= end) {
        const src: u32 = loadU32LE(buf, i);
        const p_u32: u32 = @truncate(pos_ptr.* +% i);
        const p_i32: i32 = @bitCast(p_u32);

        // BL instruction (bits 31..26 == 0b100101 == 0x25)
        if (((src >> 26) & 0x3F) == 0x25) {
            const p_shift2: u32 = @bitCast(p_i32 >> 2);
            const dest_adr: u32 = if (is_encoder) (src +% p_shift2) else (src -% p_shift2);
            const dest: u32 = (dest_adr & 0x03FFFFFF) | (0x94 << 24);
            storeU32LE(buf, i, dest);
        }

        // ADRP instruction ((src >> 24) & 0x9F == 0x90)
        if (((src >> 24) & 0x9F) == 0x90) {
            const addr: u32 = ((src >> 29) & 3) | ((src >> 3) & 0x001FFFFC);

            if (((addr +% 0x00020000) & 0x001C0000) == 0) {
                let dest: u32 = (0x90 << 24) | (src & 0x1F);
                const p_shift12: u32 = @bitCast(p_i32 >> 12);
                const new_addr: u32 = if (is_encoder) (addr +% p_shift12) else (addr -% p_shift12);

                dest |= (new_addr & 3) << 29;
                dest |= (new_addr & 0x0003FFFC) << 3;
                dest |= (@as(u32, 0) -% (new_addr & 0x00020000)) & 0x00E00000;

                storeU32LE(buf, i, dest);
            }
        }

        i += 4;
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 5. IA-64 (Itanium) BCJ Converter (src/filter/bcj/ia64.rs)
// ============================================================================

const IA64_BRANCH_TABLE: [32]u32 = [
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    4, 4, 6, 6, 0, 0, 7, 7, 4, 4, 0, 0, 4, 4, 0, 0,
];

/// Converts IA-64 16-byte instruction bundle branch targets in place.
///
/// `pos_ptr` must be initialized to `start_offset`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjIa64Code(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    if (buf.len < 16) {
        return 0;
    }
    const end = buf.len - 16;
    let i: usize = 0;

    while (i <= end) {
        const instr_template: usize = (buf[i] & 0x1F) as usize;
        const mask: u32 = IA64_BRANCH_TABLE[instr_template];

        let slot: usize = 0;
        while (slot < 3) {
            const slot_shift: u5 = @intCast(slot);
            if (((mask >> slot_shift) & 1) != 0) {
                const bit_pos: usize = 5 + slot * 41;
                const byte_pos: usize = bit_pos >> 3;
                const bit_res: u6 = @intCast(bit_pos & 7);

                // Extract 6 bytes starting from byte_pos (little-endian).
                let instr: u64 = 0;
                let j: usize = 0;
                while (j < 6) {
                    if (i + byte_pos + j < buf.len) {
                        const byte_shift: u6 = @intCast(8 * j);
                        instr |= (buf[i + byte_pos + j] as u64) << byte_shift;
                    }
                    j += 1;
                }

                let instr_norm: u64 = instr >> bit_res;

                // Check if this slot is a branch instruction.
                if (((instr_norm >> 37) & 0x0F) == 0x05 and ((instr_norm >> 9) & 0x07) == 0x00) {
                    let src: u32 = @truncate((instr_norm >> 13) & 0x0FFFFF);
                    src |= @as(u32, @truncate((instr_norm >> 36) & 1)) << 20;
                    src <<= 4;

                    const p: u32 = @truncate(pos_ptr.* +% i);
                    const dest_raw: u32 = if (is_encoder) (src +% p) else (src -% p);
                    const dest: u32 = dest_raw >> 4;

                    instr_norm &= ~(@as(u64, 0x8FFFFF) << 13);
                    instr_norm |= ((dest & 0x0FFFFF) as u64) << 13;
                    instr_norm |= ((dest & 0x100000) as u64) << (36 - 20);

                    const low_mask: u64 = (@as(u64, 1) << bit_res) - 1;
                    instr = (instr & low_mask) | (instr_norm << bit_res);

                    let w: usize = 0;
                    while (w < 6) {
                        if (i + byte_pos + w < buf.len) {
                            const w_shift: u6 = @intCast(8 * w);
                            buf[i + byte_pos + w] = @truncate(instr >> w_shift);
                        }
                        w += 1;
                    }
                }
            }
            slot += 1;
        }

        i += 16;
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 6. PowerPC BCJ Converter (src/filter/bcj/ppc.rs)
// ============================================================================

/// Converts big-endian PowerPC `BL` branch instructions in place.
///
/// `pos_ptr` must be initialized to `start_offset`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjPpcCode(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    if (buf.len < 4) {
        return 0;
    }
    const end = buf.len - 4;
    let i: usize = 0;

    while (i <= end) {
        const b0: u32 = buf[i] as u32;
        const b3: u32 = buf[i + 3] as u32;

        if ((b0 & 0xFC) == 0x48 and (b3 & 0x03) == 0x01) {
            const b1: u32 = buf[i + 1] as u32;
            const b2: u32 = buf[i + 2] as u32;

            const src: u32 =
                ((b0 & 0x03) << 24) |
                ((b1 & 0xFF) << 16) |
                ((b2 & 0xFF) << 8) |
                (b3 & 0xFC);

            const p: u32 = @truncate(pos_ptr.* +% i);
            const dest: u32 = if (is_encoder) (src +% p) else (src -% p);

            buf[i] = @truncate(0x48 | ((dest >> 24) & 0x03));
            buf[i + 1] = @truncate(dest >> 16);
            buf[i + 2] = @truncate(dest >> 8);
            buf[i + 3] = @truncate((b3 & 0x03) | dest);
        }
        i += 4;
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 7. SPARC BCJ Converter (src/filter/bcj/sparc.rs)
// ============================================================================

/// Converts big-endian SPARC `CALL` instruction offsets in place.
///
/// `pos_ptr` must be initialized to `start_offset`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjSparcCode(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    if (buf.len < 4) {
        return 0;
    }
    const end = buf.len - 4;
    let i: usize = 0;

    while (i <= end) {
        const b0: u32 = buf[i] as u32;
        const b1: u32 = buf[i + 1] as u32;

        if ((b0 == 0x40 and (b1 & 0xC0) == 0x00) or (b0 == 0x7F and (b1 & 0xC0) == 0xC0)) {
            const raw: u32 = loadU32BE(buf, i);
            const src: u32 = raw << 2;
            const p: u32 = @truncate(pos_ptr.* +% i);
            const dest_raw: u32 = if (is_encoder) (src +% p) else (src -% p);
            const dest_shift: u32 = dest_raw >> 2;
            const sign_bits: u32 = ((@as(u32, 0) -% ((dest_shift >> 22) & 1)) << 22) & 0x3FFFFFFF;
            const dest: u32 = sign_bits | (dest_shift & 0x3FFFFF) | 0x40000000;
            storeU32BE(buf, i, dest);
        }
        i += 4;
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// 8. RISC-V BCJ Converter (src/filter/bcj/riscv.rs)
// ============================================================================

/// Converts RISC-V `JAL` (rd=x1/x5) and `AUIPC`+pair instruction offsets in place.
///
/// `pos_ptr` must be initialized to `start_offset`.
/// Returns the number of settled bytes at the beginning of `buf`.
pub fn bcjRiscVCode(buf: []u8, pos_ptr: *usize, is_encoder: bool): usize {
    const len = buf.len;
    if (len < 8) {
        return 0;
    }
    const end = len - 8;
    let i: usize = 0;

    while (i <= end) {
        const inst: u32 = buf[i] as u32;

        if (inst == 0xEF) {
            // JAL
            const b1: u32 = buf[i + 1] as u32;

            // Only filter rd=x1 (ra) and rd=x5 (t0).
            if ((b1 & 0x0D) != 0) {
                i += 2;
                continue;
            }

            const b2: u32 = buf[i + 2] as u32;
            const b3: u32 = buf[i + 3] as u32;
            const pc: u32 = @truncate(pos_ptr.* +% i);

            if (is_encoder) {
                const decoded_addr: u32 =
                    ((b1 & 0xF0) << 8) |
                    ((b2 & 0x0F) << 16) |
                    ((b2 & 0x10) << 7) |
                    ((b2 & 0xE0) >> 4) |
                    ((b3 & 0x7F) << 4) |
                    ((b3 & 0x80) << 13);
                const addr: u32 = decoded_addr +% pc;

                buf[i + 1] = @truncate((b1 & 0x0F) | ((addr >> 13) & 0xF0));
                buf[i + 2] = @truncate(addr >> 9);
                buf[i + 3] = @truncate(addr >> 1);
            } else {
                const encoded_addr: u32 = ((b1 & 0xF0) << 13) | (b2 << 9) | (b3 << 1);
                const addr: u32 = encoded_addr -% pc;

                buf[i + 1] = @truncate((b1 & 0x0F) | ((addr >> 8) & 0xF0));
                buf[i + 2] = @truncate(((addr >> 16) & 0x0F) | ((addr >> 7) & 0x10) | ((addr << 4) & 0xE0));
                buf[i + 3] = @truncate(((addr >> 4) & 0x7F) | ((addr >> 13) & 0x80));
            }

            i += 4;
        } else if ((inst & 0x7F) == 0x17) {
            // AUIPC
            let inst_full: u32 = loadU32LE(buf, i);

            if ((inst_full & 0xE80) != 0) {
                // AUIPC's rd does not equal x0 or x2.
                const inst2: u32 = loadU32LE(buf, i + 4);

                if ((((inst_full << 8) ^ inst2) & 0xF8003) != 3) {
                    i += 6;
                    continue;
                }

                if (is_encoder) {
                    const inst2_i32: i32 = @bitCast(inst2);
                    const imm12_sext: u32 = @bitCast(inst2_i32 >> 20);
                    let addr: u32 = (inst_full & 0xFFFFF000) +% imm12_sext;
                    addr = addr +% @as(u32, @truncate(pos_ptr.* +% i));

                    inst_full = 0x17 | (2 << 7) | (inst2 << 12);
                    storeU32LE(buf, i, inst_full);
                    storeU32BE(buf, i + 4, addr);
                } else {
                    const addr: u32 = (inst_full & 0xFFFFF000) +% (inst2 >> 20);
                    inst_full = 0x17 | (2 << 7) | (inst2 << 12);
                    storeU32LE(buf, i, inst_full);
                    storeU32LE(buf, i + 4, addr);
                }
            } else {
                // AUIPC's rd equals x0 or x2.
                const fake_rs1: u32 = inst_full >> 27;

                if (((inst_full -% 0x3100) & 0x3F80) >= (fake_rs1 & 0x1D)) {
                    i += 4;
                    continue;
                }

                if (is_encoder) {
                    const fake_addr: u32 = loadU32LE(buf, i + 4);
                    const fake_inst2: u32 = (inst_full >> 12) | (fake_addr << 20);
                    inst_full = 0x17 | (fake_rs1 << 7) | (fake_addr & 0xFFFFF000);

                    storeU32LE(buf, i, inst_full);
                    storeU32LE(buf, i + 4, fake_inst2);
                } else {
                    let addr: u32 = loadU32BE(buf, i + 4);
                    addr = addr -% @as(u32, @truncate(pos_ptr.* +% i));

                    const inst2_rs1: u32 = inst_full >> 27;
                    const inst2: u32 = (inst_full >> 12) | (addr << 20);
                    inst_full = 0x17 | (inst2_rs1 << 7) | ((addr +% 0x800) & 0xFFFFF000);

                    storeU32LE(buf, i, inst_full);
                    storeU32LE(buf, i + 4, inst2);
                }
            }

            i += 8;
        } else {
            i += 2;
        }
    }

    pos_ptr.* = pos_ptr.* +% i;
    return i;
}

// ============================================================================
// Stateful BcjFilter (src/filter/bcj.rs)
// ============================================================================

/// Stateful BCJ instruction filter supporting all 8 architectures.
pub struct BcjFilter {
    pub kind: BcjKind,
    pub start_offset: usize,
    pub pos: usize,
    pub prev_mask: u32,
    pub is_encoder: bool,
    pub bytes_processed: u64,

    /// Initializes a `BcjFilter` for `kind` at `start_offset` in encode or decode mode.
    pub static fn init(kind: BcjKind, start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter {
            kind: kind,
            start_offset: start_offset,
            pos: start_offset +% kind.startOffsetBias(),
            prev_mask: 0,
            is_encoder: is_encoder,
            bytes_processed: 0,
        };
    }

    /// Creates a new x86 BCJ filter.
    pub static fn newX86(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.X86, start_offset, is_encoder);
    }

    /// Creates a new ARM BCJ filter.
    pub static fn newArm(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.Arm, start_offset, is_encoder);
    }

    /// Creates a new ARM Thumb BCJ filter.
    pub static fn newArmThumb(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.ArmThumb, start_offset, is_encoder);
    }

    /// Creates a new ARM64 BCJ filter.
    pub static fn newArm64(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.Arm64, start_offset, is_encoder);
    }

    /// Creates a new IA-64 BCJ filter.
    pub static fn newIa64(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.Ia64, start_offset, is_encoder);
    }

    /// Creates a new PowerPC BCJ filter.
    pub static fn newPowerPc(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.PowerPc, start_offset, is_encoder);
    }

    /// Creates a new SPARC BCJ filter.
    pub static fn newSparc(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.Sparc, start_offset, is_encoder);
    }

    /// Creates a new RISC-V BCJ filter.
    pub static fn newRiscV(start_offset: usize, is_encoder: bool): BcjFilter {
        return BcjFilter.init(BcjKind.RiscV, start_offset, is_encoder);
    }

    /// Resets the filter back to its original `start_offset` and clears state.
    pub fn reset(*_) {
        _.pos = _.start_offset +% _.kind.startOffsetBias();
        _.prev_mask = 0;
        _.bytes_processed = 0;
    }

    /// Resets the filter to a new `start_offset` and clears state.
    pub fn resetWithOffset(*_, new_start_offset: usize) {
        _.start_offset = new_start_offset;
        _.pos = new_start_offset +% _.kind.startOffsetBias();
        _.prev_mask = 0;
        _.bytes_processed = 0;
    }

    /// Applies the architecture-specific BCJ filter in place on `buf`.
    /// Returns the number of settled bytes at the start of `buf`; any remaining
    /// tail bytes (`buf.len - settled`) must be retained and combined with the
    /// next input chunk (or emitted unchanged at EOF).
    pub fn code(*_, buf: []u8): usize {
        const processed = switch (_.kind) {
            BcjKind.X86 => bcjX86Code(buf, &_.pos, &_.prev_mask, _.is_encoder),
            BcjKind.Arm => bcjArmCode(buf, &_.pos, _.is_encoder),
            BcjKind.ArmThumb => bcjArmThumbCode(buf, &_.pos, _.is_encoder),
            BcjKind.Arm64 => bcjArm64Code(buf, &_.pos, _.is_encoder),
            BcjKind.Ia64 => bcjIa64Code(buf, &_.pos, _.is_encoder),
            BcjKind.PowerPc => bcjPpcCode(buf, &_.pos, _.is_encoder),
            BcjKind.Sparc => bcjSparcCode(buf, &_.pos, _.is_encoder),
            BcjKind.RiscV => bcjRiscVCode(buf, &_.pos, _.is_encoder),
        };
        _.bytes_processed += processed as u64;
        return processed;
    }

    /// Returns the total number of settled bytes filtered so far.
    pub fn totalProcessed(): u64 {
        return _.bytes_processed;
    }
}

// ============================================================================
// Sans-I/O StreamFilter (src/filter.rs)
// ============================================================================

/// Discriminator for `StreamFilter` backing implementation.
pub enum StreamFilterTag: u8 {
    Delta = 0,
    Bcj = 1,
}

/// A single sans-I/O in-place decoder filter for XZ filter chains
/// (`lzma_rust2::filter::StreamFilter`).
pub struct StreamFilter {
    pub tag: StreamFilterTag,
    pub delta: DeltaCoder,
    pub bcj: BcjFilter,
    pub held_back: usize,

    /// Creates a `StreamFilter` from a `FilterConfig` (decoding mode).
    /// Returns `UnsupportedFilter` if `config.filter_type == FilterType.Lzma2`.
    pub static fn init(config: FilterConfig): !StreamFilter {
        const prop: usize = config.property as usize;
        switch (config.filter_type) {
            FilterType.Delta => {
                const coder = try DeltaCoder.init(prop);
                return StreamFilter {
                    tag: StreamFilterTag.Delta,
                    delta: coder,
                    bcj: BcjFilter.newX86(0, false),
                    held_back: 0,
                };
            },
            FilterType.BcjX86 => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newX86(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjPpc => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newPowerPc(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjIa64 => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newIa64(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjArm => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newArm(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjArmThumb => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newArmThumb(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjSparc => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newSparc(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjArm64 => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newArm64(prop, false),
                    held_back: 0,
                };
            },
            FilterType.BcjRiscv => {
                return StreamFilter {
                    tag: StreamFilterTag.Bcj,
                    delta: DeltaCoder.initClamped(1),
                    bcj: BcjFilter.newRiscV(prop, false),
                    held_back: 0,
                };
            },
            FilterType.Lzma2 => {
                return LzmaErrorSet.UnsupportedFilter;
            },
        }
    }

    /// Decodes `buf` in place and returns how many bytes at its start are settled.
    /// Any remaining bytes (`buf.len - decoded`) are held back until more data
    /// arrives or `finish()` is called at EOF.
    pub fn decode(*_, buf: []u8): usize {
        const decoded: usize = switch (_.tag) {
            StreamFilterTag.Delta => blk: {
                _.delta.decodeInPlace(buf);
                break :blk buf.len;
            },
            StreamFilterTag.Bcj => _.bcj.code(buf),
        };
        _.held_back = buf.len - decoded;
        return decoded;
    }

    /// Returns how many trailing bytes from the last `decode` call are held back.
    pub fn heldBack(): usize {
        return _.held_back;
    }

    /// Settles all held-back bytes at the end of the stream.
    pub fn finish(*_) {
        _.held_back = 0;
    }

    /// Resets the underlying filter state and held-back counter.
    pub fn reset(*_) {
        switch (_.tag) {
            StreamFilterTag.Delta => _.delta.reset(),
            StreamFilterTag.Bcj => _.bcj.reset(),
        }
        _.held_back = 0;
    }
}

// ============================================================================
// BcjReader (src/filter/bcj.rs)
// ============================================================================

/// Streaming BCJ decoder over a byte slice (`lzma_rust2::filter::bcj::BcjReader`).
///
/// Uses a 4096-byte internal sliding buffer to handle cross-boundary instructions
/// identically to upstream `BcjReader<R>`.
pub struct BcjReader {
    pub input: []const u8,
    pub input_pos: usize,
    pub filter: BcjFilter,
    pub filter_buf: [BCJ_FILTER_BUF_SIZE]u8,
    pub buf_pos: usize,
    pub filtered: usize,
    pub unfiltered: usize,
    pub end_reached: bool,

    /// Creates a new `BcjReader` for `kind` at `start_offset`.
    pub static fn init(input: []const u8, kind: BcjKind, start_offset: usize): BcjReader {
        return BcjReader {
            input: input,
            input_pos: 0,
            filter: BcjFilter.init(kind, start_offset, false),
            filter_buf: [0; BCJ_FILTER_BUF_SIZE],
            buf_pos: 0,
            filtered: 0,
            unfiltered: 0,
            end_reached: false,
        };
    }

    /// Creates a new x86 `BcjReader`.
    pub static fn newX86(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.X86, start_offset);
    }

    /// Creates a new ARM `BcjReader`.
    pub static fn newArm(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.Arm, start_offset);
    }

    /// Creates a new ARM64 `BcjReader`.
    pub static fn newArm64(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.Arm64, start_offset);
    }

    /// Creates a new ARM Thumb `BcjReader`.
    pub static fn newArmThumb(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.ArmThumb, start_offset);
    }

    /// Creates a new PowerPC `BcjReader`.
    pub static fn newPowerPc(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.PowerPc, start_offset);
    }

    /// Creates a new SPARC `BcjReader`.
    pub static fn newSparc(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.Sparc, start_offset);
    }

    /// Creates a new IA-64 `BcjReader`.
    pub static fn newIa64(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.Ia64, start_offset);
    }

    /// Creates a new RISC-V `BcjReader`.
    pub static fn newRiscV(input: []const u8, start_offset: usize): BcjReader {
        return BcjReader.init(input, BcjKind.RiscV, start_offset);
    }

    /// Resets the reader with a new input slice while keeping the same kind/start_offset.
    pub fn reset(*_, new_input: []const u8) {
        _.input = new_input;
        _.input_pos = 0;
        _.filter.reset();
        _.buf_pos = 0;
        _.filtered = 0;
        _.unfiltered = 0;
        _.end_reached = false;
    }

    /// Returns true when all input and buffered bytes have been read out.
    pub fn isFinished(): bool {
        return _.end_reached and _.filtered == 0 and _.unfiltered == 0;
    }

    /// Returns the number of bytes remaining to be read from the underlying input
    /// plus any buffered bytes not yet delivered to the caller.
    pub fn remaining(): usize {
        const unread = if (_.input_pos < _.input.len) (_.input.len - _.input_pos) else 0;
        return unread + _.filtered + _.unfiltered;
    }

    /// Compacts the sliding window by moving pending bytes down to offset 0.
    fn compactBuffer(*_) {
        const keep = _.filtered + _.unfiltered;
        if (_.buf_pos > 0 and keep > 0) {
            let k: usize = 0;
            while (k < keep) {
                _.filter_buf[k] = _.filter_buf[_.buf_pos + k];
                k += 1;
            }
        }
        _.buf_pos = 0;
    }

    /// Reads up to `buf.len` BCJ-decoded bytes into `buf`. Returns 0 at EOF.
    pub fn read(*_, buf: []u8): usize {
        if (buf.len == 0) {
            return 0;
        }

        let len = buf.len;
        let off: usize = 0;
        let size: usize = 0;

        while (true) {
            // 1. Copy already-filtered bytes into caller's destination buffer.
            if (_.filtered > 0) {
                const copy_size = if (_.filtered < len) _.filtered else len;
                @memcpy(
                    buf[off..(off + copy_size)],
                    _.filter_buf[_.buf_pos..(_.buf_pos + copy_size)],
                );
                _.buf_pos += copy_size;
                _.filtered -= copy_size;
                off += copy_size;
                len -= copy_size;
                size += copy_size;
            }

            // 2. If the end of filter_buf was reached, slide pending bytes to index 0.
            if (_.buf_pos + _.filtered + _.unfiltered == BCJ_FILTER_BUF_SIZE) {
                _.compactBuffer();
            }

            if (len == 0 or _.end_reached) {
                return size;
            }

            // 3. Refill filter_buf from the underlying input slice.
            const start = _.buf_pos + _.filtered + _.unfiltered;
            const space = BCJ_FILTER_BUF_SIZE - start;
            const avail = if (_.input_pos < _.input.len) (_.input.len - _.input_pos) else 0;
            const in_size = if (space < avail) space else avail;

            if (in_size == 0) {
                // End of input: flush remaining unfiltered tail bytes as-is.
                _.end_reached = true;
                _.filtered = _.unfiltered;
                _.unfiltered = 0;
            } else {
                @memcpy(
                    _.filter_buf[start..(start + in_size)],
                    _.input[_.input_pos..(_.input_pos + in_size)],
                );
                _.input_pos += in_size;
                _.unfiltered += in_size;

                const slice_end = _.buf_pos + _.unfiltered;
                const settled = _.filter.code(_.filter_buf[_.buf_pos..slice_end]);
                _.filtered = settled;
                _.unfiltered -= settled;
            }
        }
    }

    /// Reads and decodes all remaining bytes into a newly allocated slice.
    pub fn readToEndAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        const total = _.remaining();
        const out = try unsafe { allocator.alloc(u8, total) };
        errdefer { unsafe { allocator.free(out); } }
        let filled: usize = 0;
        while (filled < total) {
            const n = _.read(out[filled..]);
            if (n == 0) break;
            filled += n;
        }
        if (filled == total) {
            return out;
        }
        const trimmed = try unsafe { allocator.alloc(u8, filled) };
        @memcpy(trimmed, out[0..filled]);
        unsafe { allocator.free(out); }
        return trimmed;
    }
}

// ============================================================================
// BcjWriter (src/filter/bcj.rs)
// ============================================================================

/// Streaming BCJ encoder writing into a growable byte buffer
/// (`lzma_rust2::filter::bcj::BcjWriter`).
pub struct BcjWriter {
    pub allocator: std.mem.Allocator,
    pub filter: BcjFilter,
    pub pending: std.ArrayList(u8),
    pub out: std.ArrayList(u8),
    pub finished: bool,
    pub bytes_written: u64,

    /// Creates a new `BcjWriter` for `kind` at `start_offset`.
    pub static fn init(allocator: std.mem.Allocator, kind: BcjKind, start_offset: usize): BcjWriter {
        return BcjWriter {
            allocator: allocator,
            filter: BcjFilter.init(kind, start_offset, true),
            pending: .empty,
            out: .empty,
            finished: false,
            bytes_written: 0,
        };
    }

    /// Creates a new x86 `BcjWriter`.
    pub static fn newX86(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.X86, start_offset);
    }

    /// Creates a new ARM `BcjWriter`.
    pub static fn newArm(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.Arm, start_offset);
    }

    /// Creates a new ARM64 `BcjWriter`.
    pub static fn newArm64(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.Arm64, start_offset);
    }

    /// Creates a new ARM Thumb `BcjWriter`.
    pub static fn newArmThumb(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.ArmThumb, start_offset);
    }

    /// Creates a new PowerPC `BcjWriter`.
    pub static fn newPowerPc(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.PowerPc, start_offset);
    }

    /// Creates a new SPARC `BcjWriter`.
    pub static fn newSparc(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.Sparc, start_offset);
    }

    /// Creates a new IA-64 `BcjWriter`.
    pub static fn newIa64(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.Ia64, start_offset);
    }

    /// Creates a new RISC-V `BcjWriter`.
    pub static fn newRiscV(allocator: std.mem.Allocator, start_offset: usize): BcjWriter {
        return BcjWriter.init(allocator, BcjKind.RiscV, start_offset);
    }

    /// Frees internal pending and output buffers.
    pub fn deinit(*_) {
        _.pending.deinit(_.allocator);
        _.out.deinit(_.allocator);
    }

    /// Resets the writer to its initial `start_offset`, retaining buffer capacities.
    pub fn reset(*_) {
        _.filter.reset();
        _.pending.clearRetainingCapacity();
        _.out.clearRetainingCapacity();
        _.finished = false;
        _.bytes_written = 0;
    }

    /// Appends `buf` to the pending window, filters all settled bytes into `out`,
    /// and retains any trailing bytes that may span an instruction boundary.
    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) {
            return LzmaErrorSet.InvalidInput;
        }
        if (buf.len == 0) {
            return 0;
        }

        try _.pending.appendSlice(_.allocator, buf);

        const filtered_size = _.filter.code(_.pending.items);
        if (filtered_size > 0) {
            try _.out.appendSlice(_.allocator, _.pending.items[0..filtered_size]);
        }

        const total_pending = _.pending.items.len;
        if (filtered_size < total_pending) {
            const rem = total_pending - filtered_size;
            let k: usize = 0;
            while (k < rem) {
                _.pending.items[k] = _.pending.items[filtered_size + k];
                k += 1;
            }
            _.pending.items.len = rem;
        } else {
            _.pending.clearRetainingCapacity();
        }

        _.bytes_written += buf.len as u64;
        return buf.len;
    }

    /// Writes all bytes in `buf` into the BCJ encoder.
    pub fn writeAll(*_, buf: []const u8): !void {
        * = try _.write(buf);
    }

    /// Flushes any remaining unprocessed tail bytes into `out` and marks finished.
    pub fn finish(*_): !void {
        if (_.finished) return;
        if (_.pending.items.len > 0) {
            try _.out.appendSlice(_.allocator, _.pending.items);
            _.pending.clearRetainingCapacity();
        }
        _.finished = true;
    }

    /// Returns a read-only slice of the encoded output produced so far.
    pub fn bytes(): []const u8 {
        return _.out.items;
    }

    /// Returns the number of held-back pending bytes awaiting more input or `finish()`.
    pub fn pendingLen(): usize {
        return _.pending.items.len;
    }

    /// Returns the total number of input bytes written so far.
    pub fn totalWritten(): u64 {
        return _.bytes_written;
    }

    /// Finishes encoding (if not already finished) and transfers ownership of the
    /// encoded byte buffer to the caller.
    pub fn toOwnedSlice(*_): ![]u8 {
        try _.finish();
        return try _.out.toOwnedSlice(_.allocator);
    }
}

// ============================================================================
// One-shot allocating encode / decode helpers
// ============================================================================

/// Encodes `src` with the specified BCJ architecture and `start_offset`.
/// Caller owns the returned slice.
pub fn bcjEncodeAlloc(
    allocator: std.mem.Allocator,
    kind: BcjKind,
    start_offset: usize,
    src: []const u8,
): ![]u8 {
    const out = try unsafe { allocator.alloc(u8, src.len) };
    errdefer { unsafe { allocator.free(out); } }
    if (src.len > 0) {
        @memcpy(out, src);
        let filter = BcjFilter.init(kind, start_offset, true);
        * = filter.code(out);
    }
    return out;
}

/// Decodes `src` with the specified BCJ architecture and `start_offset`.
/// Caller owns the returned slice.
pub fn bcjDecodeAlloc(
    allocator: std.mem.Allocator,
    kind: BcjKind,
    start_offset: usize,
    src: []const u8,
): ![]u8 {
    const out = try unsafe { allocator.alloc(u8, src.len) };
    errdefer { unsafe { allocator.free(out); } }
    if (src.len > 0) {
        @memcpy(out, src);
        let filter = BcjFilter.init(kind, start_offset, false);
        * = filter.code(out);
    }
    return out;
}

/// Applies BCJ encoding in place on `buf` and returns the number of settled bytes.
pub fn bcjEncodeInPlace(kind: BcjKind, start_offset: usize, buf: []u8): usize {
    let filter = BcjFilter.init(kind, start_offset, true);
    return filter.code(buf);
}

/// Applies BCJ decoding in place on `buf` and returns the number of settled bytes.
pub fn bcjDecodeInPlace(kind: BcjKind, start_offset: usize, buf: []u8): usize {
    let filter = BcjFilter.init(kind, start_offset, false);
    return filter.code(buf);
}

/// Encodes `src` through a chain of XZ `FilterConfig`s (excluding LZMA2) in order.
/// Caller owns the returned slice.
pub fn applyFilterChainEncodeAlloc(
    allocator: std.mem.Allocator,
    configs: []const FilterConfig,
    src: []const u8,
): ![]u8 {
    const buf = try unsafe { allocator.alloc(u8, src.len) };
    errdefer { unsafe { allocator.free(buf); } }
    if (src.len > 0) {
        @memcpy(buf, src);
    }

    let idx: usize = 0;
    while (idx < configs.len) {
        const cfg = configs[idx];
        try cfg.validate();
        switch (cfg.filter_type) {
            FilterType.Delta => {
                let coder = try DeltaCoder.init(cfg.property as usize);
                coder.encodeInPlace(buf);
            },
            FilterType.Lzma2 => {
                return LzmaErrorSet.UnsupportedFilter;
            },
            else => {
                if (kind := cfg.filter_type.toBcjKind()) {
                    let bcj = BcjFilter.init(kind, cfg.property as usize, true);
                    * = bcj.code(buf);
                } else {
                    return LzmaErrorSet.UnsupportedFilter;
                }
            },
        }
        idx += 1;
    }

    return buf;
}

/// Decodes `src` through a chain of XZ `FilterConfig`s (excluding LZMA2) in reverse order.
/// Caller owns the returned slice.
pub fn applyFilterChainDecodeAlloc(
    allocator: std.mem.Allocator,
    configs: []const FilterConfig,
    src: []const u8,
): ![]u8 {
    const buf = try unsafe { allocator.alloc(u8, src.len) };
    errdefer { unsafe { allocator.free(buf); } }
    if (src.len > 0) {
        @memcpy(buf, src);
    }

    let idx: usize = configs.len;
    while (idx > 0) {
        idx -= 1;
        const cfg = configs[idx];
        try cfg.validate();
        let sf = try StreamFilter.init(cfg);
        * = sf.decode(buf);
        sf.finish();
    }

    return buf;
}

export {
    BCJ_FILTER_BUF_SIZE,
    XZ_FILTER_ID_DELTA,
    XZ_FILTER_ID_X86,
    XZ_FILTER_ID_POWERPC,
    XZ_FILTER_ID_IA64,
    XZ_FILTER_ID_ARM,
    XZ_FILTER_ID_ARMTHUMB,
    XZ_FILTER_ID_SPARC,
    XZ_FILTER_ID_ARM64,
    XZ_FILTER_ID_RISCV,
    XZ_FILTER_ID_LZMA2,
    FilterType,
    FilterConfig,
    BcjKind,
    bcjX86Code,
    bcjArmCode,
    bcjArmThumbCode,
    bcjArm64Code,
    bcjIa64Code,
    bcjPpcCode,
    bcjSparcCode,
    bcjRiscVCode,
    BcjFilter,
    StreamFilterTag,
    StreamFilter,
    BcjReader,
    BcjWriter,
    bcjEncodeAlloc,
    bcjDecodeAlloc,
    bcjEncodeInPlace,
    bcjDecodeInPlace,
    applyFilterChainEncodeAlloc,
    applyFilterChainDecodeAlloc,
};
