// Ported 1:1 from tiny-skia-path@0.12.0 `src/f32x2_t.rs`

fn pmax(a: f32, b: f32): f32 {
    return if (a < b) b else a;
}

fn pmin(a: f32, b: f32): f32 {
    return if (b < a) b else a;
}

/// A pair of `f32` numbers.
pub struct F32x2 {
    pub v: [2]f32,

    /// Creates a new pair.
    pub static fn new(a: f32, b: f32): F32x2 {
        return F32x2 { v: [a, b] };
    }

    /// Creates a new pair from a single value.
    pub static fn splat(val: f32): F32x2 {
        return F32x2 { v: [val, val] };
    }

    /// Default zero pair.
    pub static fn default(): F32x2 {
        return F32x2 { v: [0.0, 0.0] };
    }

    /// Returns the first value.
    pub fn x(): f32 {
        return _.v[0];
    }

    /// Returns the second value.
    pub fn y(): f32 {
        return _.v[1];
    }

    /// Returns an absolute value.
    pub fn abs(): F32x2 {
        return F32x2 { v: [@abs(_.v[0]), @abs(_.v[1])] };
    }

    /// Returns a component-wise minimum.
    pub fn min(other: F32x2): F32x2 {
        return F32x2 { v: [pmin(_.v[0], other.v[0]), pmin(_.v[1], other.v[1])] };
    }

    /// Returns a component-wise maximum.
    pub fn max(other: F32x2): F32x2 {
        return F32x2 { v: [pmax(_.v[0], other.v[0]), pmax(_.v[1], other.v[1])] };
    }

    /// Returns the maximum of both components.
    pub fn maxComponent(): f32 {
        return pmax(_.v[0], _.v[1]);
    }

    pub fn add(other: F32x2): F32x2 {
        return F32x2 { v: [_.v[0] + other.v[0], _.v[1] + other.v[1]] };
    }

    pub fn sub(other: F32x2): F32x2 {
        return F32x2 { v: [_.v[0] - other.v[0], _.v[1] - other.v[1]] };
    }

    pub fn mul(other: F32x2): F32x2 {
        return F32x2 { v: [_.v[0] * other.v[0], _.v[1] * other.v[1]] };
    }

    pub fn div(other: F32x2): F32x2 {
        return F32x2 { v: [_.v[0] / other.v[0], _.v[1] / other.v[1]] };
    }

    pub fn eql(other: F32x2): bool {
        return _.v[0] == other.v[0] && _.v[1] == other.v[1];
    }
}

pub const f32x2 = F32x2;
