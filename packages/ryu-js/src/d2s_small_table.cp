// Compact small-table power-of-5 computation for Ryū (`small` feature).
// Ported 1:1 from `ryu-js@1.0.4/src/d2s_small_table.rs` (Ulf Adams, Apache-2.0 OR BSL-1.0).

const std = @import("std");
import { pow5bits } from "./common.cp";
import { Pow5Pair } from "./d2s_full_table.cp";

/// Compact table of inverse powers of 5 spaced every 26 exponents.
pub const DOUBLE_POW5_INV_SPLIT2: [15]Pow5Pair = [
    Pow5Pair { lo: 1, hi: 2305843009213693952 },
    Pow5Pair { lo: 5955668970331000884, hi: 1784059615882449851 },
    Pow5Pair { lo: 8982663654677661702, hi: 1380349269358112757 },
    Pow5Pair { lo: 7286864317269821294, hi: 2135987035920910082 },
    Pow5Pair { lo: 7005857020398200553, hi: 1652639921975621497 },
    Pow5Pair { lo: 17965325103354776697, hi: 1278668206209430417 },
    Pow5Pair { lo: 8928596168509315048, hi: 1978643211784836272 },
    Pow5Pair { lo: 10075671573058298858, hi: 1530901034580419511 },
    Pow5Pair { lo: 597001226353042382, hi: 1184477304306571148 },
    Pow5Pair { lo: 1527430471115325346, hi: 1832889850782397517 },
    Pow5Pair { lo: 12533209867169019542, hi: 1418129833677084982 },
    Pow5Pair { lo: 5577825024675947042, hi: 2194449627517475473 },
    Pow5Pair { lo: 11006974540203867551, hi: 1697873161311732311 },
    Pow5Pair { lo: 10313493231639821582, hi: 1313665730009899186 },
    Pow5Pair { lo: 12701016819766672773, hi: 2032799256770390445 },
];

/// Bit-packed 2-bit rounding correction offsets for `computeInvPow5`.
pub const POW5_INV_OFFSETS: [19]u32 = [
    0x54544554, 0x04055545, 0x10041000, 0x00400414, 0x40010000, 0x41155555, 0x00000454, 0x00010044,
    0x40000000, 0x44000041, 0x50454450, 0x55550054, 0x51655554, 0x40004000, 0x01000001, 0x00010500,
    0x51515411, 0x05555554, 0x00000000,
];

/// Compact table of forward powers of 5 spaced every 26 exponents.
pub const DOUBLE_POW5_SPLIT2: [13]Pow5Pair = [
    Pow5Pair { lo: 0, hi: 1152921504606846976 },
    Pow5Pair { lo: 0, hi: 1490116119384765625 },
    Pow5Pair { lo: 1032610780636961552, hi: 1925929944387235853 },
    Pow5Pair { lo: 7910200175544436838, hi: 1244603055572228341 },
    Pow5Pair { lo: 16941905809032713930, hi: 1608611746708759036 },
    Pow5Pair { lo: 13024893955298202172, hi: 2079081953128979843 },
    Pow5Pair { lo: 6607496772837067824, hi: 1343575221513417750 },
    Pow5Pair { lo: 17332926989895652603, hi: 1736530273035216783 },
    Pow5Pair { lo: 13037379183483547984, hi: 2244412773384604712 },
    Pow5Pair { lo: 1605989338741628675, hi: 1450417759929778918 },
    Pow5Pair { lo: 9630225068416591280, hi: 1874621017369538693 },
    Pow5Pair { lo: 665883850346957067, hi: 1211445438634777304 },
    Pow5Pair { lo: 14931890668723713708, hi: 1565756531257009982 },
];

/// Bit-packed 2-bit rounding correction offsets for `computePow5`.
pub const POW5_OFFSETS: [21]u32 = [
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x40000000, 0x59695995, 0x55545555, 0x56555515,
    0x41150504, 0x40555410, 0x44555145, 0x44504540, 0x45555550, 0x40004000, 0x96440440, 0x55565565,
    0x54454045, 0x40154151, 0x55559155, 0x51405555, 0x00000105,
];

