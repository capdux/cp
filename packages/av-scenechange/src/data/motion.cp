// Motion vectors, per-block MEStats, FrameMEStats grid, and MV rate-distortion cost utilities.
const std = @import("std");
import { clamp, ilogU32 } from "../math.cp";

/// 2D motion vector in 1/8-pixel (eighth-pel) units, matching rav1e's `MotionVector`.
pub const MotionVector = struct {
    row: i16,
    col: i16,

    pub static fn default(): MotionVector {
        return MotionVector { row: 0, col: 0 };
    }

    pub static fn new(row: i16, col: i16): MotionVector {
        return MotionVector { row: row, col: col };
    }

    pub static fn fromFullPel(row_px: i16, col_px: i16): MotionVector {
        return MotionVector {
            row: row_px * 8,
            col: col_px * 8,
        };
    }

    pub fn isZero(): bool {
        return _.row == 0 and _.col == 0;
    }

    pub fn isValid(): bool {
        return _.row != std.math.minInt(i16) and _.col != std.math.minInt(i16);
    }

    pub fn eql(other: MotionVector): bool {
        return _.row == other.row and _.col == other.col;
    }

    pub fn add(other: MotionVector): MotionVector {
        return MotionVector {
            row: _.row +| other.row,
            col: _.col +| other.col,
        };
    }

    pub fn sub(other: MotionVector): MotionVector {
        return MotionVector {
            row: _.row -| other.row,
            col: _.col -| other.col,
        };
    }

    /// Rounds down to full-pel coordinates (`>> 3`).
    pub fn toFullPelRow(): i32 {
        return @as(i32, _.row) >> 3;
    }

    pub fn toFullPelCol(): i32 {
        return @as(i32, _.col) >> 3;
    }

    /// Quantizes to full-pel (rounding nearest) in eighth-pel units.
    pub fn quantizeToFullPel(): MotionVector {
        const r: i32 = (@as(i32, _.row) + 4) >> 3;
        const c: i32 = (@as(i32, _.col) + 4) >> 3;
        return MotionVector {
            row: @intCast(r * 8),
            col: @intCast(c * 8),
        };
    }

    /// Manhattan L1 magnitude in eighth-pel units.
    pub fn l1Norm(): u32 {
        return @as(u32, @abs(_.row)) + @as(u32, @abs(_.col));
    }

    /// Clamps MV components into `[min_row..max_row]` and `[min_col..max_col]`.
    pub fn clamped(min_row: i16, max_row: i16, min_col: i16, max_col: i16): MotionVector {
        return MotionVector {
            row: clamp(i16, _.row, min_row, max_row),
            col: clamp(i16, _.col, min_col, max_col),
        };
    }

    /// Scales a motion vector by `num / den`.
    pub fn scale(num: i32, den: i32): MotionVector {
        if (den == 0) return _;
        const r = @divTrunc(@as(i32, _.row) * num, den);
        const c = @divTrunc(@as(i32, _.col) * num, den);
        return MotionVector {
            row: @intCast(clamp(i32, r, -16384, 16383)),
            col: @intCast(clamp(i32, c, -16384, 16383)),
        };
    }
};

/// Motion estimation statistics for a single 4x4 MI block.
pub const MEStats = struct {
    mv: MotionVector,
    /// SAD/SATD residual cost normalized by block area.
    normalized_sad: u32,

    pub static fn default(): MEStats {
        return MEStats {
            mv: MotionVector.default(),
            normalized_sad: 0,
        };
    }
};

