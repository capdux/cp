// Flat-block detector, normal equation solver, piecewise-linear noise strength solver,
// and autoregressive film grain noise model mirroring `crates.io/av1-grain@0.5.0/src/diff/solver.rs`.

const std = @import("std");
import {
    NUM_Y_POINTS,
    NUM_UV_POINTS,
    NUM_Y_COEFFS,
    NUM_UV_COEFFS,
    DEFAULT_GRAIN_SEED,
    ScalingPoint,
    ScalingPointsY,
    ScalingPointsUv,
    ArCoeffsY,
    ArCoeffsUv,
    GrainTableSegment,
    PlaneU8,
    FrameU8,
} from "./types.cp";
import {
    ArCoord,
    buildArCoords,
    linsolve,
    multiplyMat,
    normalizedCrossCorrelation,
    extractArRow,
    getBlockMean,
    getNoiseVar,
} from "./solver_util.cp";

pub const BLOCK_SIZE: usize = 32;
pub const BLOCK_SIZE_SQUARED: usize = BLOCK_SIZE * BLOCK_SIZE;
pub const LOW_POLY_NUM_PARAMS: usize = 3;
pub const NOISE_MODEL_LAG: usize = 3;
pub const BLOCK_NORMALIZATION: f64 = 255.0;

/// Status returned by `NoiseModel.update` indicating whether grain statistics changed significantly.
pub enum NoiseStatus {
    Ok,
    DifferentType,
    Error,
}

/// Pair of `(block_index, flatness_score)` used during flat-block selection.
pub struct IndexAndScore {
    pub index: usize,
    pub score: f64,
}

/// Normal-equation accumulator `A * x = b` of size `n x n` (up to `MAX_EQ_DIM = 25`).
pub const MAX_EQ_DIM: usize = 25;

pub struct EquationSystem {
    pub n: usize,
    pub a: [625]f64, // 25 * 25
    pub b: [25]f64,
    pub x: [25]f64,

    pub static fn new(n: usize): EquationSystem {
        std.debug.assert(n <= MAX_EQ_DIM);
        return EquationSystem {
            n: n,
            a: std.mem.zeroes([625]f64),
            b: std.mem.zeroes([25]f64),
            x: std.mem.zeroes([25]f64),
        };
    }

    pub fn clear(*_) {
        @memset(&_.a, 0.0);
        @memset(&_.b, 0.0);
        @memset(&_.x, 0.0);
    }

    /// Accumulate an outer product `row^T * row` into `A` and `row * rhs` into `b`.
    pub fn addRow(*_, row: []const f64, rhs: f64) {
        let i: usize = 0;
        while (i < _.n) {
            const ri = row[i];
            _.b[i] += ri * rhs;
            let j: usize = i;
            while (j < _.n) {
                _.a[i * _.n + j] += ri * row[j];
                j += 1;
            }
            i += 1;
        }
    }

    /// Mirror upper triangle into lower triangle and solve `A * x = b`.
    pub fn solve(*_): bool {
        let a_copy: [625]f64 = undefined;
        let b_copy: [25]f64 = undefined;
        let i: usize = 0;
        while (i < _.n) {
            b_copy[i] = _.b[i];
            let j: usize = i;
            while (j < _.n) {
                const v = _.a[i * _.n + j];
                a_copy[i * _.n + j] = v;
                a_copy[j * _.n + i] = v;
                j += 1;
            }
            i += 1;
        }
        return linsolve(_.n, a_copy[0..(_.n * _.n)], _.n, b_copy[0.._.n], _.x[0.._.n]);
    }

    /// Add another `EquationSystem`'s normal matrix and RHS vector into `self`.
    pub fn addFrom(*_, other: *const EquationSystem) {
        std.debug.assert(_.n == other.n);
        let i: usize = 0;
        while (i < _.n * _.n) {
            _.a[i] += other.a[i];
            i += 1;
        }
        let j: usize = 0;
        while (j < _.n) {
            _.b[j] += other.b[j];
            j += 1;
        }
    }

