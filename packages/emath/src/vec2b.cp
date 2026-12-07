// packages/emath/src/vec2b.cp — Two booleans, one for each axis (emath::Vec2b)

/// Two booleans, one for each axis (x, y).
pub struct Vec2b {
    pub x: bool = false,
    pub y: bool = false,

    pub const FALSE: Vec2b = Vec2b{ .x = false, .y = false };
    pub const TRUE: Vec2b = Vec2b{ .x = true, .y = true };

    pub static fn init(xv: bool, yv: bool): Vec2b {
        return Vec2b{ .x = xv, .y = yv };
    }

    pub static fn splat(v: bool): Vec2b {
        return Vec2b{ .x = v, .y = v };
    }

    pub static fn fromArray(arr: [2]bool): Vec2b {
        return Vec2b{ .x = arr[0], .y = arr[1] };
    }

    pub fn toArray(): [2]bool {
        return [_.x, _.y];
    }

    pub fn any(): bool {
        return _.x or _.y;
    }

    pub fn all(): bool {
        return _.x and _.y;
    }

    pub fn none(): bool {
        return !_.x and !_.y;
    }

    pub fn bitAnd(other: Vec2b): Vec2b {
        return Vec2b{ .x = _.x and other.x, .y = _.y and other.y };
    }

    pub fn bitOr(other: Vec2b): Vec2b {
        return Vec2b{ .x = _.x or other.x, .y = _.y or other.y };
    }

    pub fn bitXor(other: Vec2b): Vec2b {
        return Vec2b{ .x = _.x != other.x, .y = _.y != other.y };
    }

    pub fn invert(): Vec2b {
        return Vec2b{ .x = !_.x, .y = !_.y };
    }

    pub fn eq(other: Vec2b): bool {
        return _.x == other.x and _.y == other.y;
    }

    pub fn at(axis: usize): bool {
        return if (axis == 0) _.x else _.y;
    }

    pub fn setAt(*_, axis: usize, val: bool) {
        if (axis == 0) {
            _.x = val;
        } else {
            _.y = val;
        }
    }

    pub fn swap(): Vec2b {
        return Vec2b{ .x = _.y, .y = _.x };
    }
}

/// Shorthand constructor matching `Vec2b::new`.
pub fn vec2b(x: bool, y: bool): Vec2b {
    return Vec2b.init(x, y);
}
