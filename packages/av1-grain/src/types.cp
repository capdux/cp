// Core AV1 film grain table types and video plane/frame containers
// mirroring `crates.io/av1-grain@0.5.0/src/{lib.rs,util.rs}`.

const std = @import("std");

/// Max number of luma scaling points for grain synthesis.
pub const NUM_Y_POINTS: usize = 14;
/// Max number of scaling points per chroma plane for grain synthesis.
pub const NUM_UV_POINTS: usize = 10;
/// Max number of luma AR coefficients for grain synthesis.
pub const NUM_Y_COEFFS: usize = 24;
/// Max number of chroma AR coefficients for grain synthesis.
pub const NUM_UV_COEFFS: usize = 25;
/// Deterministic starting seed for AV1 film grain synthesis.
pub const DEFAULT_GRAIN_SEED: u16 = 10956;

/// Single `[cutoff, scale]` pair for piecewise-linear grain scaling.
pub struct ScalingPoint {
    pub x: u8,
    pub y: u8,

    pub static fn new(x: u8, y: u8): ScalingPoint {
        return ScalingPoint { x: x, y: y };
    }

    pub fn eql(other: ScalingPoint): bool {
        return _.x == other.x and _.y == other.y;
    }
}

/// Fixed-capacity list of up to `NUM_Y_POINTS` (14) luma scaling points.
pub struct ScalingPointsY {
    pub data: [14]ScalingPoint,
    pub len: usize,

    pub static fn empty(): ScalingPointsY {
        return ScalingPointsY { data: std.mem.zeroes([14]ScalingPoint), len: 0 };
    }

    pub fn push(*_, pt: ScalingPoint): bool {
        if (_.len >= NUM_Y_POINTS) return false;
        _.data[_.len] = pt;
        _.len += 1;
        return true;
    }

    pub fn slice(): []const ScalingPoint {
        return _.data[0.._.len];
    }

    pub fn clear(*_) {
        _.len = 0;
    }
}

/// Fixed-capacity list of up to `NUM_UV_POINTS` (10) chroma scaling points.
pub struct ScalingPointsUv {
    pub data: [10]ScalingPoint,
    pub len: usize,

    pub static fn empty(): ScalingPointsUv {
        return ScalingPointsUv { data: std.mem.zeroes([10]ScalingPoint), len: 0 };
    }

    pub fn push(*_, pt: ScalingPoint): bool {
        if (_.len >= NUM_UV_POINTS) return false;
        _.data[_.len] = pt;
        _.len += 1;
        return true;
    }

    pub fn slice(): []const ScalingPoint {
        return _.data[0.._.len];
    }

    pub fn clear(*_) {
        _.len = 0;
    }
}

/// Fixed-capacity list of up to `NUM_Y_COEFFS` (24) luma AR coefficients.
pub struct ArCoeffsY {
    pub data: [24]i8,
    pub len: usize,

    pub static fn empty(): ArCoeffsY {
        return ArCoeffsY { data: std.mem.zeroes([24]i8), len: 0 };
    }

    pub fn push(*_, c: i8): bool {
        if (_.len >= NUM_Y_COEFFS) return false;
        _.data[_.len] = c;
        _.len += 1;
        return true;
    }

    pub fn slice(): []const i8 {
        return _.data[0.._.len];
    }
}

/// Fixed-capacity list of up to `NUM_UV_COEFFS` (25) chroma AR coefficients.
pub struct ArCoeffsUv {
    pub data: [25]i8,
    pub len: usize,

    pub static fn empty(): ArCoeffsUv {
        return ArCoeffsUv { data: std.mem.zeroes([25]i8), len: 0 };
    }

    pub fn push(*_, c: i8): bool {
        if (_.len >= NUM_UV_COEFFS) return false;
        _.data[_.len] = c;
        _.len += 1;
        return true;
    }

    pub fn slice(): []const i8 {
        return _.data[0.._.len];
    }
}