    pub fn copyFrom(*_, other: *const EquationSystem) {
        _.n = other.n;
        @memcpy(&_.a, &other.a);
        @memcpy(&_.b, &other.b);
        @memcpy(&_.x, &other.x);
    }
}

/// Piecewise-linear lookup table for evaluating noise standard deviation vs intensity.
pub struct NoiseStrengthLut {
    pub points: [14][2]f64,
    pub len: usize,

    pub static fn empty(): NoiseStrengthLut {
        return NoiseStrengthLut { points: std.mem.zeroes([14][2]f64), len: 0 };
    }

    pub fn push(*_, x: f64, y: f64) {
        if (_.len < NUM_Y_POINTS) {
            _.points[_.len][0] = x;
            _.points[_.len][1] = y;
            _.len += 1;
        }
    }

    /// Evaluate the piecewise-linear curve at `x`, clamping outside `[points[0].x, points[len-1].x]`.
    pub fn eval(x: f64): f64 {
        if (_.len == 0) return 0.0;
        if (_.len == 1 or x <= _.points[0][0]) return _.points[0][1];
        if (x >= _.points[_.len - 1][0]) return _.points[_.len - 1][1];
        let i: usize = 0;
        while (i + 1 < _.len) {
            const x0 = _.points[i][0];
            const x1 = _.points[i + 1][0];
            if (x >= x0 and x <= x1) {
                const dx = x1 - x0;
                if (dx <= 1.0e-12) return _.points[i][1];
                const t = (x - x0) / dx;
                return _.points[i][1] + t * (_.points[i + 1][1] - _.points[i][1]);
            }
            i += 1;
        }
        return _.points[_.len - 1][1];
    }
}

/// Result of `FlatBlockFinder.run`: boolean mask of flat 32x32 blocks and count of flat blocks.
pub struct FlatBlockResult {
    pub flat_blocks: []u8,
    pub num_flat_blocks: usize,
    pub num_blocks_w: usize,
    pub num_blocks_h: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.flat_blocks.len > 0) {
            unsafe { alloc.free(_.flat_blocks); }
            _.flat_blocks = _.flat_blocks[0..0];
        }
    }
}

/// Detects texture-free (flat) 32x32 luma blocks via linear plane removal and directional gradient scoring.
/// Mirrors `av1_grain::diff::solver::FlatBlockFinder`.
pub struct FlatBlockFinder {
    pub block_size: usize,
    pub normalization: f64,
    // Precomputed `(A^T A)^{-1} A^T` projection for 3-parameter plane `z = c0*x + c1*y + c2`
    mean_x: f64,
    mean_y: f64,
    var_x: f64,
    var_y: f64,

    pub static fn new(): FlatBlockFinder {
        const bs: usize = BLOCK_SIZE;
        const mean: f64 = @as(f64, @floatFromInt(bs - 1)) * 0.5;
        let v: f64 = 0.0;
        let i: usize = 0;
        while (i < bs) {
            const d = @as(f64, @floatFromInt(i)) - mean;
            v += d * d;
            i += 1;
        }
        // Sum over all bs*bs pixels -> bs * v
        return FlatBlockFinder {
            block_size: bs,
            normalization: BLOCK_NORMALIZATION,
            mean_x: mean,
            mean_y: mean,
            var_x: @as(f64, @floatFromInt(bs)) * v,
            var_y: @as(f64, @floatFromInt(bs)) * v,
        };
    }

