// packages/emath/src/rot2.cp — 2D rotation matrix (emath::Rot2)
const std = @import("std");
import { Vec2 } from "./vec2.cp";

/// Represents a rotation in the 2D plane.
///
/// A rotation of angle `a` maps `(x, y)` to `(x*c - y*s, x*s + y*c)`.
/// In egui's Y-down coordinate system, positive angles rotate clockwise.
pub struct Rot2 {
    /// `cos(angle)`
    pub c: f32 = 1.0,
    /// `sin(angle)`
    pub s: f32 = 0.0,

    pub const IDENTITY: Rot2 = Rot2{ .c = 1.0, .s = 0.0 };
    pub const ROT_90: Rot2 = Rot2{ .c = 0.0, .s = 1.0 };
    pub const ROT_180: Rot2 = Rot2{ .c = -1.0, .s = 0.0 };
    pub const ROT_270: Rot2 = Rot2{ .c = 0.0, .s = -1.0 };

    /// Construct a rotation from an angle in radians.
    pub static fn fromAngle(angle_rad: f32): Rot2 {
        return Rot2{
            .c = @cos(angle_rad),
            .s = @sin(angle_rad),
        };
    }

    /// Construct a rotation from an angle in degrees.
    pub static fn fromAngleDeg(degrees: f32): Rot2 {
        return Rot2.fromAngle(degrees * (std.math.pi / 180.0));
    }

    /// Construct a rotation whose +X axis points along `v` (normalized).
    pub static fn fromVec2(v: Vec2): Rot2 {
        const n = v.normalized();
        if (n.isZero()) return Rot2.IDENTITY;
        return Rot2{ .c = n.x, .s = n.y };
    }

    /// Construct from precomputed `(cos, sin)` values.
    pub static fn fromCosSin(c_val: f32, s_val: f32): Rot2 {
        return Rot2{ .c = c_val, .s = s_val };
    }

    /// Return the inverse rotation (`-angle`).
    pub fn inverse(): Rot2 {
        return Rot2{ .c = _.c, .s = -_.s };
    }

    /// Squared length of `(c, s)` (should be ~1.0).
    pub fn lengthSquared(): f32 {
        return _.c * _.c + _.s * _.s;
    }

    /// Length of `(c, s)`.
    pub fn length(): f32 {
        return std.math.hypot(_.c, _.s);
    }

    /// True if `c` and `s` are finite.
    pub fn isFinite(): bool {
        return std.math.isFinite(_.c) and std.math.isFinite(_.s);
    }

    /// Re-normalize `(c, s)` to unit length, returning `IDENTITY` if degenerate.
    pub fn normalized(): Rot2 {
        const l = _.length();
        if (l <= 0.0 or !std.math.isFinite(l)) {
            return Rot2.IDENTITY;
        }
        return Rot2{ .c = _.c / l, .s = _.s / l };
    }

    /// Angle in radians in `[-PI, PI]`.
    pub fn angle(): f32 {
        return std.math.atan2(_.s, _.c);
    }

    /// Apply this rotation to a `Vec2`.
    pub fn mulVec(v: Vec2): Vec2 {
        return Vec2{
            .x = _.c * v.x - _.s * v.y,
            .y = _.s * v.x + _.c * v.y,
        };
    }

    /// Compose two rotations (`self * other`).
    pub fn mulRot(other: Rot2): Rot2 {
        return Rot2{
            .c = _.c * other.c - _.s * other.s,
            .s = _.s * other.c + _.c * other.s,
        };
    }

    /// Exact equality.
    pub fn eq(other: Rot2): bool {
        return _.c == other.c and _.s == other.s;
    }

    /// Approximate equality within `eps`.
    pub fn approxEq(other: Rot2, eps: f32): bool {
        return @abs(_.c - other.c) <= eps and @abs(_.s - other.s) <= eps;
    }

    /// Angle in degrees in `[-180, 180]`.
    pub fn angleDeg(): f32 {
        return _.angle() * (180.0 / std.math.pi);
    }

    /// Unit vector representing the rotated +X axis `(c, s)`.
    pub fn toVec2(): Vec2 {
        return Vec2{ .x = _.c, .y = _.s };
    }

    /// Apply the inverse rotation to `v`.
    pub fn inverseMulVec(v: Vec2): Vec2 {
        return _.inverse().mulVec(v);
    }

    /// True if `(c, s)` has unit length within `1e-4`.
    pub fn isNormalized(): bool {
        return @abs(_.lengthSquared() - 1.0) < 1e-4;
    }

    /// True if this is the identity rotation within `eps`.
    pub fn isIdentity(eps: f32): bool {
        return _.approxEq(Rot2.IDENTITY, eps);
    }

    /// Relative rotation needed to go from `self` to `other` (`other * self.inverse()`).
    pub fn deltaTo(other: Rot2): Rot2 {
        return other.mulRot(_.inverse());
    }

    /// Raise rotation to a scalar power `t` (rotates by `t * angle`).
    pub fn pow(t: f32): Rot2 {
        return Rot2.fromAngle(_.angle() * t);
    }

    /// Shortest-arc spherical linear interpolation between `self` and `other`.
    pub fn slerp(other: Rot2, t: f32): Rot2 {
        const delta = _.deltaTo(other).angle();
        return _.mulRot(Rot2.fromAngle(delta * t)).normalized();
    }

    /// Normalized linear interpolation between `self` and `other`.
    pub fn nlerp(other: Rot2, t: f32): Rot2 {
        const inv = 1.0 - t;
        return (Rot2{
            .c = _.c * inv + other.c * t,
            .s = _.s * inv + other.s * t,
        }).normalized();
    }

    /// Format rotation angle in degrees into `buf`.
    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "Rot2({d:.2}deg)", .{_.angleDeg()}) catch "";
    }
}
