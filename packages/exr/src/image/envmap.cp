// OpenEXR Environment Map (Latitude-Longitude and Cube Map) coordinate projections and sampling.
// Ported from OpenEXR `ImfEnvmap.cpp` specification.

const std = @import("std");
import { ExrError } from "../error.cp";
import { Vec2F32, Vec2Usize, clampF32 } from "../math.cp";
import { EnvironmentMap } from "../meta/attribute.cp";
import { RgbF32, RgbaF32 } from "./recursive.cp";

const PI: f32 = 3.14159265358979323846;
const TWO_PI: f32 = 6.28318530717958647692;
const HALF_PI: f32 = 1.57079632679489661923;

/// 3D unit direction vector used for environment map lookups.
pub struct Vec3F32 {
    pub x: f32,
    pub y: f32,
    pub z: f32,

    pub static fn new(x: f32, y: f32, z: f32): Vec3F32 {
        return Vec3F32 { x: x, y: y, z: z };
    }

    pub fn length(): f32 {
        return @sqrt(_.x * _.x + _.y * _.y + _.z * _.z);
    }

    pub fn normalize(): Vec3F32 {
        const len = _.length();
        if (len <= 1e-12) return Vec3F32.new(0.0, 0.0, 1.0);
        const inv = 1.0 / len;
        return Vec3F32.new(_.x * inv, _.y * inv, _.z * inv);
    }

    pub fn dot(other: Vec3F32): f32 {
        return _.x * other.x + _.y * other.y + _.z * other.z;
    }

    pub fn cross(other: Vec3F32): Vec3F32 {
        return Vec3F32.new(
            _.y * other.z - _.z * other.y,
            _.z * other.x - _.x * other.z,
            _.x * other.y - _.y * other.x,
        );
    }
}

/// Six faces of an OpenEXR vertical-strip cube map (`ENVMAP_CUBE`).
pub enum CubeFace: u8 {
    pos_x = 0,
    neg_x = 1,
    pos_y = 2,
    neg_y = 3,
    pos_z = 4,
    neg_z = 5,
}

/// Result of projecting a 3D direction onto an OpenEXR cube map face.
pub struct CubeFaceCoord {
    pub face: CubeFace,
    /// Normalized face coordinates in `[0.0, 1.0]`.
    pub uv: Vec2F32,
}

/// Convert OpenEXR latitude-longitude `(latitude, longitude)` in radians to a 3D unit direction.
/// OpenEXR convention: `latitude` in `[-pi/2, +pi/2]` (+Y up), `longitude` in `[-pi, +pi]` (+Z forward).
pub fn latLongAnglesToDirection(latitude: f32, longitude: f32): Vec3F32 {
    const cos_lat = @cos(latitude);
    return Vec3F32.new(
        -@sin(longitude) * cos_lat,
        @sin(latitude),
        -@cos(longitude) * cos_lat,
    );
}

/// Convert a 3D direction to OpenEXR `(latitude, longitude)` in radians (`Vec2F32 { x: lat, y: lon }`).
pub fn directionToLatLongAngles(dir: Vec3F32): Vec2F32 {
    const d = dir.normalize();
    const lat = std.math.asin(clampF32(d.y, -1.0, 1.0));
    const lon = std.math.atan2(-d.x, -d.z);
    return Vec2F32.new(lat, lon);
}

/// Convert pixel coordinates `(x, y)` in a lat-long image of `size` to a 3D unit direction.
pub fn latLongPixelToDirection(size: Vec2Usize, x: f32, y: f32): Vec3F32 {
    const u = if (size.x > 1) x / ((size.x - 1) as f32) else 0.5;
    const v = if (size.y > 1) y / ((size.y - 1) as f32) else 0.5;
    const lat = HALF_PI - v * PI;
    const lon = PI - u * TWO_PI;
    return latLongAnglesToDirection(lat, lon);
}

