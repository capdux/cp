// Exponent formatting helpers for ECMAScript scientific notation (`e+NN` / `e-NNN`).
// Ported 1:1 from `ryu-js@1.0.4/src/pretty/exponent.rs`.

const std = @import("std");
import { DIGIT_TABLE } from "./digit_table.cp";

/// Write a signed exponent with up to 3 decimal digits (`-999..=999`) at `result[pos..]`.
/// Returns the number of bytes written (`2`, `3`, or `4`).
pub fn writeExponent3(initial_k: i64, result: []u8, pos: usize): usize {
    let k = initial_k;
    let p = pos;
    if (k < 0) {
        result[p] = '-';
        p += 1;
        k = -k;
    } else {
        result[p] = '+';
        p += 1;
    }

    std.debug.assert(k < 1000);
    if (k >= 100) {
        result[p] = '0' + @as(u8, @intCast(@divTrunc(k, 100)));
        k = @rem(k, 100);
        const d_idx = @as(usize, @intCast(k * 2));
        result[p + 1] = DIGIT_TABLE[d_idx];
        result[p + 2] = DIGIT_TABLE[d_idx + 1];
        return 4;
    } else if (k >= 10) {
        const d_idx = @as(usize, @intCast(k * 2));
        result[p] = DIGIT_TABLE[d_idx];
        result[p + 1] = DIGIT_TABLE[d_idx + 1];
        return 3;
    } else {
        result[p] = '0' + @as(u8, @intCast(k));
        return 2;
    }
}

/// Write a signed exponent with up to 2 decimal digits (`-99..=99`) at `result[pos..]`.
/// Returns the number of bytes written (`2` or `3`).
pub fn writeExponent2(initial_k: i64, result: []u8, pos: usize): usize {
    let k = initial_k;
    let p = pos;
    if (k < 0) {
        result[p] = '-';
        p += 1;
        k = -k;
    } else {
        result[p] = '+';
        p += 1;
    }

    std.debug.assert(k < 100);
    if (k >= 10) {
        const d_idx = @as(usize, @intCast(k * 2));
        result[p] = DIGIT_TABLE[d_idx];
        result[p + 1] = DIGIT_TABLE[d_idx + 1];
        return 3;
    } else {
        result[p] = '0' + @as(u8, @intCast(k));
        return 2;
    }
}