    /// Compute the flatness score for a single 32x32 block at `(bx, by)`.
    /// Lower scores indicate flatter (less textured) blocks.
    pub fn blockScore(plane: *const PlaneU8, bx: usize, by: usize): f64 {
        const bs = _.block_size;
        const x0 = bx * bs;
        const y0 = by * bs;

        // 1. Fit linear plane `c0*(x - mx) + c1*(y - my) + c2`
        let sum_z: f64 = 0.0;
        let sum_xz: f64 = 0.0;
        let sum_yz: f64 = 0.0;
        let y: usize = 0;
        while (y < bs) {
            const dy = @as(f64, @floatFromInt(y)) - _.mean_y;
            let x: usize = 0;
            while (x < bs) {
                const dx = @as(f64, @floatFromInt(x)) - _.mean_x;
                const z: f64 = @as(f64, @floatFromInt(plane.pixelAt(x0 + x, y0 + y))) / _.normalization;
                sum_z += z;
                sum_xz += dx * z;
                sum_yz += dy * z;
                x += 1;
            }
            y += 1;
        }
        const n_f: f64 = @as(f64, @floatFromInt(bs * bs));
        const c0 = sum_xz / _.var_x;
        const c1 = sum_yz / _.var_y;
        const c2 = sum_z / n_f;

        // 2. Subtract plane and compute residual variance + Sobel directional gradient energy
        let resid: [1024]f64 = undefined;
        let var_sum: f64 = 0.0;
        let yy: usize = 0;
        while (yy < bs) {
            const dy = @as(f64, @floatFromInt(yy)) - _.mean_y;
            let xx: usize = 0;
            while (xx < bs) {
                const dx = @as(f64, @floatFromInt(xx)) - _.mean_x;
                const z: f64 = @as(f64, @floatFromInt(plane.pixelAt(x0 + xx, y0 + yy))) / _.normalization;
                const r = z - (c0 * dx + c1 * dy + c2);
                resid[yy * bs + xx] = r;
                var_sum += r * r;
                xx += 1;
            }
            yy += 1;
        }

        let grad_energy: f64 = 0.0;
        let gy_i: usize = 1;
        while (gy_i < bs - 1) {
            let gx_i: usize = 1;
            while (gx_i < bs - 1) {
                const gx = (resid[(gy_i - 1) * bs + (gx_i + 1)] + 2.0 * resid[gy_i * bs + (gx_i + 1)] + resid[(gy_i + 1) * bs + (gx_i + 1)])
                    - (resid[(gy_i - 1) * bs + (gx_i - 1)] + 2.0 * resid[gy_i * bs + (gx_i - 1)] + resid[(gy_i + 1) * bs + (gx_i - 1)]);
                const gy = (resid[(gy_i + 1) * bs + (gx_i - 1)] + 2.0 * resid[(gy_i + 1) * bs + gx_i] + resid[(gy_i + 1) * bs + (gx_i + 1)])
                    - (resid[(gy_i - 1) * bs + (gx_i - 1)] + 2.0 * resid[(gy_i - 1) * bs + gx_i] + resid[(gy_i - 1) * bs + (gx_i + 1)]);
                grad_energy += @sqrt(gx * gx + gy * gy);
                gx_i += 1;
            }
            gy_i += 1;
        }
        const inner_cnt: f64 = @as(f64, @floatFromInt((bs - 2) * (bs - 2)));
        return (var_sum / n_f) * 100.0 + (grad_energy / inner_cnt) * 10.0;
    }

    /// Identify flat 32x32 blocks in `plane`, returning a byte mask (`1` = flat, `0` = textured).
    pub fn run(alloc: std.mem.Allocator, plane: *const PlaneU8): !FlatBlockResult {
        const bw = plane.width / _.block_size;
        const bh = plane.height / _.block_size;
        const total = bw * bh;
        let flat = try unsafe { alloc.alloc(u8, total) };
        @memset(flat, 0);

        if (total == 0) {
            return FlatBlockResult { flat_blocks: flat, num_flat_blocks: 0, num_blocks_w: bw, num_blocks_h: bh };
        }

        let scores = try unsafe { alloc.alloc(IndexAndScore, total) };
        defer { unsafe { alloc.free(scores); } }

        let min_score: f64 = 1.0e30;
        let by: usize = 0;
        while (by < bh) {
            let bx: usize = 0;
            while (bx < bw) {
                const idx = by * bw + bx;
                const sc = _.blockScore(plane, bx, by);
                scores[idx] = IndexAndScore { index: idx, score: sc };
                if (sc < min_score) min_score = sc;
                bx += 1;
            }
            by += 1;
        }

        // Select blocks within adaptive flatness threshold (matching upstream flat-block ratio)
        const threshold = @max(min_score * 2.5 + 0.05, 0.25);
        let num_flat: usize = 0;
        let i: usize = 0;
        while (i < total) {
            if (scores[i].score <= threshold) {
                flat[scores[i].index] = 1;
                num_flat += 1;
            }
            i += 1;
        }

        // Guarantee at least 1 flattest block if image has blocks
        if (num_flat == 0) {
            let best_idx: usize = 0;
            let best_sc: f64 = scores[0].score;
            let j: usize = 1;
            while (j < total) {
                if (scores[j].score < best_sc) {
                    best_sc = scores[j].score;
                    best_idx = scores[j].index;
                }
                j += 1;
            }
            flat[best_idx] = 1;
            num_flat = 1;
        }

        return FlatBlockResult {
            flat_blocks: flat,
            num_flat_blocks: num_flat,
            num_blocks_w: bw,
            num_blocks_h: bh,
        };
    }
}

