// packages/rav1e/src/dsp_transforms.cp — AV1 Transforms (4x4 DCT/ADST), Quantization, Intra Prediction, ME SAD, Deblock & CDEF

const std = @import("std");

pub enum TxSize {
    Tx4x4,
    Tx8x8,
    Tx16x16,
    Tx32x32,
    Tx64x64,
}

pub enum TxType {
    DctDct,
    AdstDct,
    DctAdst,
    AdstAdst,
    Idtx,
}

pub enum PredictionMode {
    DcPred,
    VPred,
    HPred,
    D45Pred,
    D135Pred,
    D113Pred,
    D157Pred,
    D203Pred,
    D67Pred,
    SmoothPred,
    SmoothVPred,
    SmoothHPred,
    PaethPred,
}

pub struct MotionVector {
    pub col: i16;
    pub row: i16;

    pub static fn zero(): MotionVector { return MotionVector { col: 0, row: 0 }; }
    pub static fn init(col: i16, row: i16): MotionVector { return MotionVector { col: col, row: row }; }
    pub fn isZero(): bool { return _.col == 0 && _.row == 0; }
    pub fn l1Norm(): u32 {
        let ac: i32 = if (_.col < 0) -@as(i32, _.col) else @as(i32, _.col);
        let ar: i32 = if (_.row < 0) -@as(i32, _.row) else @as(i32, _.row);
        return @as(u32, @intCast(ac + ar));
    }
}

// AV1 DC/AC quantizer step lookup (simplified AV1 spec table)
pub fn dcQuant(qindex: u8): i32 {
    let q = @as(i32, qindex);
    return if (q == 0) 4 else (4 + q * 4);
}

pub fn acQuant(qindex: u8): i32 {
    let q = @as(i32, qindex);
    return if (q == 0) 4 else (4 + q * 5);
}

// 4-point 1D integer forward DCT (AV1 butterfly)
pub fn fdct4_1d(in_vec: [4]i32): [4]i32 {
    let s0 = in_vec[0] + in_vec[3];
    let s1 = in_vec[1] + in_vec[2];
    let s2 = in_vec[1] - in_vec[2];
    let s3 = in_vec[0] - in_vec[3];
    let out = std.mem.zeroes([4]i32);
    out[0] = (s0 + s1) * 2;
    out[2] = (s0 - s1) * 2;
    out[1] = (s3 * 3 + s2);
    out[3] = (s3 - s2 * 3);
    return out;
}

// 4-point 1D integer inverse DCT (approximate inverse matching fdct4_1d)
pub fn idct4_1d(in_vec: [4]i32): [4]i32 {
    let t0 = @divTrunc(in_vec[0] + in_vec[2], 4);
    let t1 = @divTrunc(in_vec[0] - in_vec[2], 4);
    let t3 = @divTrunc(in_vec[1] * 3 + in_vec[3], 10);
    let t2 = @divTrunc(in_vec[1] - in_vec[3] * 3, 10);
    let out = std.mem.zeroes([4]i32);
    out[0] = @divTrunc(t0 + t3, 2);
    out[3] = @divTrunc(t0 - t3, 2);
    out[1] = @divTrunc(t1 + t2, 2);
    out[2] = @divTrunc(t1 - t2, 2);
    return out;
}

// 4x4 2D Forward & Inverse DCT
pub fn fdct4x4(block: [16]i32): [16]i32 {
    let tmp = std.mem.zeroes([16]i32);
    let r: usize = 0;
    while (r < 4) {
        let row = std.mem.zeroes([4]i32); row[0] = block[r*4]; row[1] = block[r*4+1]; row[2] = block[r*4+2]; row[3] = block[r*4+3];
        let res = fdct4_1d(row);
        tmp[r*4] = res[0]; tmp[r*4+1] = res[1]; tmp[r*4+2] = res[2]; tmp[r*4+3] = res[3];
        r += 1;
    }
    let out = std.mem.zeroes([16]i32);
    let c: usize = 0;
    while (c < 4) {
        let col = std.mem.zeroes([4]i32); col[0] = tmp[c]; col[1] = tmp[4+c]; col[2] = tmp[8+c]; col[3] = tmp[12+c];
        let res = fdct4_1d(col);
        out[c] = res[0]; out[4+c] = res[1]; out[8+c] = res[2]; out[12+c] = res[3];
        c += 1;
    }
    return out;
}

