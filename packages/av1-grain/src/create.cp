// Photon noise film grain parameter synthesis & `filmgrn1` table writer
// mirroring `crates.io/av1-grain@0.5.0/src/create.rs`.

const std = @import("std");
import {
    NUM_Y_POINTS,
    DEFAULT_GRAIN_SEED,
    ScalingPoint,
    ScalingPointsY,
    ScalingPointsUv,
    ArCoeffsY,
    ArCoeffsUv,
    GrainTableSegment,
} from "./types.cp";

// SMPTE ST 2084 (PQ) constants
const PQ_M1: f32 = 2610.0 / 16384.0;
const PQ_M2: f32 = 128.0 * 2523.0 / 4096.0;
const PQ_C1: f32 = 3424.0 / 4096.0;
const PQ_C2: f32 = 32.0 * 2413.0 / 4096.0;
const PQ_C3: f32 = 32.0 * 2392.0 / 4096.0;

// ITU-R BT.1886 constants
const BT1886_WHITEPOINT: f32 = 203.0;
const BT1886_BLACKPOINT: f32 = 0.1;
const BT1886_GAMMA: f32 = 2.4;

fn bt1886InvWhitepoint(): f32 {
    return std.math.pow(f32, BT1886_WHITEPOINT, 1.0 / BT1886_GAMMA);
}

fn bt1886InvBlackpoint(): f32 {
    return std.math.pow(f32, BT1886_BLACKPOINT, 1.0 / BT1886_GAMMA);
}

fn bt1886Alpha(): f32 {
    return std.math.pow(f32, bt1886InvWhitepoint() - bt1886InvBlackpoint(), BT1886_GAMMA);
}

fn bt1886Beta(): f32 {
    return bt1886InvBlackpoint() / (bt1886InvWhitepoint() - bt1886InvBlackpoint());
}

/// Electro-optical transfer function for photon noise modeling.
pub enum TransferFunction {
    /// For SDR content (ITU-R BT.1886).
    BT1886,
    /// For HDR content (SMPTE ST 2084 / PQ).
    SMPTE2084,

    pub fn toLinear(x: f32): f32 {
        if (_ == TransferFunction.BT1886) {
            const luma = bt1886Alpha() * std.math.pow(f32, x + bt1886Beta(), BT1886_GAMMA);
            return luma / BT1886_WHITEPOINT;
        }
        const pq_pow_inv_m2 = std.math.pow(f32, x, 1.0 / PQ_M2);
        const num = @max(@as(f32, 0.0), pq_pow_inv_m2 - PQ_C1);
        const den = PQ_C2 - PQ_C3 * pq_pow_inv_m2;
        return std.math.pow(f32, num / den, 1.0 / PQ_M1);
    }

    pub fn fromLinear(x: f32): f32 {
        if (_ == TransferFunction.BT1886) {
            const luma = x * BT1886_WHITEPOINT;
            return std.math.pow(f32, luma / bt1886Alpha(), 1.0 / BT1886_GAMMA) - bt1886Beta();
        }
        if (x < 1.1920929e-7) return 0.0;
        const linear_pow_m1 = std.math.pow(f32, x, PQ_M1);
        return std.math.pow(f32, (PQ_C1 + PQ_C2 * linear_pow_m1) / (1.0 + PQ_C3 * linear_pow_m1), PQ_M2);
    }

    pub fn midTone(): f32 {
        return _.toLinear(0.5);
    }
}

/// Settings and video metadata defining how to synthesize photon-noise film grain parameters.
pub struct NoiseGenArgs {
    pub iso_setting: u32,
    pub width: u32,
    pub height: u32,
    pub transfer_function: TransferFunction,
    pub full_range: bool,
    pub chroma_grain: bool,
    pub random_seed: u16?,
}