/// Specifies parameters for enabling decoder-side AV1 film grain synthesis for a video segment.
pub struct GrainTableSegment {
    pub start_time: u64,
    pub end_time: u64,
    pub scaling_points_y: ScalingPointsY,
    pub scaling_points_cb: ScalingPointsUv,
    pub scaling_points_cr: ScalingPointsUv,
    pub scaling_shift: u8,
    pub ar_coeff_lag: u8,
    pub ar_coeffs_y: ArCoeffsY,
    pub ar_coeffs_cb: ArCoeffsUv,
    pub ar_coeffs_cr: ArCoeffsUv,
    pub ar_coeff_shift: u8,
    pub cb_mult: u8,
    pub cb_luma_mult: u8,
    pub cb_offset: u16,
    pub cr_mult: u8,
    pub cr_luma_mult: u8,
    pub cr_offset: u16,
    pub overlap_flag: bool,
    pub chroma_scaling_from_luma: bool,
    pub grain_scale_shift: u8,
    pub random_seed: u16,

    pub static fn defaultSegment(start_time: u64, end_time: u64): GrainTableSegment {
        let cb = ArCoeffsUv.empty();
        * = cb.push(0);
        let cr = ArCoeffsUv.empty();
        * = cr.push(0);
        return GrainTableSegment {
            start_time: start_time,
            end_time: end_time,
            scaling_points_y: ScalingPointsY.empty(),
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
            chroma_scaling_from_luma: false,
            grain_scale_shift: 0,
            random_seed: DEFAULT_GRAIN_SEED,
        };
    }

    pub fn eql(other: GrainTableSegment): bool {
        if (_.start_time != other.start_time or _.end_time != other.end_time) return false;
        if (_.scaling_shift != other.scaling_shift or _.ar_coeff_lag != other.ar_coeff_lag) return false;
        if (_.ar_coeff_shift != other.ar_coeff_shift or _.grain_scale_shift != other.grain_scale_shift) return false;
        if (_.cb_mult != other.cb_mult or _.cb_luma_mult != other.cb_luma_mult or _.cb_offset != other.cb_offset) return false;
        if (_.cr_mult != other.cr_mult or _.cr_luma_mult != other.cr_luma_mult or _.cr_offset != other.cr_offset) return false;
        if (_.overlap_flag != other.overlap_flag or _.chroma_scaling_from_luma != other.chroma_scaling_from_luma) return false;
        if (_.random_seed != other.random_seed) return false;
        if (_.scaling_points_y.len != other.scaling_points_y.len) return false;
        if (_.scaling_points_cb.len != other.scaling_points_cb.len) return false;
        if (_.scaling_points_cr.len != other.scaling_points_cr.len) return false;
        if (_.ar_coeffs_y.len != other.ar_coeffs_y.len) return false;
        if (_.ar_coeffs_cb.len != other.ar_coeffs_cb.len) return false;
        if (_.ar_coeffs_cr.len != other.ar_coeffs_cr.len) return false;
        let i: usize = 0;
        while (i < _.scaling_points_y.len) {
            if (!_.scaling_points_y.data[i].eql(other.scaling_points_y.data[i])) return false;
            i += 1;
        }
        let j: usize = 0;
        while (j < _.scaling_points_cb.len) {
            if (!_.scaling_points_cb.data[j].eql(other.scaling_points_cb.data[j])) return false;
            j += 1;
        }
        let k: usize = 0;
        while (k < _.scaling_points_cr.len) {
            if (!_.scaling_points_cr.data[k].eql(other.scaling_points_cr.data[k])) return false;
            k += 1;
        }
        if (!std.mem.eql(i8, _.ar_coeffs_y.slice(), other.ar_coeffs_y.slice())) return false;
        if (!std.mem.eql(i8, _.ar_coeffs_cb.slice(), other.ar_coeffs_cb.slice())) return false;
        if (!std.mem.eql(i8, _.ar_coeffs_cr.slice(), other.ar_coeffs_cr.slice())) return false;
        return true;
    }
}

