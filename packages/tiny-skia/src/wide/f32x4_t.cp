// Ported 1:1 from tiny-skia@0.12.0 `src/wide/f32x4_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { I32x4 } from "./i32x4_t.cp";
import { U32x4 } from "./u32x4_t.cp";
import { saturateI32FromF32 } from "../math.cp";

fn maskF32(cond: bool): f32 {
    const bits: u32 = if (cond) 0xFFFFFFFF else 0;
    return @bitCast(bits);
}

/// 4-lane single-precision floating point SIMD vector.
pub struct F32x4 {
    pub data: [4]f32,

    pub static fn default(): F32x4 {
        return F32x4 { data: [0.0, 0.0, 0.0, 0.0] };
    }

    pub static fn new(a: [4]f32): F32x4 {
        return F32x4 { data: a };
    }

    pub static fn splat(n: f32): F32x4 {
        return F32x4 { data: [n, n, n, n] };
    }

    pub static fn fromI32x4(v: I32x4): F32x4 {
        return F32x4 {
            data: [
                @floatFromInt(v.data[0]),
                @floatFromInt(v.data[1]),
                @floatFromInt(v.data[2]),
                @floatFromInt(v.data[3]),
            ],
        };
    }

    pub static fn fromI32x4Bitcast(v: I32x4): F32x4 {
        return F32x4 {
            data: [
                @bitCast(v.data[0]),
                @bitCast(v.data[1]),
                @bitCast(v.data[2]),
                @bitCast(v.data[3]),
            ],
        };
    }

    pub static fn fromU32x4Bitcast(v: U32x4): F32x4 {
        return F32x4 {
            data: [
                @bitCast(v.data[0]),
                @bitCast(v.data[1]),
                @bitCast(v.data[2]),
                @bitCast(v.data[3]),
            ],
        };
    }

    pub fn toI32x4Bitcast(): I32x4 {
        return I32x4 {
            data: [
                @bitCast(_.data[0]),
                @bitCast(_.data[1]),
                @bitCast(_.data[2]),
                @bitCast(_.data[3]),
            ],
        };
    }

    pub fn toU32x4Bitcast(): U32x4 {
        return U32x4 {
            data: [
                @bitCast(_.data[0]),
                @bitCast(_.data[1]),
                @bitCast(_.data[2]),
                @bitCast(_.data[3]),
            ],
        };
    }

    pub fn asArray(): [4]f32 {
        return _.data;
    }