/// Piecewise-linear noise strength curve solver (least-squares fit over intensity bins).
/// Mirrors `av1_grain::diff::solver::StrengthSolver`.
pub struct StrengthSolver {
    pub num_bins: usize,
    pub min_intensity: f64,
    pub max_intensity: f64,
    pub bin_sum_x: [20]f64,
    pub bin_sum_y: [20]f64,
    pub bin_count: [20]usize,
    pub total_samples: usize,

    pub static fn new(num_bins: usize): StrengthSolver {
        const clamped = if (num_bins < 2) 2 else if (num_bins > 20) 20 else num_bins;
        return StrengthSolver {
            num_bins: clamped,
            min_intensity: 0.0,
            max_intensity: 255.0,
            bin_sum_x: std.mem.zeroes([20]f64),
            bin_sum_y: std.mem.zeroes([20]f64),
            bin_count: std.mem.zeroes([20]usize),
            total_samples: 0,
        };
    }

    pub fn clear(*_) {
        @memset(&_.bin_sum_x, 0.0);
        @memset(&_.bin_sum_y, 0.0);
        @memset(&_.bin_count, 0);
        _.total_samples = 0;
    }

    /// Record a `(block_mean, noise_std_dev)` measurement.
    pub fn addMeasurement(*_, intensity: f64, noise_std: f64) {
        const clamped_x = @max(_.min_intensity, @min(_.max_intensity, intensity));
        const pos = (clamped_x - _.min_intensity) / (_.max_intensity - _.min_intensity) * @as(f64, @floatFromInt(_.num_bins - 1));
        let bin: usize = @as(usize, @intFromFloat(@round(pos)));
        if (bin >= _.num_bins) bin = _.num_bins - 1;
        _.bin_sum_x[bin] += clamped_x;
        _.bin_sum_y[bin] += noise_std;
        _.bin_count[bin] += 1;
        _.total_samples += 1;
    }

    /// Merge another solver's measurements into `self`.
    pub fn addFrom(*_, other: *const StrengthSolver) {
        let i: usize = 0;
        while (i < _.num_bins) {
            _.bin_sum_x[i] += other.bin_sum_x[i];
            _.bin_sum_y[i] += other.bin_sum_y[i];
            _.bin_count[i] += other.bin_count[i];
            i += 1;
        }
        _.total_samples += other.total_samples;
    }

    /// Solve for a piecewise-linear `NoiseStrengthLut` with up to `max_points` control points.
    pub fn solve(max_points: usize): NoiseStrengthLut {
        let lut = NoiseStrengthLut.empty();
        if (_.total_samples == 0) {
            lut.push(0.0, 0.0);
            lut.push(255.0, 0.0);
            return lut;
        }
        const limit = @min(max_points, NUM_Y_POINTS);
        let global_sum: f64 = 0.0;
        let b: usize = 0;
        while (b < _.num_bins) {
            global_sum += _.bin_sum_y[b];
            b += 1;
        }
        const global_avg = global_sum / @as(f64, @floatFromInt(_.total_samples));

        let i: usize = 0;
        while (i < _.num_bins and lut.len < limit) {
            const x_val = if (_.bin_count[i] > 0) (_.bin_sum_x[i] / @as(f64, @floatFromInt(_.bin_count[i])))
                else (_.min_intensity + (_.max_intensity - _.min_intensity) * @as(f64, @floatFromInt(i)) / @as(f64, @floatFromInt(_.num_bins - 1)));
            const y_val = if (_.bin_count[i] > 0) (_.bin_sum_y[i] / @as(f64, @floatFromInt(_.bin_count[i]))) else global_avg;
            lut.push(x_val, y_val);
            i += 1;
        }
        return lut;
    }
}

