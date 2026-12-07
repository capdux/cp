// Ported 1:1 from tiny-skia-path@0.12.0 `src/f32x4_t.rs`
import { f32Min, f32Max } from "./scalar.cp";

/// A 4-lane `f32` tuple used for fast bounding-box accumulation.
pub struct F32x4 {
    pub v: [4]f32,

    pub static fn new(a: f32, b: f32, c: f32, d: f32): F32x4 {
        return F32x4 { v: [a, b, c, d] };
    }

    pub static fn default(): F32x4 {
        return F32x4 { v: [0.0, 0.0, 0.0, 0.0] };
    }

    pub fn max(rhs: F32x4): F32x4 {
        return F32x4 {
            v: [
                f32Max(_.v[0], rhs.v[0]),
                f32Max(_.v[1], rhs.v[1]),
                f32Max(_.v[2], rhs.v[2]),
                f32Max(_.v[3], rhs.v[3]),
            ],
        };
    }

    pub fn min(rhs: F32x4): F32x4 {
        return F32x4 {
            v: [
                f32Min(_.v[0], rhs.v[0]),
                f32Min(_.v[1], rhs.v[1]),
                f32Min(_.v[2], rhs.v[2]),
                f32Min(_.v[3], rhs.v[3]),
            ],
        };
    }

    pub fn add(rhs: F32x4): F32x4 {
        return F32x4 {
            v: [
                _.v[0] + rhs.v[0],
                _.v[1] + rhs.v[1],
                _.v[2] + rhs.v[2],
                _.v[3] + rhs.v[3],
            ],
        };
    }

    pub fn addAssign(*_, rhs: F32x4) {
        _.v[0] += rhs.v[0];
        _.v[1] += rhs.v[1];
        _.v[2] += rhs.v[2];
        _.v[3] += rhs.v[3];
    }

    pub fn sub(rhs: F32x4): F32x4 {
        return F32x4 {
            v: [
                _.v[0] - rhs.v[0],
                _.v[1] - rhs.v[1],
                _.v[2] - rhs.v[2],
                _.v[3] - rhs.v[3],
            ],
        };
    }

    pub fn mul(rhs: F32x4): F32x4 {
        return F32x4 {
            v: [
                _.v[0] * rhs.v[0],
                _.v[1] * rhs.v[1],
                _.v[2] * rhs.v[2],
                _.v[3] * rhs.v[3],
            ],
        };
    }

    pub fn mulAssign(*_, rhs: F32x4) {
        _.v[0] *= rhs.v[0];
        _.v[1] *= rhs.v[1];
        _.v[2] *= rhs.v[2];
        _.v[3] *= rhs.v[3];
    }

    pub fn eql(rhs: F32x4): bool {
        return _.v[0] == rhs.v[0]
            && _.v[1] == rhs.v[1]
            && _.v[2] == rhs.v[2]
            && _.v[3] == rhs.v[3];
    }
}

pub const f32x4 = F32x4;
