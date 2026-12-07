// Fast mantissa digit-pair emission helpers.
// Ported 1:1 from `ryu-js@1.0.4/src/pretty/mantissa.rs`.

import { DIGIT_TABLE } from "./digit_table.cp";

/// Write a 64-bit decimal mantissa backwards ending at `result[end_pos]` (exclusive).
pub fn writeMantissaLong(initial_output: u64, result: []u8, end_pos: usize) {
    let output = initial_output;
    let p = end_pos;
    if ((output >> 32) != 0) {
        // One 64-bit division to split off the lower 8 decimal digits.
        let output2: u32 = @as(u32, @intCast(output - 100000000 * (output / 100000000)));
        output /= 100000000;

        const c = output2 % 10000;
        output2 /= 10000;
        const d = output2 % 10000;
        const c0 = @as(usize, @intCast((c % 100) << 1));
        const c1 = @as(usize, @intCast((c / 100) << 1));
        const d0 = @as(usize, @intCast((d % 100) << 1));
        const d1 = @as(usize, @intCast((d / 100) << 1));
        result[p - 2] = DIGIT_TABLE[c0];
        result[p - 1] = DIGIT_TABLE[c0 + 1];
        result[p - 4] = DIGIT_TABLE[c1];
        result[p - 3] = DIGIT_TABLE[c1 + 1];
        result[p - 6] = DIGIT_TABLE[d0];
        result[p - 5] = DIGIT_TABLE[d0 + 1];
        result[p - 8] = DIGIT_TABLE[d1];
        result[p - 7] = DIGIT_TABLE[d1 + 1];
        p -= 8;
    }
    writeMantissa(@as(u32, @intCast(output)), result, p);
}

/// Write a 32-bit decimal mantissa backwards ending at `result[end_pos]` (exclusive).
pub fn writeMantissa(initial_output: u32, result: []u8, end_pos: usize) {
    let output = initial_output;
    let p = end_pos;
    while (output >= 10000) {
        const c = output - 10000 * (output / 10000);
        output /= 10000;
        const c0 = @as(usize, @intCast((c % 100) << 1));
        const c1 = @as(usize, @intCast((c / 100) << 1));
        result[p - 2] = DIGIT_TABLE[c0];
        result[p - 1] = DIGIT_TABLE[c0 + 1];
        result[p - 4] = DIGIT_TABLE[c1];
        result[p - 3] = DIGIT_TABLE[c1 + 1];
        p -= 4;
    }
    if (output >= 100) {
        const c = @as(usize, @intCast((output % 100) << 1));
        output /= 100;
        result[p - 2] = DIGIT_TABLE[c];
        result[p - 1] = DIGIT_TABLE[c + 1];
        p -= 2;
    }
    if (output >= 10) {
        const c = @as(usize, @intCast(output << 1));
        result[p - 2] = DIGIT_TABLE[c];
        result[p - 1] = DIGIT_TABLE[c + 1];
    } else {
        result[p - 1] = '0' + @as(u8, @intCast(output));
    }
}