/// Per-channel state holding AR normal equations and noise strength solver.
pub struct NoiseModelState {
    pub eqns: EquationSystem,
    pub ar_gain: f64,
    pub num_observations: usize,
    pub strength_solver: StrengthSolver,

    pub static fn new(n_params: usize, num_bins: usize): NoiseModelState {
        return NoiseModelState {
            eqns: EquationSystem.new(n_params),
            ar_gain: 1.0,
            num_observations: 0,
            strength_solver: StrengthSolver.new(num_bins),
        };
    }

    pub fn clear(*_) {
        _.eqns.clear();
        _.ar_gain = 1.0;
        _.num_observations = 0;
        _.strength_solver.clear();
    }

    pub fn copyFrom(*_, other: *const NoiseModelState) {
        _.eqns.copyFrom(&other.eqns);
        _.ar_gain = other.ar_gain;
        _.num_observations = other.num_observations;
        _.strength_solver = other.strength_solver;
    }

    pub fn addFrom(*_, other: *const NoiseModelState) {
        _.eqns.addFrom(&other.eqns);
        _.num_observations += other.num_observations;
        _.strength_solver.addFrom(&other.strength_solver);
    }
}

/// Complete AV1 film grain noise model estimating AR coefficients and piecewise-linear scaling
/// curves from `(source, denoised)` frame pairs.
/// Mirrors `av1_grain::diff::solver::NoiseModel`.
pub struct NoiseModel {
    pub lag: usize,
    pub coords: [24]ArCoord,
    pub n_coords: usize,
    pub combined_y: NoiseModelState,
    pub combined_cb: NoiseModelState,
    pub combined_cr: NoiseModelState,
    pub latest_y: NoiseModelState,
    pub latest_cb: NoiseModelState,
    pub latest_cr: NoiseModelState,
    pub has_combined: bool,

    pub static fn new(): NoiseModel {
        let coords: [24]ArCoord = std.mem.zeroes([24]ArCoord);
        const n_coords = buildArCoords(NOISE_MODEL_LAG, &coords);
        return NoiseModel {
            lag: NOISE_MODEL_LAG,
            coords: coords,
            n_coords: n_coords,
            combined_y: NoiseModelState.new(n_coords, NUM_Y_POINTS),
            combined_cb: NoiseModelState.new(n_coords + 1, NUM_UV_POINTS),
            combined_cr: NoiseModelState.new(n_coords + 1, NUM_UV_POINTS),
            latest_y: NoiseModelState.new(n_coords, NUM_Y_POINTS),
            latest_cb: NoiseModelState.new(n_coords + 1, NUM_UV_POINTS),
            latest_cr: NoiseModelState.new(n_coords + 1, NUM_UV_POINTS),
            has_combined: false,
        };
    }