/// 2D grid of `MEStats` across a frame (indexed by 4x4 MI columns and rows).
pub const FrameMEStats = struct {
    allocator: std.mem.Allocator,
    cols: usize,
    rows: usize,
    data: []MEStats,

    pub static fn new(allocator: std.mem.Allocator, cols: usize, rows: usize): !FrameMEStats {
        const total = cols * rows;
        let buf = unsafe { allocator.alloc(MEStats, total) }?;
        for (i in 0..total) {
            buf[i] = MEStats.default();
        }
        return FrameMEStats {
            allocator: allocator,
            cols: cols,
            rows: rows,
            data: buf,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.data); }
        _.data = _.data[0..0];
        _.cols = 0;
        _.rows = 0;
    }

    pub fn get(col: usize, row: usize): MEStats {
        if (col >= _.cols or row >= _.rows) return MEStats.default();
        return _.data[row * _.cols + col];
    }

    pub fn set(*_, col: usize, row: usize, stats: MEStats) {
        if (col >= _.cols or row >= _.rows) return;
        _.data[row * _.cols + col] = stats;
    }

    /// Fills a rectangular block of MI cells with the same `MEStats`.
    pub fn fillBlock(*_, col: usize, row: usize, w_mi: usize, h_mi: usize, stats: MEStats) {
        const end_r = @min(_.rows, row + h_mi);
        const end_c = @min(_.cols, col + w_mi);
        let r = row;
        while (r < end_r) {
            let c = col;
            while (c < end_c) {
                _.data[r * _.cols + c] = stats;
                c += 1;
            }
            r += 1;
        }
    }

    /// Computes average `normalized_sad` across all entries.
    pub fn averageNormalizedSad(): f64 {
        if (_.data.len == 0) return 0.0;
        let sum: u64 = 0;
        for (st in _.data) {
            sum += @as(u64, st.normalized_sad);
        }
        return @as(f64, @floatFromInt(sum)) / @as(f64, @floatFromInt(_.data.len));
    }

    /// Resets all cells to default zero MV and zero cost.
    pub fn clear(*_) {
        for (i in 0.._.data.len) {
            _.data[i] = MEStats.default();
        }
    }
};

/// Subsets of motion estimation search stages.
pub const MotionEstimationSubsets = struct {
    min_sad: u32,
    median: MotionVector?,
    subset_b: [5]MotionVector,
    subset_b_len: usize,
    subset_c: [5]MotionVector,
    subset_c_len: usize,

    pub static fn empty(): MotionEstimationSubsets {
        return MotionEstimationSubsets {
            min_sad: std.math.maxInt(u32),
            median: null,
            subset_b: [MotionVector.default(), MotionVector.default(), MotionVector.default(), MotionVector.default(), MotionVector.default()],
            subset_b_len: 0,
            subset_c: [MotionVector.default(), MotionVector.default(), MotionVector.default(), MotionVector.default(), MotionVector.default()],
            subset_c_len: 0,
        };
    }

    pub fn pushB(*_, mv: MotionVector) {
        if (_.subset_b_len < _.subset_b.len) {
            _.subset_b[_.subset_b_len] = mv;
            _.subset_b_len += 1;
        }
    }

    pub fn pushC(*_, mv: MotionVector) {
        if (_.subset_c_len < _.subset_c.len) {
            _.subset_c[_.subset_c_len] = mv;
            _.subset_c_len += 1;
        }
    }
};

/// Estimates the bit cost of encoding a motion vector difference `mv - pmv`.
pub fn mvBits(mv: MotionVector, pmv: MotionVector): u32 {
    const dr: u32 = @as(u32, @abs(@as(i32, mv.row) - @as(i32, pmv.row)));
    const dc: u32 = @as(u32, @abs(@as(i32, mv.col) - @as(i32, pmv.col)));
    const bits_r: u32 = if (dr == 0) 1 else @intCast(2 * ilogU32(dr) + 1);
    const bits_c: u32 = if (dc == 0) 1 else @intCast(2 * ilogU32(dc) + 1);
    return bits_r + bits_c;
}

/// Computes rate-distortion MV penalty `lambda * mvBits(mv, pmv)`.
pub fn mvCost(mv: MotionVector, pmv: MotionVector, lambda: u32): u32 {
    return (mvBits(mv, pmv) * lambda) >> 3;
}

/// Computes component-wise median of 3 motion vectors.
pub fn median3Mv(a: MotionVector, b: MotionVector, c: MotionVector): MotionVector {
    return MotionVector {
        row: median3I16(a.row, b.row, c.row),
        col: median3I16(a.col, b.col, c.col),
    };
}

fn median3I16(a: i16, b: i16, c: i16): i16 {
    if (a <= b) {
        if (b <= c) return b;
        if (a <= c) return c;
        return a;
    } else {
        if (a <= c) return a;
        if (b <= c) return c;
        return b;
    }
}
