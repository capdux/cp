// Ported 1:1 from tiny-skia@0.12.0 `src/wide/i32x4_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { U32x4 } from "./u32x4_t.cp";

/// 4-lane signed 32-bit integer SIMD vector.
pub struct I32x4 {
    pub data: [4]i32,

    pub static fn default(): I32x4 {
        return I32x4 { data: [0, 0, 0, 0] };
    }

    pub static fn new(a: [4]i32): I32x4 {
        return I32x4 { data: a };
    }

    pub static fn splat(n: i32): I32x4 {
        return I32x4 { data: [n, n, n, n] };
    }

    pub static fn fromU32x4Bitcast(v: U32x4): I32x4 {
        return I32x4 {
            data: [
                @bitCast(v.data[0]),
                @bitCast(v.data[1]),
                @bitCast(v.data[2]),
                @bitCast(v.data[3]),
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

    pub fn asArray(): [4]i32 {
        return _.data;
    }

    pub fn add(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                _.data[0] +% rhs.data[0],
                _.data[1] +% rhs.data[1],
                _.data[2] +% rhs.data[2],
                _.data[3] +% rhs.data[3],
            ],
        };
    }

    pub fn sub(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                _.data[0] -% rhs.data[0],
                _.data[1] -% rhs.data[1],
                _.data[2] -% rhs.data[2],
                _.data[3] -% rhs.data[3],
            ],
        };
    }

    pub fn mul(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                _.data[0] *% rhs.data[0],
                _.data[1] *% rhs.data[1],
                _.data[2] *% rhs.data[2],
                _.data[3] *% rhs.data[3],
            ],
        };
    }

    pub fn bitAnd(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                _.data[0] & rhs.data[0],
                _.data[1] & rhs.data[1],
                _.data[2] & rhs.data[2],
                _.data[3] & rhs.data[3],
            ],
        };
    }

    pub fn bitOr(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                _.data[0] | rhs.data[0],
                _.data[1] | rhs.data[1],
                _.data[2] | rhs.data[2],
                _.data[3] | rhs.data[3],
            ],
        };
    }

    pub fn bitXor(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                _.data[0] ^ rhs.data[0],
                _.data[1] ^ rhs.data[1],
                _.data[2] ^ rhs.data[2],
                _.data[3] ^ rhs.data[3],
            ],
        };
    }

    pub fn bitNot(): I32x4 {
        return I32x4 {
            data: [~_.data[0], ~_.data[1], ~_.data[2], ~_.data[3]],
        };
    }

    pub fn cmpEq(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                if (_.data[0] == rhs.data[0]) -1 else 0,
                if (_.data[1] == rhs.data[1]) -1 else 0,
                if (_.data[2] == rhs.data[2]) -1 else 0,
                if (_.data[3] == rhs.data[3]) -1 else 0,
            ],
        };
    }

    pub fn cmpGt(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                if (_.data[0] > rhs.data[0]) -1 else 0,
                if (_.data[1] > rhs.data[1]) -1 else 0,
                if (_.data[2] > rhs.data[2]) -1 else 0,
                if (_.data[3] > rhs.data[3]) -1 else 0,
            ],
        };
    }

    pub fn cmpLt(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                if (_.data[0] < rhs.data[0]) -1 else 0,
                if (_.data[1] < rhs.data[1]) -1 else 0,
                if (_.data[2] < rhs.data[2]) -1 else 0,
                if (_.data[3] < rhs.data[3]) -1 else 0,
            ],
        };
    }

    pub fn blend(t: I32x4, f: I32x4): I32x4 {
        return I32x4 {
            data: [
                (t.data[0] & _.data[0]) | (f.data[0] & ~_.data[0]),
                (t.data[1] & _.data[1]) | (f.data[1] & ~_.data[1]),
                (t.data[2] & _.data[2]) | (f.data[2] & ~_.data[2]),
                (t.data[3] & _.data[3]) | (f.data[3] & ~_.data[3]),
            ],
        };
    }

    pub fn max(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                if (_.data[0] > rhs.data[0]) _.data[0] else rhs.data[0],
                if (_.data[1] > rhs.data[1]) _.data[1] else rhs.data[1],
                if (_.data[2] > rhs.data[2]) _.data[2] else rhs.data[2],
                if (_.data[3] > rhs.data[3]) _.data[3] else rhs.data[3],
            ],
        };
    }

    pub fn min(rhs: I32x4): I32x4 {
        return I32x4 {
            data: [
                if (_.data[0] < rhs.data[0]) _.data[0] else rhs.data[0],
                if (_.data[1] < rhs.data[1]) _.data[1] else rhs.data[1],
                if (_.data[2] < rhs.data[2]) _.data[2] else rhs.data[2],
                if (_.data[3] < rhs.data[3]) _.data[3] else rhs.data[3],
            ],
        };
    }

    pub fn eql(rhs: I32x4): bool {
        return _.data[0] == rhs.data[0]
            && _.data[1] == rhs.data[1]
            && _.data[2] == rhs.data[2]
            && _.data[3] == rhs.data[3];
    }
}