/// Rational framerate representation (`numer / denom`, e.g. `24000 / 1001`).
pub struct Rational64 {
    pub numer: i64,
    pub denom: i64,

    pub static fn new(numer: i64, denom: i64): Rational64 {
        std.debug.assert(denom > 0);
        return Rational64 { numer: numer, denom: denom };
    }
}

/// Video chroma subsampling layout.
pub enum ChromaSubsampling {
    Yuv420,
    Yuv422,
    Yuv444,
    Monochrome,

    pub fn xDec(): usize {
        if (_ == ChromaSubsampling.Yuv420 or _ == ChromaSubsampling.Yuv422) return 1;
        return 0;
    }

    pub fn yDec(): usize {
        if (_ == ChromaSubsampling.Yuv420) return 1;
        return 0;
    }
}

/// 8-bit video plane with optional padding/stride.
pub struct PlaneU8 {
    pub data: []u8,
    pub width: usize,
    pub height: usize,
    pub stride: usize,
    pub origin: usize,
    pub xdec: usize,
    pub ydec: usize,

    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize, xdec: usize, ydec: usize): !PlaneU8 {
        const buf = try unsafe { alloc.alloc(u8, width * height) };
        @memset(buf, 0);
        return PlaneU8 {
            data: buf,
            width: width,
            height: height,
            stride: width,
            origin: 0,
            xdec: xdec,
            ydec: ydec,
        };
    }

    pub fn pixelAt(x: usize, y: usize): u8 {
        return _.data[_.origin + y * _.stride + x];
    }

    pub fn setPixel(*_, x: usize, y: usize, val: u8) {
        _.data[_.origin + y * _.stride + x] = val;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = _.data[0..0];
        }
    }
}

/// 16-bit (10/12-bit) video plane.
pub struct PlaneU16 {
    pub data: []u16,
    pub width: usize,
    pub height: usize,
    pub stride: usize,
    pub origin: usize,
    pub xdec: usize,
    pub ydec: usize,

    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize, xdec: usize, ydec: usize): !PlaneU16 {
        const buf = try unsafe { alloc.alloc(u16, width * height) };
        @memset(buf, 0);
        return PlaneU16 {
            data: buf,
            width: width,
            height: height,
            stride: width,
            origin: 0,
            xdec: xdec,
            ydec: ydec,
        };
    }

    pub fn pixelAt(x: usize, y: usize): u16 {
        return _.data[_.origin + y * _.stride + x];
    }

    pub fn setPixel(*_, x: usize, y: usize, val: u16) {
        _.data[_.origin + y * _.stride + x] = val;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = _.data[0..0];
        }
    }
}

/// 8-bit YUV video frame.
pub struct FrameU8 {
    pub y_plane: PlaneU8,
    pub u_plane: PlaneU8?,
    pub v_plane: PlaneU8?,
    pub subsampling: ChromaSubsampling,

    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize, subsampling: ChromaSubsampling): !FrameU8 {
        let y = try PlaneU8.init(alloc, width, height, 0, 0);
        errdefer y.deinit(alloc);
        if (subsampling == ChromaSubsampling.Monochrome) {
            return FrameU8 { y_plane: y, u_plane: null, v_plane: null, subsampling: subsampling };
        }
        const cw = (width + subsampling.xDec()) >> @as(u6, @intCast(subsampling.xDec()));
        const ch = (height + subsampling.yDec()) >> @as(u6, @intCast(subsampling.yDec()));
        let u = try PlaneU8.init(alloc, cw, ch, subsampling.xDec(), subsampling.yDec());
        errdefer u.deinit(alloc);
        let v = try PlaneU8.init(alloc, cw, ch, subsampling.xDec(), subsampling.yDec());
        return FrameU8 { y_plane: y, u_plane: u, v_plane: v, subsampling: subsampling };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.y_plane.deinit(alloc);
        if (_.u_plane != null) {
            let u = _.u_plane.?;
            u.deinit(alloc);
            _.u_plane = null;
        }
        if (_.v_plane != null) {
            let v = _.v_plane.?;
            v.deinit(alloc);
            _.v_plane = null;
        }
    }
}