/// Generates a set of photon noise parameters for a video segment `[start_time, end_time)`.
pub fn generatePhotonNoiseParams(
    start_time: u64,
    end_time: u64,
    args: NoiseGenArgs,
): GrainTableSegment {
    let cb = ArCoeffsUv.empty();
    * = cb.push(0);
    let cr = ArCoeffsUv.empty();
    * = cr.push(0);
    return GrainTableSegment {
        start_time: start_time,
        end_time: end_time,
        scaling_points_y: generateLumaNoisePoints(args),
        scaling_points_cb: ScalingPointsUv.empty(),
        scaling_points_cr: ScalingPointsUv.empty(),
        scaling_shift: 8,
        ar_coeff_lag: 0,
        ar_coeffs_y: ArCoeffsY.empty(),
        ar_coeffs_cb: cb,
        ar_coeffs_cr: cr,
        ar_coeff_shift: 6,
        cb_mult: 0,
        cb_luma_mult: 0,
        cb_offset: 0,
        cr_mult: 0,
        cr_luma_mult: 0,
        cr_offset: 0,
        overlap_flag: true,
        chroma_scaling_from_luma: args.chroma_grain,
        grain_scale_shift: 0,
        random_seed: args.random_seed orelse DEFAULT_GRAIN_SEED,
    };
}

/// Compute the 14 piecewise-linear luma photon-noise scaling points from physical sensor optics.
pub fn generateLumaNoisePoints(args: NoiseGenArgs): ScalingPointsY {
    const PHOTONS_PER_SQ_MICRON_PER_LUX_SECOND: f32 = 11260.0;
    const EFFECTIVE_QUANTUM_EFFICIENCY: f32 = 0.2;
    const PHOTO_RESPONSE_NON_UNIFORMITY: f32 = 0.005;
    const INPUT_REFERRED_READ_NOISE: f32 = 1.5;
    const SENSOR_AREA: f32 = 36000.0 * 24000.0;

    const mid_tone_exposure: f32 = 10.0 / @as(f32, @floatFromInt(args.iso_setting));
    const pixel_area_microns: f32 = SENSOR_AREA / @as(f32, @floatFromInt(args.width * args.height));
    const mid_tone_electrons: f32 = EFFECTIVE_QUANTUM_EFFICIENCY
        * PHOTONS_PER_SQ_MICRON_PER_LUX_SECOND
        * mid_tone_exposure
        * pixel_area_microns;
    const max_electrons: f32 = mid_tone_electrons / args.transfer_function.midTone();

    const max_value: usize = if (args.full_range) 255 else 235;
    const min_value: usize = if (args.full_range) 0 else 16;
    const range: usize = max_value - min_value;
    const RAMP_OFFSET: usize = 3;
    const MIN_EDGE: usize = 0;
    const MAX_EDGE: usize = NUM_Y_POINTS - 1;

    let scaling_points = ScalingPointsY.empty();
    let i: usize = 0;
    while (i < NUM_Y_POINTS) {
        let x: f32 = 0.0;
        if (i == MIN_EDGE) {
            x = 0.0;
        } else if (i == MAX_EDGE) {
            x = 1.0;
        } else {
            const frac: f32 = @as(f32, @floatFromInt(i - 1)) / @as(f32, @floatFromInt(NUM_Y_POINTS - 3));
            x = (@as(f32, @floatFromInt(range - 2 * RAMP_OFFSET)) * frac + @as(f32, @floatFromInt(RAMP_OFFSET))) / @as(f32, @floatFromInt(range));
        }

        const linear = args.transfer_function.toLinear(x);
        const electrons = max_electrons * linear;
        const prnu_sq = PHOTO_RESPONSE_NON_UNIFORMITY * PHOTO_RESPONSE_NON_UNIFORMITY * electrons * electrons;
        const read_sq = INPUT_REFERRED_READ_NOISE * INPUT_REFERRED_READ_NOISE;
        const noise_electrons = @sqrt(prnu_sq + read_sq + electrons);
        const linear_noise = noise_electrons / max_electrons;
        const linear_start = @max(@as(f32, 0.0), linear - 2.0 * linear_noise);
        const linear_end = @min(@as(f32, 1.0), linear + 2.0 * linear_noise);
        const tf_slope = (args.transfer_function.fromLinear(linear_end) - args.transfer_function.fromLinear(linear_start))
            / (linear_end - linear_start);
        const encoded_noise_f = linear_noise * tf_slope;

        const x_u8: u8 = @as(u8, @intFromFloat(@round(@as(f32, @floatFromInt(min_value)) + @as(f32, @floatFromInt(range)) * x)));
        let enc_u8: u8 = @as(u8, @intFromFloat(@min(@as(f32, @floatFromInt(range)), @round(@as(f32, @floatFromInt(range)) * 7.88 * encoded_noise_f))));
        if (i == MIN_EDGE or i == MAX_EDGE) {
            enc_u8 = if (enc_u8 >= 1) 1 else 0;
        }
        * = scaling_points.push(ScalingPoint.new(x_u8, enc_u8));
        i += 1;
    }
    return scaling_points;
}