    /// Update the model with a new `(source, denoised)` frame pair and its flat-block mask.
    /// Returns `NoiseStatus.DifferentType` when noise characteristics diverge significantly
    /// from the accumulated segment, signaling a new `GrainTableSegment` boundary.
    pub fn update(*_, source: *const FrameU8, denoised: *const FrameU8, flat: *const FlatBlockResult): NoiseStatus {
        _.latest_y.clear();
        _.latest_cb.clear();
        _.latest_cr.clear();

        // 1. Luma AR equations & noise strength measurements over flat blocks
        const y_src = &source.y_plane;
        const y_den = &denoised.y_plane;
        let ar_row: [25]f64 = std.mem.zeroes([25]f64);

        let by: usize = 0;
        while (by < flat.num_blocks_h) {
            let bx: usize = 0;
            while (bx < flat.num_blocks_w) {
                if (flat.flat_blocks[by * flat.num_blocks_w + bx] != 0) {
                    const x0 = bx * BLOCK_SIZE;
                    const y0 = by * BLOCK_SIZE;
                    const mean = getBlockMean(y_den.data[y_den.origin..], y_den.stride, x0, y0, BLOCK_SIZE, BLOCK_SIZE);
                    const nvar = getNoiseVar(y_src.data[y_src.origin..], y_den.data[y_den.origin..], y_src.stride, x0, y0, BLOCK_SIZE, BLOCK_SIZE);
                    _.latest_y.strength_solver.addMeasurement(mean, @sqrt(nvar));

                    let py: usize = _.lag;
                    while (py < BLOCK_SIZE) {
                        let px: usize = _.lag;
                        while (px + _.lag < BLOCK_SIZE) {
                            const center = extractArRow(
                                _.coords[0.._.n_coords],
                                y_src.data[y_src.origin..],
                                y_den.data[y_den.origin..],
                                y_src.stride,
                                x0 + px,
                                y0 + py,
                                ar_row[0.._.n_coords],
                            );
                            _.latest_y.eqns.addRow(ar_row[0.._.n_coords], center);
                            _.latest_y.num_observations += 1;
                            px += 1;
                        }
                        py += 1;
                    }
                }
                bx += 1;
            }
            by += 1;
        }

        // 2. Chroma strength measurements if present
        if (source.u_plane != null and denoised.u_plane != null) {
            const u_src = source.u_plane.?;
            const u_den = denoised.u_plane.?;
            const cw = BLOCK_SIZE >> @as(u6, @intCast(u_src.xdec));
            const ch = BLOCK_SIZE >> @as(u6, @intCast(u_src.ydec));
            if (cw > 0 and ch > 0) {
                let cby: usize = 0;
                while (cby < flat.num_blocks_h) {
                    let cbx: usize = 0;
                    while (cbx < flat.num_blocks_w) {
                        if (flat.flat_blocks[cby * flat.num_blocks_w + cbx] != 0) {
                            const cx0 = cbx * cw;
                            const cy0 = cby * ch;
                            if (cx0 + cw <= u_src.width and cy0 + ch <= u_src.height) {
                                const m_u = getBlockMean(u_den.data[u_den.origin..], u_den.stride, cx0, cy0, cw, ch);
                                const v_u = getNoiseVar(u_src.data[u_src.origin..], u_den.data[u_den.origin..], u_src.stride, cx0, cy0, cw, ch);
                                _.latest_cb.strength_solver.addMeasurement(m_u, @sqrt(v_u));
                            }
                        }
                        cbx += 1;
                    }
                    cby += 1;
                }
            }
        }
        if (source.v_plane != null and denoised.v_plane != null) {
            const v_src = source.v_plane.?;
            const v_den = denoised.v_plane.?;
            const cw = BLOCK_SIZE >> @as(u6, @intCast(v_src.xdec));
            const ch = BLOCK_SIZE >> @as(u6, @intCast(v_src.ydec));
            if (cw > 0 and ch > 0) {
                let cby: usize = 0;
                while (cby < flat.num_blocks_h) {
                    let cbx: usize = 0;
                    while (cbx < flat.num_blocks_w) {
                        if (flat.flat_blocks[cby * flat.num_blocks_w + cbx] != 0) {
                            const cx0 = cbx * cw;
                            const cy0 = cby * ch;
                            if (cx0 + cw <= v_src.width and cy0 + ch <= v_src.height) {
                                const m_v = getBlockMean(v_den.data[v_den.origin..], v_den.stride, cx0, cy0, cw, ch);
                                const v_v = getNoiseVar(v_src.data[v_src.origin..], v_den.data[v_den.origin..], v_src.stride, cx0, cy0, cw, ch);
                                _.latest_cr.strength_solver.addMeasurement(m_v, @sqrt(v_v));
                            }
                        }
                        cbx += 1;
                    }
                    cby += 1;
                }
            }
        }

        const solved_latest = _.latest_y.eqns.solve();
        if (!_.has_combined) {
            _.saveLatest();
            return NoiseStatus.Ok;
        }

        // Compare AR coefficients between combined and latest via normalized cross-correlation
        const solved_comb = _.combined_y.eqns.solve();
        if (solved_latest and solved_comb) {
            const corr = normalizedCrossCorrelation(
                _.combined_y.eqns.x[0.._.n_coords],
                _.latest_y.eqns.x[0.._.n_coords],
                _.n_coords,
            );
            if (corr < 0.75) {
                return NoiseStatus.DifferentType;
            }
        }

        _.combined_y.addFrom(&_.latest_y);
        _.combined_cb.addFrom(&_.latest_cb);
        _.combined_cr.addFrom(&_.latest_cr);
        return NoiseStatus.Ok;
    }