/// Exact values of `5^0` through `5^25`.
pub const DOUBLE_POW5_TABLE: [26]u64 = [
    1,
    5,
    25,
    125,
    625,
    3125,
    15625,
    78125,
    390625,
    1953125,
    9765625,
    48828125,
    244140625,
    1220703125,
    6103515625,
    30517578125,
    152587890625,
    762939453125,
    3814697265625,
    19073486328125,
    95367431640625,
    476837158203125,
    2384185791015625,
    11920928955078125,
    59604644775390625,
    298023223876953125,
];

/// Computes `5^i` in the 128-bit split form required by Ryū using the compact table.
pub fn computePow5(i: u32): Pow5Pair {
    const table_len: u32 = 26;
    const base = i / table_len;
    const base2 = base * table_len;
    const offset = i - base2;
    std.debug.assert(base < 13);
    const mul = DOUBLE_POW5_SPLIT2[@as(usize, @intCast(base))];
    if (offset == 0) {
        return mul;
    }
    std.debug.assert(offset < table_len);
    const m = DOUBLE_POW5_TABLE[@as(usize, @intCast(offset))];
    const b0: u128 = @as(u128, m) * @as(u128, mul.lo);
    const b2: u128 = @as(u128, m) * @as(u128, mul.hi);
    const delta = pow5bits(@as(i32, @intCast(i))) - pow5bits(@as(i32, @intCast(base2)));
    std.debug.assert(i / 16 < 21);
    const off_word = POW5_OFFSETS[@as(usize, @intCast(i / 16))];
    const off_shift: u5 = @as(u5, @intCast((i % 16) << 1));
    const corr: u128 = @as(u128, (off_word >> off_shift) & 3);
    const d_sh: u7 = @as(u7, @intCast(delta));
    const l_sh: u7 = @as(u7, @intCast(64 - delta));
    const shifted_sum: u128 = (b0 >> d_sh) + (b2 << l_sh) + corr;
    return Pow5Pair {
        lo: @as(u64, @truncate(shifted_sum)),
        hi: @as(u64, @truncate(shifted_sum >> 64)),
    };
}

/// Computes `5^-i` in the 128-bit split form required by Ryū using the compact table.
pub fn computeInvPow5(i: u32): Pow5Pair {
    const table_len: u32 = 26;
    const base = (i + table_len - 1) / table_len;
    const base2 = base * table_len;
    const offset = base2 - i;
    std.debug.assert(base < 15);
    const mul = DOUBLE_POW5_INV_SPLIT2[@as(usize, @intCast(base))];
    if (offset == 0) {
        return mul;
    }
    std.debug.assert(offset < table_len);
    const m = DOUBLE_POW5_TABLE[@as(usize, @intCast(offset))];
    const b0: u128 = @as(u128, m) * @as(u128, mul.lo - 1);
    const b2: u128 = @as(u128, m) * @as(u128, mul.hi);
    const delta = pow5bits(@as(i32, @intCast(base2))) - pow5bits(@as(i32, @intCast(i)));
    std.debug.assert(base < 19);
    const off_word = POW5_INV_OFFSETS[@as(usize, @intCast(i / 16))];
    const off_shift: u5 = @as(u5, @intCast((i % 16) << 1));
    const corr: u128 = @as(u128, (off_word >> off_shift) & 3);
    const d_sh: u7 = @as(u7, @intCast(delta));
    const l_sh: u7 = @as(u7, @intCast(64 - delta));
    const shifted_sum: u128 = ((b0 >> d_sh) + (b2 << l_sh)) + 1 + corr;
    return Pow5Pair {
        lo: @as(u64, @truncate(shifted_sum)),
        hi: @as(u64, @truncate(shifted_sum >> 64)),
    };
}