/// Convert a 3D direction to continuous pixel coordinates `(x, y)` in a lat-long image of `size`.
pub fn directionToLatLongPixel(size: Vec2Usize, dir: Vec3F32): Vec2F32 {
    const angles = directionToLatLongAngles(dir);
    const u = (PI - angles.y) / TWO_PI;
    const v = (HALF_PI - angles.x) / PI;
    const fx = u * (if (size.x > 1) (size.x - 1) as f32 else 0.0);
    const fy = v * (if (size.y > 1) (size.y - 1) as f32 else 0.0);
    return Vec2F32.new(fx, fy);
}

/// Project a 3D direction onto an OpenEXR cube face and normalized `[0, 1]` UV coordinates.
pub fn directionToCubeFace(dir: Vec3F32): CubeFaceCoord {
    const ax = @abs(dir.x);
    const ay = @abs(dir.y);
    const az = @abs(dir.z);

    if (ax >= ay && ax >= az) {
        const inv = if (ax > 1e-12) 1.0 / ax else 1.0;
        if (dir.x >= 0.0) {
            return CubeFaceCoord {
                face: .pos_x,
                uv: Vec2F32.new(0.5 * (1.0 - dir.z * inv), 0.5 * (1.0 - dir.y * inv)),
            };
        } else {
            return CubeFaceCoord {
                face: .neg_x,
                uv: Vec2F32.new(0.5 * (1.0 + dir.z * inv), 0.5 * (1.0 - dir.y * inv)),
            };
        }
    } else if (ay >= ax && ay >= az) {
        const inv = if (ay > 1e-12) 1.0 / ay else 1.0;
        if (dir.y >= 0.0) {
            return CubeFaceCoord {
                face: .pos_y,
                uv: Vec2F32.new(0.5 * (1.0 + dir.x * inv), 0.5 * (1.0 + dir.z * inv)),
            };
        } else {
            return CubeFaceCoord {
                face: .neg_y,
                uv: Vec2F32.new(0.5 * (1.0 + dir.x * inv), 0.5 * (1.0 - dir.z * inv)),
            };
        }
    } else {
        const inv = if (az > 1e-12) 1.0 / az else 1.0;
        if (dir.z >= 0.0) {
            return CubeFaceCoord {
                face: .pos_z,
                uv: Vec2F32.new(0.5 * (1.0 + dir.x * inv), 0.5 * (1.0 - dir.y * inv)),
            };
        } else {
            return CubeFaceCoord {
                face: .neg_z,
                uv: Vec2F32.new(0.5 * (1.0 - dir.x * inv), 0.5 * (1.0 - dir.y * inv)),
            };
        }
    }
}

/// Convert a cube face and normalized `[0, 1]` UV coordinate back into a 3D unit direction.
pub fn cubeFaceToDirection(face: CubeFace, uv: Vec2F32): Vec3F32 {
    const s = uv.x * 2.0 - 1.0;
    const t = uv.y * 2.0 - 1.0;
    const raw = switch (face) {
        .pos_x => Vec3F32.new(1.0, -t, -s),
        .neg_x => Vec3F32.new(-1.0, -t, s),
        .pos_y => Vec3F32.new(s, 1.0, t),
        .neg_y => Vec3F32.new(s, -1.0, -t),
        .pos_z => Vec3F32.new(s, -t, 1.0),
        .neg_z => Vec3F32.new(-s, -t, -1.0),
    };
    return raw.normalize();
}

/// Convert a `CubeFaceCoord` into continuous pixel coordinates inside an OpenEXR vertical-strip cube map
/// (where `height == 6 * width` and faces are stacked vertically in `CubeFace` enum order `0..6`).
pub fn cubeFaceCoordToStripPixel(face_size: usize, coord: CubeFaceCoord): Vec2F32 {
    const max_c = if (face_size > 1) (face_size - 1) as f32 else 0.0;
    const px = clampF32(coord.uv.x, 0.0, 1.0) * max_c;
    const py = ((@intFromEnum(coord.face) as usize) * face_size) as f32 + clampF32(coord.uv.y, 0.0, 1.0) * max_c;
    return Vec2F32.new(px, py);
}

