// @cap/pano360 — 360-degree equirectangular & spherical camera projection math,
// bilinear rectilinear face extraction, cubemap face sampling, and inverse-perspective
// spherical back-projection stitching.
// Pure Safe CP, zero unsafe, zero FFI, Strict-RAII compliant.

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub const PI: f64 = 3.14159265358979323846;
pub const TWO_PI: f64 = 6.28318530717958647692;
pub const HALF_PI: f64 = 1.57079632679489661923;
pub const DEG_TO_RAD: f64 = 0.017453292519943295769;
pub const RAD_TO_DEG: f64 = 57.2957795130823208768;

pub err PanoError {
    InvalidDimensions,
    OutOfBounds,
    InvalidFov,
    InvalidBufferSize,
    OutOfMemory,
}

pub enum CubeFace {
    PosX,
    NegX,
    PosY,
    NegY,
    PosZ,
    NegZ,
}

pub fn clampF64(val: f64, lo: f64, hi: f64): f64 {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

/// Wraps an angle in degrees into [-180.0, 180.0).
pub fn wrapYawDeg(deg: f64): f64 {
    let a = @rem(deg + 180.0, 360.0);
    if (a < 0.0) {
        a += 360.0;
    }
    return a - 180.0;
}

/// Computes the signed shortest angular delta from `start_deg` to `end_deg` in [-180, 180].
pub fn shortestYawDeltaDeg(start_deg: f64, end_deg: f64): f64 {
    let d = wrapYawDeg(end_deg - start_deg);
    if (d <= -180.0) return d + 360.0;
    return d;
}

/// Wraps a normalized horizontal UV coordinate into [0.0, 1.0).
pub fn wrapUnit(u: f64): f64 {
    let w = @rem(u, 1.0);
    if (w < 0.0) {
        w += 1.0;
    }
    if (w >= 1.0) return 0.0;
    return w;
}

// ============================================================================
// Core Geometric Primitives
// ============================================================================

pub struct Vec3 {
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub z: f64 = 0.0;

    pub static fn init(x: f64, y: f64, z: f64): Vec3 {
        return Vec3{ x: x, y: y, z: z };
    }

    pub fn add(other: Vec3): Vec3 {
        return Vec3{ x: _.x + other.x, y: _.y + other.y, z: _.z + other.z };
    }

    pub fn sub(other: Vec3): Vec3 {
        return Vec3{ x: _.x - other.x, y: _.y - other.y, z: _.z - other.z };
    }

    pub fn scale(s: f64): Vec3 {
        return Vec3{ x: _.x * s, y: _.y * s, z: _.z * s };
    }

    pub fn negate(): Vec3 {
        return Vec3{ x: -_.x, y: -_.y, z: -_.z };
    }

    pub fn dot(other: Vec3): f64 {
        return _.x * other.x + _.y * other.y + _.z * other.z;
    }

    pub fn cross(other: Vec3): Vec3 {
        return Vec3{
            x: _.y * other.z - _.z * other.y,
            y: _.z * other.x - _.x * other.z,
            z: _.x * other.y - _.y * other.x,
        };
    }

    pub fn lenSq(): f64 {
        return _.x * _.x + _.y * _.y + _.z * _.z;
    }

    pub fn len(): f64 {
        return std.math.sqrt(_.lenSq());
    }

    pub fn normalize(): Vec3 {
        const l = _.len();
        if (l <= 1e-15) {
            return Vec3{ x: 1.0, y: 0.0, z: 0.0 };
        }
        const inv = 1.0 / l;
        return Vec3{ x: _.x * inv, y: _.y * inv, z: _.z * inv };
    }

    pub fn lerp(other: Vec3, t: f64): Vec3 {
        const inv = 1.0 - t;
        return Vec3{
            x: _.x * inv + other.x * t,
            y: _.y * inv + other.y * t,
            z: _.z * inv + other.z * t,
        };
    }

    pub fn angleToRad(other: Vec3): f64 {
        const a = _.normalize();
        const b = other.normalize();
        return std.math.acos(clampF64(a.dot(b), -1.0, 1.0));
    }

    pub fn angleToDeg(other: Vec3): f64 {
        return _.angleToRad(other) * RAD_TO_DEG;
    }
}

pub struct SphericalCoord {
    pub yaw_deg: f64 = 0.0;
    pub pitch_deg: f64 = 0.0;

    pub static fn init(yaw_deg: f64, pitch_deg: f64): SphericalCoord {
        return SphericalCoord{
            yaw_deg: wrapYawDeg(yaw_deg),
            pitch_deg: clampF64(pitch_deg, -90.0, 90.0),
        };
    }

    pub fn normalize(): SphericalCoord {
        return SphericalCoord{
            yaw_deg: wrapYawDeg(_.yaw_deg),
            pitch_deg: clampF64(_.pitch_deg, -90.0, 90.0),
        };
    }

    pub fn toVec3(): Vec3 {
        return sphericalToVec3(_.*);
    }

    pub static fn fromVec3(dir: Vec3): SphericalCoord {
        return vec3ToSpherical(dir);
    }

    pub fn angularDistanceDeg(other: SphericalCoord): f64 {
        return sphericalToVec3(_.*).angleToDeg(sphericalToVec3(other));
    }
}

pub struct UvCoord {
    pub u: f64 = 0.5;
    pub v: f64 = 0.5;

    pub static fn init(u: f64, v: f64): UvCoord {
        return UvCoord{
            u: wrapUnit(u),
            v: clampF64(v, 0.0, 1.0),
        };
    }

    pub fn wrapU(): f64 {
        return wrapUnit(_.u);
    }

    pub fn clampV(): f64 {
        return clampF64(_.v, 0.0, 1.0);
    }

    pub static fn fromPixel(px: f64, py: f64, width: u32, height: u32): UvCoord {
        const fw = if (width == 0) 1.0 else (width as f64);
        const fh = if (height == 0) 1.0 else (height as f64);
        return UvCoord.init((px + 0.5) / fw, (py + 0.5) / fh);
    }
}

pub struct ScreenPoint {
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub ndc_x: f64 = 0.0;
    pub ndc_y: f64 = 0.0;
    pub visible: bool = false;
    pub depth: f64 = 0.0;
}

pub struct CameraBasis {
    pub forward: Vec3;
    pub right: Vec3;
    pub up: Vec3;
}

// ============================================================================
// Spherical <-> Vec3 <-> Equirectangular UV Exact Projections
// ============================================================================

/// Converts spherical coordinates (yaw_deg=0 -> +X, yaw_deg=90 -> +Z, pitch_deg=90 -> +Y)
/// to a unit 3D direction vector. Matches Three.js SphereGeometry convention in CapBIM staging.
pub fn sphericalToVec3(coord: SphericalCoord): Vec3 {
    const pitch_rad = clampF64(coord.pitch_deg, -90.0, 90.0) * DEG_TO_RAD;
    const yaw_rad = coord.yaw_deg * DEG_TO_RAD;
    const cos_p = std.math.cos(pitch_rad);
    const sin_p = std.math.sin(pitch_rad);
    const cos_y = std.math.cos(yaw_rad);
    const sin_y = std.math.sin(yaw_rad);
    return Vec3{
        x: cos_p * cos_y,
        y: sin_p,
        z: cos_p * sin_y,
    };
}

/// Converts a 3D direction vector to spherical coordinates (yaw in [-180, 180), pitch in [-90, 90]).
pub fn vec3ToSpherical(dir: Vec3): SphericalCoord {
    const n = dir.normalize();
    const pitch_rad = std.math.asin(clampF64(n.y, -1.0, 1.0));
    const yaw_rad = std.math.atan2(n.z, n.x);
    return SphericalCoord{
        yaw_deg: wrapYawDeg(yaw_rad * RAD_TO_DEG),
        pitch_deg: clampF64(pitch_rad * RAD_TO_DEG, -90.0, 90.0),
    };
}

/// Converts equirectangular UV (u in [0, 1), v in [0, 1], center u=0.5,v=0.5 -> +X)
/// to a unit 3D direction vector.
pub fn equirectUvToVec3(uv: UvCoord): Vec3 {
    const u = wrapUnit(uv.u);
    const v = clampF64(uv.v, 0.0, 1.0);
    const phi = u * TWO_PI;
    const theta = v * PI;
    const sin_t = std.math.sin(theta);
    const cos_t = std.math.cos(theta);
    return Vec3{
        x: -std.math.cos(phi) * sin_t,
        y: cos_t,
        z: -std.math.sin(phi) * sin_t,
    };
}

/// Converts a 3D direction vector to equirectangular UV (u in [0, 1), v in [0, 1]).
/// Exact inverse of `equirectUvToVec3`.
pub fn vec3ToEquirectUv(dir: Vec3): UvCoord {
    const n = dir.normalize();
    const theta = std.math.acos(clampF64(n.y, -1.0, 1.0));
    let phi = std.math.atan2(-n.z, -n.x);
    if (phi < 0.0) {
        phi += TWO_PI;
    }
    return UvCoord{
        u: wrapUnit(phi / TWO_PI),
        v: clampF64(theta / PI, 0.0, 1.0),
    };
}

pub fn sphericalToEquirectUv(coord: SphericalCoord): UvCoord {
    return vec3ToEquirectUv(sphericalToVec3(coord));
}

pub fn equirectUvToSpherical(uv: UvCoord): SphericalCoord {
    return vec3ToSpherical(equirectUvToVec3(uv));
}

// ============================================================================
// Panorama Camera Controller (Clamping + Smooth Damping)
// ============================================================================

pub struct PanoCamera {
    pub yaw_deg: f64 = 0.0;
    pub pitch_deg: f64 = 0.0;
    pub fov_deg: f64 = 72.0;
    pub target_yaw_deg: f64 = 0.0;
    pub target_pitch_deg: f64 = 0.0;
    pub target_fov_deg: f64 = 72.0;
    pub min_pitch_deg: f64 = -85.0;
    pub max_pitch_deg: f64 = 85.0;
    pub min_fov_deg: f64 = 35.0;
    pub max_fov_deg: f64 = 110.0;
    pub damping: f64 = 0.14;
    pub auto_pan: bool = false;
    pub auto_pan_speed_deg: f64 = 4.2;

    pub static fn init(yaw_deg: f64, pitch_deg: f64, fov_deg: f64): PanoCamera {
        const y = wrapYawDeg(yaw_deg);
        const p = clampF64(pitch_deg, -85.0, 85.0);
        const f = clampF64(fov_deg, 35.0, 110.0);
        return PanoCamera{
            yaw_deg: y,
            pitch_deg: p,
            fov_deg: f,
            target_yaw_deg: y,
            target_pitch_deg: p,
            target_fov_deg: f,
            min_pitch_deg: -85.0,
            max_pitch_deg: 85.0,
            min_fov_deg: 35.0,
            max_fov_deg: 110.0,
            damping: 0.14,
            auto_pan: false,
            auto_pan_speed_deg: 4.2,
        };
    }

    pub fn withLimits(*_, min_pitch: f64, max_pitch: f64, min_fov: f64, max_fov: f64) {
        _.min_pitch_deg = clampF64(min_pitch, -89.9, 0.0);
        _.max_pitch_deg = clampF64(max_pitch, 0.0, 89.9);
        _.min_fov_deg = clampF64(min_fov, 10.0, 140.0);
        _.max_fov_deg = clampF64(max_fov, _.min_fov_deg, 150.0);
        _.pitch_deg = clampF64(_.pitch_deg, _.min_pitch_deg, _.max_pitch_deg);
        _.target_pitch_deg = clampF64(_.target_pitch_deg, _.min_pitch_deg, _.max_pitch_deg);
        _.fov_deg = clampF64(_.fov_deg, _.min_fov_deg, _.max_fov_deg);
        _.target_fov_deg = clampF64(_.target_fov_deg, _.min_fov_deg, _.max_fov_deg);
    }

    pub fn setImmediate(*_, yaw_deg: f64, pitch_deg: f64, fov_deg: f64) {
        _.yaw_deg = wrapYawDeg(yaw_deg);
        _.pitch_deg = clampF64(pitch_deg, _.min_pitch_deg, _.max_pitch_deg);
        _.fov_deg = clampF64(fov_deg, _.min_fov_deg, _.max_fov_deg);
        _.target_yaw_deg = _.yaw_deg;
        _.target_pitch_deg = _.pitch_deg;
        _.target_fov_deg = _.fov_deg;
    }

    pub fn setTarget(*_, yaw_deg: f64, pitch_deg: f64, fov_deg: f64) {
        _.target_yaw_deg = wrapYawDeg(yaw_deg);
        _.target_pitch_deg = clampF64(pitch_deg, _.min_pitch_deg, _.max_pitch_deg);
        _.target_fov_deg = clampF64(fov_deg, _.min_fov_deg, _.max_fov_deg);
    }

    pub fn panByDeltaDeg(*_, delta_yaw: f64, delta_pitch: f64) {
        _.auto_pan = false;
        _.target_yaw_deg = wrapYawDeg(_.target_yaw_deg + delta_yaw);
        _.target_pitch_deg = clampF64(_.target_pitch_deg + delta_pitch, _.min_pitch_deg, _.max_pitch_deg);
    }

    /// Drag gesture handler matching browser panorama interaction (dragging right rotates view left).
    pub fn panByPixels(*_, dx: f64, dy: f64, viewport_h: f64) {
        const ref_h = if (viewport_h > 1.0) viewport_h else 420.0;
        const sens = _.fov_deg / ref_h;
        _.panByDeltaDeg(-dx * sens, dy * sens);
    }

    pub fn zoomBy(*_, delta_fov: f64) {
        _.target_fov_deg = clampF64(_.target_fov_deg + delta_fov, _.min_fov_deg, _.max_fov_deg);
    }

    /// Advances smooth exponential damping by `dt_sec` seconds (frame-rate independent).
    pub fn step(*_, dt_sec: f64) {
        if (dt_sec <= 0.0) return;
        if (_.auto_pan) {
            _.target_yaw_deg = wrapYawDeg(_.target_yaw_deg + _.auto_pan_speed_deg * dt_sec);
        }
        // Convert per-60Hz-frame damping factor to continuous-time exponential decay
        const damp_clamped = clampF64(_.damping, 0.01, 0.999);
        const rate = -std.math.log(f64, std.math.e, 1.0 - damp_clamped) * 60.0;
        const alpha = 1.0 - std.math.exp(-rate * dt_sec);

        const dyaw = shortestYawDeltaDeg(_.yaw_deg, _.target_yaw_deg);
        _.yaw_deg = wrapYawDeg(_.yaw_deg + dyaw * alpha);
        _.pitch_deg = clampF64(_.pitch_deg + (_.target_pitch_deg - _.pitch_deg) * alpha, _.min_pitch_deg, _.max_pitch_deg);
        _.fov_deg = clampF64(_.fov_deg + (_.target_fov_deg - _.fov_deg) * alpha, _.min_fov_deg, _.max_fov_deg);
    }

    /// Single 60fps tick damping step matching Three.js `requestAnimationFrame` loop.
    pub fn stepFixed(*_) {
        if (_.auto_pan) {
            _.target_yaw_deg = wrapYawDeg(_.target_yaw_deg + _.auto_pan_speed_deg / 60.0);
        }
        const alpha = clampF64(_.damping, 0.01, 1.0);
        const dyaw = shortestYawDeltaDeg(_.yaw_deg, _.target_yaw_deg);
        _.yaw_deg = wrapYawDeg(_.yaw_deg + dyaw * alpha);
        _.pitch_deg = clampF64(_.pitch_deg + (_.target_pitch_deg - _.pitch_deg) * alpha, _.min_pitch_deg, _.max_pitch_deg);
        _.fov_deg = clampF64(_.fov_deg + (_.target_fov_deg - _.fov_deg) * alpha, _.min_fov_deg, _.max_fov_deg);
    }

    pub fn isSettled(eps: f64): bool {
        const dy = @abs(shortestYawDeltaDeg(_.yaw_deg, _.target_yaw_deg));
        const dp = @abs(_.target_pitch_deg - _.pitch_deg);
        const df = @abs(_.target_fov_deg - _.fov_deg);
        return dy <= eps && dp <= eps && df <= eps;
    }

    pub fn spherical(): SphericalCoord {
        return SphericalCoord.init(_.yaw_deg, _.pitch_deg);
    }

    pub fn lookDirection(): Vec3 {
        return sphericalToVec3(_.spherical());
    }

    pub fn basis(): CameraBasis {
        const fwd = _.lookDirection().normalize();
        const world_up = Vec3.init(0.0, 1.0, 0.0);
        let right = fwd.cross(world_up);
        if (right.lenSq() < 1e-10) {
            const yr = _.yaw_deg * DEG_TO_RAD;
            right = Vec3.init(-std.math.sin(yr), 0.0, std.math.cos(yr)).normalize();
        } else {
            right = right.normalize();
        }
        const up = right.cross(fwd).normalize();
        return CameraBasis{ forward: fwd, right: right, up: up };
    }
}

// ============================================================================
// Perspective Screen <-> 3D Ray / Spherical Projection
// ============================================================================

/// Projects a 3D direction vector onto a perspective viewport of size (viewport_w x viewport_h).
pub fn projectVec3ToScreen(dir: Vec3, cam: PanoCamera, viewport_w: f64, viewport_h: f64): ScreenPoint {
    if (viewport_w <= 0.0 || viewport_h <= 0.0) {
        return ScreenPoint{};
    }
    const n = dir.normalize();
    const b = cam.basis();
    const f_dot = n.dot(b.forward);
    if (f_dot <= 1e-6) {
        return ScreenPoint{
            x: 0.0,
            y: 0.0,
            ndc_x: 0.0,
            ndc_y: 0.0,
            visible: false,
            depth: f_dot,
        };
    }

    const aspect = viewport_w / viewport_h;
    const half_tan_y = std.math.tan(clampF64(cam.fov_deg, 1.0, 179.0) * DEG_TO_RAD * 0.5);
    const half_tan_x = half_tan_y * aspect;

    const ndc_x = n.dot(b.right) / (f_dot * half_tan_x);
    const ndc_y = n.dot(b.up) / (f_dot * half_tan_y);
    const sx = (ndc_x * 0.5 + 0.5) * viewport_w;
    const sy = (0.5 - ndc_y * 0.5) * viewport_h;
    const vis = ndc_x >= -1.0 && ndc_x <= 1.0 && ndc_y >= -1.0 && ndc_y <= 1.0;

    return ScreenPoint{
        x: sx,
        y: sy,
        ndc_x: ndc_x,
        ndc_y: ndc_y,
        visible: vis,
        depth: f_dot,
    };
}

pub fn projectSphericalToScreen(coord: SphericalCoord, cam: PanoCamera, viewport_w: f64, viewport_h: f64): ScreenPoint {
    return projectVec3ToScreen(sphericalToVec3(coord), cam, viewport_w, viewport_h);
}

/// Unprojects a screen pixel coordinate (px, py) into a unit 3D direction vector.
/// Exact inverse of `projectVec3ToScreen`.
pub fn screenToVec3(px: f64, py: f64, cam: PanoCamera, viewport_w: f64, viewport_h: f64): Vec3 {
    const w = if (viewport_w > 0.0) viewport_w else 1.0;
    const h = if (viewport_h > 0.0) viewport_h else 1.0;
    const ndc_x = (px / w) * 2.0 - 1.0;
    const ndc_y = 1.0 - (py / h) * 2.0;

    const aspect = w / h;
    const half_tan_y = std.math.tan(clampF64(cam.fov_deg, 1.0, 179.0) * DEG_TO_RAD * 0.5);
    const half_tan_x = half_tan_y * aspect;

    const b = cam.basis();
    const ray = b.forward
        .add(b.right.scale(ndc_x * half_tan_x))
        .add(b.up.scale(ndc_y * half_tan_y));
    return ray.normalize();
}

pub fn screenToSpherical(px: f64, py: f64, cam: PanoCamera, viewport_w: f64, viewport_h: f64): SphericalCoord {
    return vec3ToSpherical(screenToVec3(px, py, cam, viewport_w, viewport_h));
}

// ============================================================================
// Bilinear Equirectangular Sampling, Rectilinear / Cubemap Extraction & Stitching
// ============================================================================

fn clampByte(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (@round(v)) as u8;
}

/// Seam-safe bilinear RGBA8 sampler on an equirectangular image (wraps U horizontally, clamps V vertically).
pub fn sampleEquirectBilinear(equirect_rgba: []const u8, eq_w: u32, eq_h: u32, uv: UvCoord): [4]u8 {
    if (eq_w == 0 || eq_h == 0) return [0, 0, 0, 255];
    const expected = (eq_w as usize) * (eq_h as usize) * 4;
    if (equirect_rgba.len < expected) return [0, 0, 0, 255];

    const fw = eq_w as f64;
    const fh = eq_h as f64;
    const u = wrapUnit(uv.u);
    const v = clampF64(uv.v, 0.0, 1.0);

    const fx = u * fw - 0.5;
    const fy = v * fh - 0.5;
    const ix0 = @floor(fx) as i64;
    const iy0 = @floor(fy) as i64;
    const tx = fx - (ix0 as f64);
    const ty = fy - (iy0 as f64);

    const w_i64 = eq_w as i64;
    const h_i64 = eq_h as i64;
    const x0 = (@mod(ix0, w_i64)) as usize;
    const x1 = (@mod(ix0 + 1, w_i64)) as usize;
    const y0_clamped = if (iy0 < 0) 0 else if (iy0 >= h_i64) (h_i64 - 1) else iy0;
    const y1_clamped = if (iy0 + 1 < 0) 0 else if (iy0 + 1 >= h_i64) (h_i64 - 1) else (iy0 + 1);
    const y0 = y0_clamped as usize;
    const y1 = y1_clamped as usize;

    const stride = eq_w as usize;
    const off00 = (y0 * stride + x0) * 4;
    const off10 = (y0 * stride + x1) * 4;
    const off01 = (y1 * stride + x0) * 4;
    const off11 = (y1 * stride + x1) * 4;

    const w00 = (1.0 - tx) * (1.0 - ty);
    const w10 = tx * (1.0 - ty);
    const w01 = (1.0 - tx) * ty;
    const w11 = tx * ty;

    let out: [4]u8 = [0, 0, 0, 255];
    let c: usize = 0;
    while (c < 4) : (c += 1) {
        const val = (equirect_rgba[off00 + c] as f64) * w00 +
            (equirect_rgba[off10 + c] as f64) * w10 +
            (equirect_rgba[off01 + c] as f64) * w01 +
            (equirect_rgba[off11 + c] as f64) * w11;
        out[c] = clampByte(val);
    }
    return out;
}

fn extractRectilinearWithBasis(
    alloc: std.mem.Allocator,
    equirect_rgba: []const u8,
    eq_w: u32,
    eq_h: u32,
    basis: CameraBasis,
    fov_deg: f64,
    out_w: u32,
    out_h: u32,
): PanoError!OwnedBytes {
    if (eq_w == 0 || eq_h == 0 || out_w == 0 || out_h == 0) {
        return PanoError.InvalidDimensions;
    }
    if (fov_deg <= 1.0 || fov_deg >= 179.0) {
        return PanoError.InvalidFov;
    }
    const req_in = (eq_w as usize) * (eq_h as usize) * 4;
    if (equirect_rgba.len < req_in) {
        return PanoError.InvalidBufferSize;
    }

    const total_bytes = (out_w as usize) * (out_h as usize) * 4;
    let out = OwnedBytes.init(alloc);
    out.reserve(total_bytes) catch return PanoError.OutOfMemory;

    const fw = out_w as f64;
    const fh = out_h as f64;
    const aspect = fw / fh;
    const half_tan_y = std.math.tan(fov_deg * DEG_TO_RAD * 0.5);
    const half_tan_x = half_tan_y * aspect;

    let py: u32 = 0;
    while (py < out_h) : (py += 1) {
        const ndc_y = 1.0 - (((py as f64) + 0.5) / fh) * 2.0;
        const up_term = basis.up.scale(ndc_y * half_tan_y);
        let px: u32 = 0;
        while (px < out_w) : (px += 1) {
            const ndc_x = (((px as f64) + 0.5) / fw) * 2.0 - 1.0;
            const ray = basis.forward.add(basis.right.scale(ndc_x * half_tan_x)).add(up_term).normalize();
            const uv = vec3ToEquirectUv(ray);
            const rgba = sampleEquirectBilinear(equirect_rgba, eq_w, eq_h, uv);
            out.appendSlice(rgba[0..4]) catch return PanoError.OutOfMemory;
        }
    }
    return out;
}

/// Extracts a distortion-free rectilinear viewport crop (RGBA8) from an equirectangular 360 image.
pub fn extractRectilinearFace(
    alloc: std.mem.Allocator,
    equirect_rgba: []const u8,
    eq_w: u32,
    eq_h: u32,
    cam: PanoCamera,
    out_w: u32,
    out_h: u32,
): PanoError!OwnedBytes {
    return extractRectilinearWithBasis(alloc, equirect_rgba, eq_w, eq_h, cam.basis(), cam.fov_deg, out_w, out_h);
}

/// Extracts one of the 6 standard 90-degree FOV cubemap faces (RGBA8) from an equirectangular image.
pub fn extractCubeFace(
    alloc: std.mem.Allocator,
    equirect_rgba: []const u8,
    eq_w: u32,
    eq_h: u32,
    face: CubeFace,
    face_size: u32,
): PanoError!OwnedBytes {
    let basis = CameraBasis{
        forward: Vec3.init(1.0, 0.0, 0.0),
        right: Vec3.init(0.0, 0.0, 1.0),
        up: Vec3.init(0.0, 1.0, 0.0),
    };
    if (face == CubeFace.NegX) {
        basis = CameraBasis{
            forward: Vec3.init(-1.0, 0.0, 0.0),
            right: Vec3.init(0.0, 0.0, -1.0),
            up: Vec3.init(0.0, 1.0, 0.0),
        };
    } else if (face == CubeFace.PosY) {
        basis = CameraBasis{
            forward: Vec3.init(0.0, 1.0, 0.0),
            right: Vec3.init(0.0, 0.0, 1.0),
            up: Vec3.init(-1.0, 0.0, 0.0),
        };
    } else if (face == CubeFace.NegY) {
        basis = CameraBasis{
            forward: Vec3.init(0.0, -1.0, 0.0),
            right: Vec3.init(0.0, 0.0, 1.0),
            up: Vec3.init(1.0, 0.0, 0.0),
        };
    } else if (face == CubeFace.PosZ) {
        basis = CameraBasis{
            forward: Vec3.init(0.0, 0.0, 1.0),
            right: Vec3.init(-1.0, 0.0, 0.0),
            up: Vec3.init(0.0, 1.0, 0.0),
        };
    } else if (face == CubeFace.NegZ) {
        basis = CameraBasis{
            forward: Vec3.init(0.0, 0.0, -1.0),
            right: Vec3.init(1.0, 0.0, 0.0),
            up: Vec3.init(0.0, 1.0, 0.0),
        };
    }
    return extractRectilinearWithBasis(alloc, equirect_rgba, eq_w, eq_h, basis, 90.0, face_size, face_size);
}

/// Inverse-perspective spherical back-projection: stitches an AI-edited rectilinear patch (RGBA8)
/// with a feathered single-channel alpha mask (`mask_alpha`, 1 byte per pixel) seamlessly back
/// into an equirectangular 360 RGBA8 buffer.
pub fn stitchRectilinearPatch(
    equirect_rgba: []u8,
    eq_w: u32,
    eq_h: u32,
    patch_rgba: []const u8,
    mask_alpha: []const u8,
    patch_w: u32,
    patch_h: u32,
    cam: PanoCamera,
): PanoError!void {
    if (eq_w == 0 || eq_h == 0 || patch_w == 0 || patch_h == 0) {
        return PanoError.InvalidDimensions;
    }
    if (cam.fov_deg <= 1.0 || cam.fov_deg >= 179.0) {
        return PanoError.InvalidFov;
    }
    if (equirect_rgba.len < (eq_w as usize) * (eq_h as usize) * 4) {
        return PanoError.InvalidBufferSize;
    }
    const patch_px = (patch_w as usize) * (patch_h as usize);
    if (patch_rgba.len < patch_px * 4 || mask_alpha.len < patch_px) {
        return PanoError.InvalidBufferSize;
    }

    const basis = cam.basis();
    const aspect = (patch_w as f64) / (patch_h as f64);
    const half_tan_y = std.math.tan(cam.fov_deg * DEG_TO_RAD * 0.5);
    const half_tan_x = half_tan_y * aspect;
    const max_px = (patch_w - 1) as f64;
    const max_py = (patch_h - 1) as f64;
    const pw_usize = patch_w as usize;
    const eq_w_usize = eq_w as usize;
    const fw = eq_w as f64;
    const fh = eq_h as f64;

    let ey: u32 = 0;
    while (ey < eq_h) : (ey += 1) {
        const theta = (((ey as f64) + 0.5) / fh) * PI;
        const sin_t = std.math.sin(theta);
        const dy = std.math.cos(theta);
        const row_off = (ey as usize) * eq_w_usize;

        let ex: u32 = 0;
        while (ex < eq_w) : (ex += 1) {
            const phi = (((ex as f64) + 0.5) / fw) * TWO_PI;
            const dx = -std.math.cos(phi) * sin_t;
            const dz = -std.math.sin(phi) * sin_t;

            const f_dot = dx * basis.forward.x + dy * basis.forward.y + dz * basis.forward.z;
            if (f_dot <= 0.08) continue;

            const ndc_x = (dx * basis.right.x + dy * basis.right.y + dz * basis.right.z) / (f_dot * half_tan_x);
            if (ndc_x < -1.0 || ndc_x > 1.0) continue;
            const ndc_y = (dx * basis.up.x + dy * basis.up.y + dz * basis.up.z) / (f_dot * half_tan_y);
            if (ndc_y < -1.0 || ndc_y > 1.0) continue;

            const fx = (ndc_x * 0.5 + 0.5) * max_px;
            const fy = (0.5 - ndc_y * 0.5) * max_py;
            const x0 = (@floor(fx)) as usize;
            const y0 = (@floor(fy)) as usize;
            const x1 = if (x0 + 1 < pw_usize) (x0 + 1) else x0;
            const y1 = if (y0 + 1 < (patch_h as usize)) (y0 + 1) else y0;
            const tx = fx - (x0 as f64);
            const ty = fy - (y0 as f64);

            const w00 = (1.0 - tx) * (1.0 - ty);
            const w10 = tx * (1.0 - ty);
            const w01 = (1.0 - tx) * ty;
            const w11 = tx * ty;

            const m00 = mask_alpha[y0 * pw_usize + x0] as f64;
            const m10 = mask_alpha[y0 * pw_usize + x1] as f64;
            const m01 = mask_alpha[y1 * pw_usize + x0] as f64;
            const m11 = mask_alpha[y1 * pw_usize + x1] as f64;
            const alpha = (m00 * w00 + m10 * w10 + m01 * w01 + m11 * w11) / 255.0;
            if (alpha <= 0.004) continue;

            const off00 = (y0 * pw_usize + x0) * 4;
            const off10 = (y0 * pw_usize + x1) * 4;
            const off01 = (y1 * pw_usize + x0) * 4;
            const off11 = (y1 * pw_usize + x1) * 4;
            const di = (row_off + (ex as usize)) * 4;
            const inv_a = 1.0 - alpha;

            let c: usize = 0;
            while (c < 3) : (c += 1) {
                const src_c = (patch_rgba[off00 + c] as f64) * w00 +
                    (patch_rgba[off10 + c] as f64) * w10 +
                    (patch_rgba[off01 + c] as f64) * w01 +
                    (patch_rgba[off11 + c] as f64) * w11;
                const dst_c = equirect_rgba[di + c] as f64;
                equirect_rgba[di + c] = clampByte(dst_c * inv_a + src_c * alpha);
            }
        }
    }
}

/// Softly feathers the 0/360-degree horizontal wrap seam over `blend_width` pixels on each side.
pub fn featherWrapSeam(equirect_rgba: []u8, eq_w: u32, eq_h: u32, blend_width: u32): PanoError!void {
    if (eq_w == 0 || eq_h == 0) return PanoError.InvalidDimensions;
    if (equirect_rgba.len < (eq_w as usize) * (eq_h as usize) * 4) return PanoError.InvalidBufferSize;
    const max_bw = eq_w / 4;
    const bw = if (blend_width > max_bw) max_bw else blend_width;
    if (bw < 2) return;

    const stride = eq_w as usize;
    const bw_usize = bw as usize;
    const denom = (bw - 1) as f64;

    let y: usize = 0;
    while (y < (eq_h as usize)) : (y += 1) {
        const row = y * stride;
        let x: usize = 0;
        while (x < bw_usize) : (x += 1) {
            const t = (x as f64) / denom;
            const w_edge = 0.5 * (1.0 - t);
            const li = (row + x) * 4;
            const ri = (row + (stride - 1 - x)) * 4;
            let c: usize = 0;
            while (c < 3) : (c += 1) {
                const lv = equirect_rgba[li + c] as f64;
                const rv = equirect_rgba[ri + c] as f64;
                equirect_rgba[li + c] = clampByte(lv * (1.0 - w_edge) + rv * w_edge);
                equirect_rgba[ri + c] = clampByte(rv * (1.0 - w_edge) + lv * w_edge);
            }
        }
    }
}