    pub fn add(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                _.data[0] + rhs.data[0],
                _.data[1] + rhs.data[1],
                _.data[2] + rhs.data[2],
                _.data[3] + rhs.data[3],
            ],
        };
    }

    pub fn sub(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                _.data[0] - rhs.data[0],
                _.data[1] - rhs.data[1],
                _.data[2] - rhs.data[2],
                _.data[3] - rhs.data[3],
            ],
        };
    }

    pub fn mul(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                _.data[0] * rhs.data[0],
                _.data[1] * rhs.data[1],
                _.data[2] * rhs.data[2],
                _.data[3] * rhs.data[3],
            ],
        };
    }

    pub fn div(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                _.data[0] / rhs.data[0],
                _.data[1] / rhs.data[1],
                _.data[2] / rhs.data[2],
                _.data[3] / rhs.data[3],
            ],
        };
    }

    pub fn neg(): F32x4 {
        return F32x4 {
            data: [-_.data[0], -_.data[1], -_.data[2], -_.data[3]],
        };
    }

    pub fn floor(): F32x4 {
        return F32x4 {
            data: [
                @floor(_.data[0]),
                @floor(_.data[1]),
                @floor(_.data[2]),
                @floor(_.data[3]),
            ],
        };
    }

    pub fn abs(): F32x4 {
        return F32x4 {
            data: [
                @abs(_.data[0]),
                @abs(_.data[1]),
                @abs(_.data[2]),
                @abs(_.data[3]),
            ],
        };
    }

    pub fn max(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                if (_.data[0] < rhs.data[0]) rhs.data[0] else _.data[0],
                if (_.data[1] < rhs.data[1]) rhs.data[1] else _.data[1],
                if (_.data[2] < rhs.data[2]) rhs.data[2] else _.data[2],
                if (_.data[3] < rhs.data[3]) rhs.data[3] else _.data[3],
            ],
        };
    }

    pub fn min(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                if (_.data[0] > rhs.data[0]) rhs.data[0] else _.data[0],
                if (_.data[1] > rhs.data[1]) rhs.data[1] else _.data[1],
                if (_.data[2] > rhs.data[2]) rhs.data[2] else _.data[2],
                if (_.data[3] > rhs.data[3]) rhs.data[3] else _.data[3],
            ],
        };
    }

    pub fn cmpEq(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                maskF32(_.data[0] == rhs.data[0]),
                maskF32(_.data[1] == rhs.data[1]),
                maskF32(_.data[2] == rhs.data[2]),
                maskF32(_.data[3] == rhs.data[3]),
            ],
        };
    }

    pub fn cmpNe(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                maskF32(_.data[0] != rhs.data[0]),
                maskF32(_.data[1] != rhs.data[1]),
                maskF32(_.data[2] != rhs.data[2]),
                maskF32(_.data[3] != rhs.data[3]),
            ],
        };
    }

    pub fn cmpGe(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                maskF32(_.data[0] >= rhs.data[0]),
                maskF32(_.data[1] >= rhs.data[1]),
                maskF32(_.data[2] >= rhs.data[2]),
                maskF32(_.data[3] >= rhs.data[3]),
            ],
        };
    }

    pub fn cmpGt(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                maskF32(_.data[0] > rhs.data[0]),
                maskF32(_.data[1] > rhs.data[1]),
                maskF32(_.data[2] > rhs.data[2]),
                maskF32(_.data[3] > rhs.data[3]),
            ],
        };
    }

    pub fn cmpLe(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                maskF32(_.data[0] <= rhs.data[0]),
                maskF32(_.data[1] <= rhs.data[1]),
                maskF32(_.data[2] <= rhs.data[2]),
                maskF32(_.data[3] <= rhs.data[3]),
            ],
        };
    }

    pub fn cmpLt(rhs: F32x4): F32x4 {
        return F32x4 {
            data: [
                maskF32(_.data[0] < rhs.data[0]),
                maskF32(_.data[1] < rhs.data[1]),
                maskF32(_.data[2] < rhs.data[2]),
                maskF32(_.data[3] < rhs.data[3]),
            ],
        };
    }

    pub fn bitAnd(rhs: F32x4): F32x4 {
        const a = _.toU32x4Bitcast();
        const b = rhs.toU32x4Bitcast();
        return F32x4.fromU32x4Bitcast(a.bitAnd(b));
    }

    pub fn bitOr(rhs: F32x4): F32x4 {
        const a = _.toU32x4Bitcast();
        const b = rhs.toU32x4Bitcast();
        return F32x4.fromU32x4Bitcast(a.bitOr(b));
    }

    pub fn bitXor(rhs: F32x4): F32x4 {
        const a = _.toU32x4Bitcast();
        const b = rhs.toU32x4Bitcast();
        return F32x4.fromU32x4Bitcast(a.bitXor(b));
    }

    pub fn blend(t: F32x4, f: F32x4): F32x4 {
        const m = _.toU32x4Bitcast();
        const tv = t.toU32x4Bitcast();
        const fv = f.toU32x4Bitcast();
        return F32x4.fromU32x4Bitcast(m.blend(tv, fv));
    }

    pub fn round(): F32x4 {
        return F32x4 {
            data: [
                @round(_.data[0]),
                @round(_.data[1]),
                @round(_.data[2]),
                @round(_.data[3]),
            ],
        };
    }

    pub fn roundInt(): I32x4 {
        return I32x4 {
            data: [
                saturateI32FromF32(@round(_.data[0])),
                saturateI32FromF32(@round(_.data[1])),
                saturateI32FromF32(@round(_.data[2])),
                saturateI32FromF32(@round(_.data[3])),
            ],
        };
    }

    pub fn truncInt(): I32x4 {
        return I32x4 {
            data: [
                saturateI32FromF32(@trunc(_.data[0])),
                saturateI32FromF32(@trunc(_.data[1])),
                saturateI32FromF32(@trunc(_.data[2])),
                saturateI32FromF32(@trunc(_.data[3])),
            ],
        };
    }

    pub fn recipFast(): F32x4 {
        return F32x4 {
            data: [
                1.0 / _.data[0],
                1.0 / _.data[1],
                1.0 / _.data[2],
                1.0 / _.data[3],
            ],
        };
    }

    pub fn recipSqrt(): F32x4 {
        return F32x4 {
            data: [
                1.0 / @sqrt(_.data[0]),
                1.0 / @sqrt(_.data[1]),
                1.0 / @sqrt(_.data[2]),
                1.0 / @sqrt(_.data[3]),
            ],
        };
    }

    pub fn sqrt(): F32x4 {
        return F32x4 {
            data: [
                @sqrt(_.data[0]),
                @sqrt(_.data[1]),
                @sqrt(_.data[2]),
                @sqrt(_.data[3]),
            ],
        };
    }
}