/// 16-bit (10/12-bit) YUV video frame.
pub struct FrameU16 {
    pub y_plane: PlaneU16,
    pub u_plane: PlaneU16?,
    pub v_plane: PlaneU16?,
    pub subsampling: ChromaSubsampling,

    pub static fn init(alloc: std.mem.Allocator, width: usize, height: usize, subsampling: ChromaSubsampling): !FrameU16 {
        let y = try PlaneU16.init(alloc, width, height, 0, 0);
        errdefer y.deinit(alloc);
        if (subsampling == ChromaSubsampling.Monochrome) {
            return FrameU16 { y_plane: y, u_plane: null, v_plane: null, subsampling: subsampling };
        }
        const cw = (width + subsampling.xDec()) >> @as(u6, @intCast(subsampling.xDec()));
        const ch = (height + subsampling.yDec()) >> @as(u6, @intCast(subsampling.yDec()));
        let u = try PlaneU16.init(alloc, cw, ch, subsampling.xDec(), subsampling.yDec());
        errdefer u.deinit(alloc);
        let v = try PlaneU16.init(alloc, cw, ch, subsampling.xDec(), subsampling.yDec());
        return FrameU16 { y_plane: y, u_plane: u, v_plane: v, subsampling: subsampling };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.y_plane.deinit(alloc);
        if (_.u_plane != null) {
            let u = _.u_plane.?;
            u.deinit(alloc);
            _.u_plane = null;
        }
        if (_.v_plane != null) {
            let v = _.v_plane.?;
            v.deinit(alloc);
            _.v_plane = null;
        }
    }
}

/// Downscale a 10/12/16-bit `FrameU16` into an 8-bit `FrameU8` (mirrors `util::frame_into_u8`).
pub fn frameU16ToU8(alloc: std.mem.Allocator, src: *const FrameU16, bit_depth: usize): !FrameU8 {
    let y = try planeU16ToU8(alloc, &src.y_plane, bit_depth);
    errdefer y.deinit(alloc);
    if (src.subsampling == ChromaSubsampling.Monochrome) {
        return FrameU8 { y_plane: y, u_plane: null, v_plane: null, subsampling: src.subsampling };
    }
    let u_opt: PlaneU8? = null;
    let v_opt: PlaneU8? = null;
    if (su := src.u_plane) {
        u_opt = try planeU16ToU8(alloc, &su, bit_depth);
    }
    if (sv := src.v_plane) {
        v_opt = try planeU16ToU8(alloc, &sv, bit_depth);
    }
    return FrameU8 { y_plane: y, u_plane: u_opt, v_plane: v_opt, subsampling: src.subsampling };
}

/// Downscale a 10/12/16-bit `PlaneU16` into an 8-bit `PlaneU8` (`pix >> (bit_depth - 8)`).
pub fn planeU16ToU8(alloc: std.mem.Allocator, src: *const PlaneU16, bit_depth: usize): !PlaneU8 {
    std.debug.assert(bit_depth > 8 and bit_depth <= 16);
    const shift: u4 = @as(u4, @intCast(bit_depth - 8));
    let dst = try PlaneU8.init(alloc, src.width, src.height, src.xdec, src.ydec);
    let y: usize = 0;
    while (y < src.height) {
        let x: usize = 0;
        while (x < src.width) {
            dst.setPixel(x, y, @as(u8, @intCast((src.pixelAt(x, y) >> shift) & 0xFF)));
            x += 1;
        }
        y += 1;
    }
    return dst;
}
