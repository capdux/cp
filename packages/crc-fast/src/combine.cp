// Generalized GF(2) CRC combination (Mark Adler's algorithm)
// 1:1 port of crates.io/crc-fast@1.10.0 src/combine.rs

import { CrcParams } from "./consts.cp";

fn gf2MatrixTimes(mat: *const [64]u64, vec_in: u64): u64 {
    let vec = vec_in;
    let sum: u64 = 0;
    let idx: usize = 0;
    while (vec > 0) {
        if ((vec & 1) == 1) {
            sum ^= mat[idx];
        }
        vec >>= 1;
        idx += 1;
    }
    return sum;
}

fn gf2MatrixSquare(square: *[64]u64, mat: *const [64]u64) {
    let n: usize = 0;
    while (n < 64) : (n += 1) {
        square[n] = gf2MatrixTimes(mat, mat[n]);
    }
}

fn bitReverse64(forward_in: u64): u64 {
    let forward = forward_in;
    let reversed: u64 = 0;
    let i: usize = 0;
    while (i < 64) : (i += 1) {
        reversed <<= 1;
        reversed |= forward & 1;
        forward >>= 1;
    }
    return reversed;
}

fn reflectPoly(poly: u64, width: u32): u64 {
    const reversed = bitReverse64(poly);
    const shift: u6 = @intCast(64 - width);
    const shifted = reversed >> shift;
    const mask: u64 = if (width == 64) 0xffff_ffff_ffff_ffff else ((@as(u64, 1) << @as(u6, @intCast(width))) - 1);
    return shifted & mask;
}

/// Combines the CRCs of two consecutive byte sequences (`crc1` followed by `crc2` of length `len2`)
/// into the CRC of their concatenation.
pub fn combineChecksums(crc1_in: u64, crc2: u64, len2_in: u64, params: CrcParams): u64 {
    if (len2_in == 0) return crc1_in;

    let crc1 = crc1_in ^ params.init_algorithm ^ params.xorout;
    let len2 = len2_in;

    let even: [64]u64 = undefined;
    let odd: [64]u64 = undefined;
    @memset(&even, 0);
    @memset(&odd, 0);

    if (params.refin && params.refout) {
        odd[0] = reflectPoly(params.poly, @as(u32, params.width));
        let col: u64 = 1;
        let n: usize = 1;
        while (n < @as(usize, params.width)) : (n += 1) {
            odd[n] = col;
            col <<= 1;
        }
    } else {
        let col: u64 = 2;
        let n: usize = 0;
        while (n + 1 < @as(usize, params.width)) : (n += 1) {
            odd[n] = col;
            col <<= 1;
        }
        odd[@as(usize, params.width) - 1] = params.poly;
    }

    gf2MatrixSquare(&even, &odd);
    gf2MatrixSquare(&odd, &even);

    while (true) {
        gf2MatrixSquare(&even, &odd);
        if ((len2 & 1) == 1) {
            crc1 = gf2MatrixTimes(&even, crc1);
        }
        len2 >>= 1;
        if (len2 == 0) break;

        gf2MatrixSquare(&odd, &even);
        if ((len2 & 1) == 1) {
            crc1 = gf2MatrixTimes(&odd, crc1);
        }
        len2 >>= 1;
        if (len2 == 0) break;
    }

    return crc1 ^ crc2;
}
