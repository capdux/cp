// Linear algebra, cross-correlation, AR row extraction, and block noise statistics
// mirroring `crates.io/av1-grain@0.5.0/src/diff/solver/util.rs`.

const std = @import("std");

/// Solves the linear system `A * x = b` of dimension `n x n` using Gaussian elimination
/// with partial pivoting. Returns `true` on success, `false` if singular.
pub fn linsolve(n: usize, a: []f64, stride: usize, b: []f64, x: []f64): bool {
    // Forward elimination with partial pivoting
    let k: usize = 0;
    while (k < n) {
        let max_row: usize = k;
        let max_val: f64 = @abs(a[k * stride + k]);
        let i: usize = k + 1;
        while (i < n) {
            const v = @abs(a[i * stride + k]);
            if (v > max_val) {
                max_val = v;
                max_row = i;
            }
            i += 1;
        }
        if (max_val < 1.0e-12) return false;

        if (max_row != k) {
            let j: usize = k;
            while (j < n) {
                const tmp = a[k * stride + j];
                a[k * stride + j] = a[max_row * stride + j];
                a[max_row * stride + j] = tmp;
                j += 1;
            }
            const tmp_b = b[k];
            b[k] = b[max_row];
            b[max_row] = tmp_b;
        }

        const pivot = a[k * stride + k];
        let row: usize = k + 1;
        while (row < n) {
            const factor = a[row * stride + k] / pivot;
            a[row * stride + k] = 0.0;
            let col: usize = k + 1;
            while (col < n) {
                a[row * stride + col] -= factor * a[k * stride + col];
                col += 1;
            }
            b[row] -= factor * b[k];
            row += 1;
        }
        k += 1;
    }

    // Back substitution
    let r: usize = n;
    while (r > 0) {
        r -= 1;
        let sum: f64 = b[r];
        let c: usize = r + 1;
        while (c < n) {
            sum -= a[r * stride + c] * x[c];
            c += 1;
        }
        const diag = a[r * stride + r];
        if (@abs(diag) < 1.0e-12) return false;
        x[r] = sum / diag;
    }
    return true;
}

/// Matrix multiplication `res = m1 * m2` where `m1` is `(m1_rows x m1_cols)` and `m2` is `(m1_cols x m2_cols)`.
pub fn multiplyMat(
    m1: []const f64,
    m2: []const f64,
    res: []f64,
    m1_rows: usize,
    inner_dim: usize,
    m2_cols: usize,
) {
    let row: usize = 0;
    while (row < m1_rows) {
        let col: usize = 0;
        while (col < m2_cols) {
            let sum: f64 = 0.0;
            let inner: usize = 0;
            while (inner < inner_dim) {
                sum += m1[row * inner_dim + inner] * m2[inner * m2_cols + col];
                inner += 1;
            }
            res[row * m2_cols + col] = sum;
            col += 1;
        }
        row += 1;
    }
}

/// Normalized cross-correlation between two vectors `a` and `b` of length `n`.
pub fn normalizedCrossCorrelation(a: []const f64, b: []const f64, n: usize): f64 {
    let c: f64 = 0.0;
    let a_len: f64 = 0.0;
    let b_len: f64 = 0.0;
    let i: usize = 0;
    while (i < n) {
        a_len += a[i] * a[i];
        b_len += b[i] * b[i];
        c += a[i] * b[i];
        i += 1;
    }
    const denom = @sqrt(a_len * b_len);
    if (denom < 1.0e-12) return 0.0;
    return c / denom;
}

/// 2D coordinate offset `(dx, dy)` for autoregressive neighborhood sampling.
pub struct ArCoord {
    pub dx: isize,
    pub dy: isize,
}

/// Build the causal AR neighborhood coordinates for `lag` (`0..=3`).
/// Total coordinates = `2 * lag * (lag + 1)` (0, 4, 12, or 24).
pub fn buildArCoords(lag: usize, out: *[24]ArCoord): usize {
    let n: usize = 0;
    const ilag: isize = @as(isize, @intCast(lag));
    let dy: isize = -ilag;
    while (dy <= 0) {
        let dx: isize = -ilag;
        while (dx <= ilag) {
            if (dy == 0 and dx >= 0) break;
            if (n < 24) {
                out[n] = ArCoord { dx: dx, dy: dy };
                n += 1;
            }
            dx += 1;
        }
        dy += 1;
    }
    return n;
}

/// Extract a row of causal AR residual differences `(source - denoised)` around `(x, y)`
/// into `buffer[0..n_coords]`, returning the center pixel difference.
pub fn extractArRow(
    coords: []const ArCoord,
    source: []const u8,
    denoised: []const u8,
    stride: usize,
    x: usize,
    y: usize,
    buffer: []f64,
): f64 {
    let i: usize = 0;
    while (i < coords.len) {
        const nx: usize = @as(usize, @intCast(@as(isize, @intCast(x)) + coords[i].dx));
        const ny: usize = @as(usize, @intCast(@as(isize, @intCast(y)) + coords[i].dy));
        const idx = ny * stride + nx;
        buffer[i] = @as(f64, @floatFromInt(source[idx])) - @as(f64, @floatFromInt(denoised[idx]));
        i += 1;
    }
    const center = y * stride + x;
    return @as(f64, @floatFromInt(source[center])) - @as(f64, @floatFromInt(denoised[center]));
}

/// Compute mean pixel value inside a `(block_w x block_h)` block starting at `(x_off, y_off)`.
pub fn getBlockMean(
    data: []const u8,
    stride: usize,
    x_off: usize,
    y_off: usize,
    block_w: usize,
    block_h: usize,
): f64 {
    if (block_w == 0 or block_h == 0) return 0.0;
    let sum: f64 = 0.0;
    let y: usize = 0;
    while (y < block_h) {
        const row = (y_off + y) * stride + x_off;
        let x: usize = 0;
        while (x < block_w) {
            sum += @as(f64, @floatFromInt(data[row + x]));
            x += 1;
        }
        y += 1;
    }
    return sum / @as(f64, @floatFromInt(block_w * block_h));
}

/// Compute noise variance of `(source - denoised)` inside a `(block_w x block_h)` block.
pub fn getNoiseVar(
    source: []const u8,
    denoised: []const u8,
    stride: usize,
    x_off: usize,
    y_off: usize,
    block_w: usize,
    block_h: usize,
): f64 {
    const n = block_w * block_h;
    if (n == 0) return 0.0;
    let sum: f64 = 0.0;
    let sum_sq: f64 = 0.0;
    let y: usize = 0;
    while (y < block_h) {
        const row = (y_off + y) * stride + x_off;
        let x: usize = 0;
        while (x < block_w) {
            const diff: f64 = @as(f64, @floatFromInt(source[row + x])) - @as(f64, @floatFromInt(denoised[row + x]));
            sum += diff;
            sum_sq += diff * diff;
            x += 1;
        }
        y += 1;
    }
    const nf: f64 = @as(f64, @floatFromInt(n));
    const mean = sum / nf;
    const var_val = (sum_sq / nf) - (mean * mean);
    return if (var_val < 0.0) 0.0 else var_val;
}
