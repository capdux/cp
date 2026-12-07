// In-place 2D flat-slice transposition using Catanzaro-Keller-Garland decomposition.
// Ported 1:1 from Rust `transpose` 0.2.3 (`src/in_place.rs`), reusing `num-integer` and `strength-reduce`.

const std = @import("std");
import { gcdU64 } from "num-integer";
import { StrengthReducedUsize } from "strength-reduce";
import { TransposeError } from "./out_of_place.cp";

/// Computes the modular multiplicative inverse of `a` modulo `n` via a modified
/// extended Euclidean algorithm (only the `t` coefficient is tracked).
pub fn multiplicativeInverse(a: usize, n: usize): usize {
    let t: usize = 0;
    let t_new: usize = 1;

    let r: usize = n;
    let r_new: usize = a;

    while (r_new > 0) {
        const quotient = r / r_new;

        const r_next = r - quotient * r_new;
        r = r_new;
        r_new = r_next;

        // `t` may underflow below zero; wrap modulo `n` as `n - (t_subtract - t) % n`.
        const t_subtract = quotient * t_new;
        const t_next = if (t_subtract < t) t - t_subtract else n - (t_subtract - t) % n;
        t = t_new;
        t_new = t_next;
    }

    return t;
}

/// Checked in-place transpose returning an error if dimensions overflow or buffer/scratch lengths mismatch.
/// Requires `scratch.len == @max(width, height)`.
pub fn transposeInplaceChecked(
    comptime T: type,
    buffer: []T,
    scratch: []T,
    width: usize,
    height: usize,
): TransposeError!void {
    const prod = @mulWithOverflow(width, height);
    if (prod[1] != 0) return TransposeError.DimensionOverflow;
    if (buffer.len != prod[0]) return TransposeError.InputLengthMismatch;
    if (scratch.len != @max(width, height)) return TransposeError.ScratchLengthMismatch;

    transposeInplaceImpl(T, buffer, scratch, width, height);
}

/// Transpose the flattened row-major 2D `buffer` in place using `scratch` of length `max(width, height)`.
/// Asserts that `buffer.len == width * height` and `scratch.len == @max(width, height)`.
pub fn transposeInplace(comptime T: type, buffer: []T, scratch: []T, width: usize, height: usize) {
    const prod = @mulWithOverflow(width, height);
    std.debug.assert(prod[1] == 0);
    std.debug.assert(prod[0] == buffer.len);
    std.debug.assert(@max(width, height) == scratch.len);

    transposeInplaceImpl(T, buffer, scratch, width, height);
}

fn transposeInplaceImpl(comptime T: type, buffer: []T, scratch: []T, width: usize, height: usize) {
    if (width <= 1 || height <= 1) {
        return;
    }

    const gcd_val: usize = @intCast(gcdU64(@intCast(width), @intCast(height)));
    const gcd = StrengthReducedUsize.new(gcd_val);
    const a = StrengthReducedUsize.new(height / gcd_val);
    const b = StrengthReducedUsize.new(width / gcd_val);
    const a_inverse = multiplicativeInverse(a.get(), b.get());
    const strength_reduced_height = StrengthReducedUsize.new(height);

    // Step 1: Pre-permute columns when gcd(width, height) > 1.
    if (gcd.get() > 1) {
        for (x of 0..width) {
            const column_offset = strength_reduced_height.rem(b.div(x));
            const wrapping_point = height - column_offset;

            // Wrapped rotation: right half then left half.
            for (y of 0..wrapping_point) {
                scratch[y] = buffer[x + (y + column_offset) * width];
            }
            for (y of wrapping_point..height) {
                scratch[y] = buffer[x + (y + column_offset - height) * width];
            }

            // Copy rotated data back into the column.
            for (y of 0..height) {
                buffer[x + y * width] = scratch[y];
            }
        }
    }

    // Step 2: Permute each row.
    let row_scratch = scratch[0..width];
    for (y of 0..height) {
        const row_offset = y * width;
        let row = buffer[row_offset .. row_offset + width];
        for (x of 0..width) {
            const x_mod_gcd = gcd.rem(x);
            const helper_val = if (y <= height + x_mod_gcd - gcd.get())
                x + y * (width - 1)
            else
                x + y * (width - 1) + height;
            const dr = StrengthReducedUsize.divRem(helper_val, gcd);

            const gather_x = b.rem(a_inverse * dr.quotient) + b.get() * dr.remainder;
            row_scratch[x] = row[gather_x];
        }
        @memcpy(row, row_scratch);
    }

    // Step 3: Post-permute and shuffle columns.
    for (x of 0..width) {
        const column_offset = strength_reduced_height.rem(x);
        const wrapping_point = height - column_offset;

        for (y of 0..wrapping_point) {
            scratch[y] = buffer[x + (y + column_offset) * width];
        }
        for (y of wrapping_point..height) {
            scratch[y] = buffer[x + (y + column_offset - height) * width];
        }

        // Copy data back to the buffer with column shuffle.
        for (y of 0..height) {
            const shuffled_y = strength_reduced_height.rem(y * width - a.div(y));
            buffer[x + y * width] = scratch[shuffled_y];
        }
    }
}