/// Bilinearly sample an `RgbaF32` pixel buffer at continuous coordinates `(fx, fy)`.
/// Wraps horizontally when `wrap_x == true` (for lat-long maps) and clamps vertically.
pub fn sampleBilinearRgba(
    pixels: []const RgbaF32,
    size: Vec2Usize,
    fx: f32,
    fy: f32,
    wrap_x: bool,
): RgbaF32 {
    if (size.x == 0 || size.y == 0 || pixels.len < size.area()) return RgbaF32.zero();

    const max_x = (size.x - 1) as f32;
    const max_y = (size.y - 1) as f32;
    const cy = clampF32(fy, 0.0, max_y);
    const cx = if (wrap_x) @mod(fx, size.x as f32) else clampF32(fx, 0.0, max_x);

    const x0: usize = @intFromFloat(@floor(cx));
    const y0: usize = @intFromFloat(@floor(cy));
    const x1: usize = if (wrap_x) ((x0 + 1) % size.x) else (if (x0 + 1 < size.x) x0 + 1 else x0);
    const y1: usize = if (y0 + 1 < size.y) y0 + 1 else y0;

    const tx = cx - (x0 as f32);
    const ty = cy - (y0 as f32);

    const p00 = pixels[y0 * size.x + x0];
    const p10 = pixels[y0 * size.x + x1];
    const p01 = pixels[y1 * size.x + x0];
    const p11 = pixels[y1 * size.x + x1];

    const w00 = (1.0 - tx) * (1.0 - ty);
    const w10 = tx * (1.0 - ty);
    const w01 = (1.0 - tx) * ty;
    const w11 = tx * ty;

    return RgbaF32.new(
        p00.r * w00 + p10.r * w10 + p01.r * w01 + p11.r * w11,
        p00.g * w00 + p10.g * w10 + p01.g * w01 + p11.g * w11,
        p00.b * w00 + p10.b * w10 + p01.b * w01 + p11.b * w11,
        p00.a * w00 + p10.a * w10 + p01.a * w01 + p11.a * w11,
    );
}

/// Sample a latitude-longitude or cube-map `RgbaF32` environment map along 3D direction `dir`.
pub fn sampleEnvMapRgba(
    pixels: []const RgbaF32,
    size: Vec2Usize,
    env_map: EnvironmentMap,
    dir: Vec3F32,
): RgbaF32 {
    switch (env_map) {
        .latitude_longitude => {
            const pt = directionToLatLongPixel(size, dir);
            return sampleBilinearRgba(pixels, size, pt.x, pt.y, true);
        },
        .cube => {
            const face_size = size.x;
            if (face_size == 0 || size.y < face_size * 6) return RgbaF32.zero();
            const coord = directionToCubeFace(dir);
            const pt = cubeFaceCoordToStripPixel(face_size, coord);
            return sampleBilinearRgba(pixels, size, pt.x, pt.y, false);
        },
    }
}

/// Convert an OpenEXR vertical-strip cube map into a latitude-longitude equirectangular image.
pub fn cubeMapToLatLong(
    allocator: std.mem.Allocator,
    cube_pixels: []const RgbaF32,
    cube_size: Vec2Usize,
    out_size: Vec2Usize,
): ([]RgbaF32) ! ExrError {
    if (out_size.x == 0 || out_size.y == 0) return ExrError.InvalidBounds;
    let out = unsafe { allocator.alloc(RgbaF32, out_size.area()) } catch return ExrError.OutOfMemory;

    let y: usize = 0;
    while (y < out_size.y) : (y += 1) {
        let x: usize = 0;
        while (x < out_size.x) : (x += 1) {
            const dir = latLongPixelToDirection(out_size, x as f32, y as f32);
            out[y * out_size.x + x] = sampleEnvMapRgba(cube_pixels, cube_size, .cube, dir);
        }
    }
    return out;
}