    /// Replace the accumulated combined model with the latest frame's observations.
    pub fn saveLatest(*_) {
        _.combined_y.copyFrom(&_.latest_y);
        _.combined_cb.copyFrom(&_.latest_cb);
        _.combined_cr.copyFrom(&_.latest_cr);
        _.has_combined = true;
    }

    /// Quantize the current combined noise model into an AV1 `GrainTableSegment`.
    pub fn getGrainParameters(*_, start_time: u64, end_time: u64): GrainTableSegment {
        let seg = GrainTableSegment.defaultSegment(start_time, end_time);
        seg.ar_coeff_lag = @as(u8, @intCast(_.lag));
        seg.scaling_shift = 8;
        seg.ar_coeff_shift = 7;

        const y_lut = _.combined_y.strength_solver.solve(NUM_Y_POINTS);
        let i: usize = 0;
        while (i < y_lut.len) {
            const px: u8 = @as(u8, @intFromFloat(@max(0.0, @min(255.0, @round(y_lut.points[i][0])))));
            const py: u8 = @as(u8, @intFromFloat(@max(0.0, @min(255.0, @round(y_lut.points[i][1] * 8.0)))));
            * = seg.scaling_points_y.push(ScalingPoint.new(px, py));
            i += 1;
        }

        const cb_lut = _.combined_cb.strength_solver.solve(NUM_UV_POINTS);
        let j: usize = 0;
        while (j < cb_lut.len) {
            const px: u8 = @as(u8, @intFromFloat(@max(0.0, @min(255.0, @round(cb_lut.points[j][0])))));
            const py: u8 = @as(u8, @intFromFloat(@max(0.0, @min(255.0, @round(cb_lut.points[j][1] * 8.0)))));
            * = seg.scaling_points_cb.push(ScalingPoint.new(px, py));
            j += 1;
        }

        const cr_lut = _.combined_cr.strength_solver.solve(NUM_UV_POINTS);
        let k: usize = 0;
        while (k < cr_lut.len) {
            const px: u8 = @as(u8, @intFromFloat(@max(0.0, @min(255.0, @round(cr_lut.points[k][0])))));
            const py: u8 = @as(u8, @intFromFloat(@max(0.0, @min(255.0, @round(cr_lut.points[k][1] * 8.0)))));
            * = seg.scaling_points_cr.push(ScalingPoint.new(px, py));
            k += 1;
        }

        // Quantize solved AR coefficients into i8 (`[-128, 127]`)
        const scale: f64 = @as(f64, @floatFromInt(@as(u32, 1) << @as(u5, @intCast(seg.ar_coeff_shift))));
        const solved = _.combined_y.eqns.solve();
        let c: usize = 0;
        while (c < _.n_coords) {
            const raw = if (solved) _.combined_y.eqns.x[c] * scale else 0.0;
            const clamped = @max(-128.0, @min(127.0, @round(raw)));
            * = seg.ar_coeffs_y.push(@as(i8, @intFromFloat(clamped)));
            c += 1;
        }

        // Zero-pad chroma AR coefficients to expected length `n_coords + 1`
        seg.ar_coeffs_cb = ArCoeffsUv.empty();
        seg.ar_coeffs_cr = ArCoeffsUv.empty();
        let u: usize = 0;
        while (u < _.n_coords + 1) {
            * = seg.ar_coeffs_cb.push(0);
            * = seg.ar_coeffs_cr.push(0);
            u += 1;
        }

        return seg;
    }
}