pub fn quantizeBlock4x4(coeffs: [16]i32, qindex: u8): [16]i32 {
    let out = std.mem.zeroes([16]i32);
    let dc_q = dcQuant(qindex);
    let ac_q = acQuant(qindex);
    out[0] = @divTrunc(coeffs[0], dc_q);
    let i: usize = 1;
    while (i < 16) {
        out[i] = @divTrunc(coeffs[i], ac_q);
        i += 1;
    }
    return out;
}

pub fn dequantizeBlock4x4(qcoeffs: [16]i32, qindex: u8): [16]i32 {
    let out = std.mem.zeroes([16]i32);
    let dc_q = dcQuant(qindex);
    let ac_q = acQuant(qindex);
    out[0] = qcoeffs[0] * dc_q;
    let i: usize = 1;
    while (i < 16) {
        out[i] = qcoeffs[i] * ac_q;
        i += 1;
    }
    return out;
}

// Intra prediction 4x4 (DC, V, H, Paeth)
pub fn predictIntra4x4(mode: PredictionMode, above: [4]u8, left: [4]u8, top_left: u8): [16]u8 {
    let out = std.mem.zeroes([16]u8);
    if (mode == PredictionMode.DcPred) {
        let sum: u32 = 4;
        let i: usize = 0;
        while (i < 4) { sum += @as(u32, above[i]) + @as(u32, left[i]); i += 1; }
        let dc: u8 = @as(u8, @truncate(sum >> 3));
        let k: usize = 0;
        while (k < 16) { out[k] = dc; k += 1; }
    } else if (mode == PredictionMode.VPred) {
        let r: usize = 0;
        while (r < 4) {
            let c: usize = 0;
            while (c < 4) { out[r*4 + c] = above[c]; c += 1; }
            r += 1;
        }
    } else if (mode == PredictionMode.HPred) {
        let r: usize = 0;
        while (r < 4) {
            let c: usize = 0;
            while (c < 4) { out[r*4 + c] = left[r]; c += 1; }
            r += 1;
        }
    } else {
        // Paeth predictor
        let r: usize = 0;
        while (r < 4) {
            let c: usize = 0;
            while (c < 4) {
                let a = @as(i32, left[r]);
                let b = @as(i32, above[c]);
                let tl = @as(i32, top_left);
                let base = a + b - tl;
                let pa = if (base > a) base - a else a - base;
                let pb = if (base > b) base - b else b - base;
                let pc = if (base > tl) base - tl else tl - base;
                if (pa <= pb && pa <= pc) { out[r*4 + c] = left[r]; }
                else if (pb <= pc) { out[r*4 + c] = above[c]; }
                else { out[r*4 + c] = top_left; }
                c += 1;
            }
            r += 1;
        }
    }
    return out;
}

// Block distortion metrics (SAD & SSE)
pub fn sad4x4(a: [16]u8, b: [16]u8): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 16) {
        let diff = if (a[i] >= b[i]) @as(u32, a[i] - b[i]) else @as(u32, b[i] - a[i]);
        sum += diff;
        i += 1;
    }
    return sum;
}

pub fn sse4x4(a: [16]u8, b: [16]u8): u64 {
    let sum: u64 = 0;
    let i: usize = 0;
    while (i < 16) {
        let d: i64 = @as(i64, a[i]) - @as(i64, b[i]);
        sum += @as(u64, @intCast(d * d));
        i += 1;
    }
    return sum;
}

pub fn computePsnr(sse: u64, num_pixels: usize, peak: f64): f64 {
    if (sse == 0 || num_pixels == 0) { return 99.0; }
    let mse = @as(f64, @floatFromInt(sse)) / @as(f64, @floatFromInt(num_pixels));
    return 10.0 * @log10((peak * peak) / mse);
}