fn appendFmt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), comptime fmt: []const u8, args: anytype): !void {
    const s = try std.fmt.allocPrint(alloc, fmt, args);
    defer { unsafe { alloc.free(s); } }
    try out.appendSlice(alloc, s);
}

/// Format a slice of `GrainTableSegment`s into the standard `filmgrn1` text format
/// supported by `aomenc`, `rav1e`, and `svt-av1`.
pub fn formatGrainTable(alloc: std.mem.Allocator, params: []const GrainTableSegment): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "filmgrn1\n");

    for (seg of params) {
        try formatFilmGrainSegment(alloc, seg, &out);
    }
    return try out.toOwnedSlice(alloc);
}

/// Write a slice of `GrainTableSegment`s directly to a file path in standard `filmgrn1` format.
pub fn writeGrainTable(alloc: std.mem.Allocator, filename: []const u8, params: []const GrainTableSegment): !bool {
    if (filename.len == 0 or filename.len >= 4096) return false;
    const text = try formatGrainTable(alloc, params);
    defer { unsafe { alloc.free(text); } }
    let cpath: [4096]u8 = undefined;
    @memcpy(cpath[0..filename.len], filename);
    cpath[filename.len] = 0;
    let c_ptr: [*:0]const u8 = undefined;
    unsafe { c_ptr = @ptrCast(&cpath); }
    const fp = std.c.fopen(c_ptr, "wb") orelse return false;
    defer * = std.c.fclose(fp);
    const written = std.c.fwrite(text.ptr, 1, text.len, fp);
    return written == text.len;
}

/// Append a single `GrainTableSegment` in `filmgrn1` syntax to `out`.
pub fn formatFilmGrainSegment(alloc: std.mem.Allocator, params: GrainTableSegment, out: *std.ArrayList(u8)): !void {
    try appendFmt(alloc, out, "E {d} {d} 1 {d} 1\n", .{ params.start_time, params.end_time, params.random_seed });
    const cfl: u8 = if (params.chroma_scaling_from_luma) 1 else 0;
    const ovl: u8 = if (params.overlap_flag) 1 else 0;
    try appendFmt(alloc, out, "\tp {d} {d} {d} {d} {d} {d} {d} {d} {d} {d} {d} {d}\n", .{
        params.ar_coeff_lag,
        params.ar_coeff_shift,
        params.grain_scale_shift,
        params.scaling_shift,
        cfl,
        ovl,
        params.cb_mult,
        params.cb_luma_mult,
        params.cb_offset,
        params.cr_mult,
        params.cr_luma_mult,
        params.cr_offset,
    });

    try appendFmt(alloc, out, "\tsY {d}", .{params.scaling_points_y.len});
    for (pt of params.scaling_points_y.slice()) {
        try appendFmt(alloc, out, " {d} {d}", .{ pt.x, pt.y });
    }
    try out.append(alloc, '\n');

    try appendFmt(alloc, out, "\tsCb {d}", .{params.scaling_points_cb.len});
    for (pt of params.scaling_points_cb.slice()) {
        try appendFmt(alloc, out, " {d} {d}", .{ pt.x, pt.y });
    }
    try out.append(alloc, '\n');

    try appendFmt(alloc, out, "\tsCr {d}", .{params.scaling_points_cr.len});
    for (pt of params.scaling_points_cr.slice()) {
        try appendFmt(alloc, out, " {d} {d}", .{ pt.x, pt.y });
    }
    try out.append(alloc, '\n');

    try out.appendSlice(alloc, "\tcY");
    for (c of params.ar_coeffs_y.slice()) {
        try appendFmt(alloc, out, " {d}", .{c});
    }
    try out.append(alloc, '\n');

    try out.appendSlice(alloc, "\tcCb");
    for (c of params.ar_coeffs_cb.slice()) {
        try appendFmt(alloc, out, " {d}", .{c});
    }
    try out.append(alloc, '\n');

    try out.appendSlice(alloc, "\tcCr");
    for (c of params.ar_coeffs_cr.slice()) {
        try appendFmt(alloc, out, " {d}", .{c});
    }
    try out.append(alloc, '\n');
}
