// packages/motion/src/vgpu.cp — WebGPU (vgpu) scene node, uniform, and linear sRGB motion bindings
const std = @import("std");

pub const RADIANS_PER_DEGREE: f64 = std.math.pi / 180.0;

pub fn clampF64(min_val: f64, max_val: f64, value: f64): f64 {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

pub fn toLinear(channel: f64): f64 {
    if (channel <= 0.04045) return channel / 12.92;
    return std.math.pow(f64, (channel + 0.055) / 1.055, 2.4);
}

pub fn toSRGB(channel: f64): f64 {
    if (channel <= 0.0031308) return channel * 12.92;
    return 1.055 * std.math.pow(f64, channel, 1.0 / 2.4) - 0.055;
}

pub struct LinearRGBA {
    pub r: f64 = 0.0,
    pub g: f64 = 0.0,
    pub b: f64 = 0.0,
    pub a: f64 = 1.0,
}

pub struct SRGBColor {
    pub r: f64 = 0.0,
    pub g: f64 = 0.0,
    pub b: f64 = 0.0,
    pub a: f64 = 1.0,
}

pub fn srgbToLinearColor(c: SRGBColor): LinearRGBA {
    return LinearRGBA{
        .r = toLinear(c.r / 255.0),
        .g = toLinear(c.g / 255.0),
        .b = toLinear(c.b / 255.0),
        .a = c.a,
    };
}

pub fn linearToSRGBColor(c: LinearRGBA): SRGBColor {
    return SRGBColor{
        .r = toSRGB(c.r) * 255.0,
        .g = toSRGB(c.g) * 255.0,
        .b = toSRGB(c.b) * 255.0,
        .a = c.a,
    };
}

pub fn parseHexColor(hex_str: []const u8): SRGBColor? {
    if (hex_str.len == 0 or hex_str[0] != '#') return null;
    const body = hex_str[1..];
    if (body.len == 6 or body.len == 8) {
        const r = std.fmt.parseInt(u8, body[0..2], 16) catch return null;
        const g = std.fmt.parseInt(u8, body[2..4], 16) catch return null;
        const b = std.fmt.parseInt(u8, body[4..6], 16) catch return null;
        let a: f64 = 1.0;
        if (body.len == 8) {
            const a_byte = std.fmt.parseInt(u8, body[6..8], 16) catch return null;
            a = @as(f64, @floatFromInt(a_byte)) / 255.0;
        }
        return SRGBColor{
            .r = @floatFromInt(r),
            .g = @floatFromInt(g),
            .b = @floatFromInt(b),
            .a = a,
        };
    }
    return null;
}

pub fn eulerFromQuaternion(q: [4]f64): [3]f64 {
    const x = q[0];
    const y = q[1];
    const z = q[2];
    const w = q[3];
    const m13 = 2.0 * (x * z + w * y);
    const singular = @abs(m13) > 0.9999999;
    const rx = if (singular)
        std.math.atan2(2.0 * (y * z + w * x), 1.0 - 2.0 * (x * x + z * z))
    else
        std.math.atan2(-2.0 * (y * z - w * x), 1.0 - 2.0 * (x * x + y * y));
    const ry = std.math.asin(clampF64(-1.0, 1.0, m13));
    const rz = if (singular)
        0.0
    else
        std.math.atan2(-2.0 * (x * y - w * z), 1.0 - 2.0 * (y * y + z * z));
    return .{ rx, ry, rz };
}

pub fn quatFromEuler(euler: [3]f64): [4]f64 {
    const c1 = @cos(euler[0] * 0.5);
    const c2 = @cos(euler[1] * 0.5);
    const c3 = @cos(euler[2] * 0.5);
    const s1 = @sin(euler[0] * 0.5);
    const s2 = @sin(euler[1] * 0.5);
    const s3 = @sin(euler[2] * 0.5);
    return .{
        s1 * c2 * c3 + c1 * s2 * s3,
        c1 * s2 * c3 - s1 * c2 * s3,
        c1 * c2 * s3 + s1 * s2 * c3,
        c1 * c2 * c3 - s1 * s2 * s3,
    };
}

pub enum VGPUSubjectKind {
    SceneNode,
    Effect,
    Draw,
    Compute,
    SharedUniforms,
    Material,
    OrbitControls,
    RenderTarget,
}

pub struct VGPUKeyTarget {
    pub path: []const u8,
    pub index: usize? = null,
    pub degrees: bool = false,
}

pub fn resolveVGPUKey(is_node: bool, key: []const u8): VGPUKeyTarget {
    if (is_node) {
        if (std.mem.eql(u8, key, "x")) return VGPUKeyTarget{ .path = "position", .index = 0 };
        if (std.mem.eql(u8, key, "y")) return VGPUKeyTarget{ .path = "position", .index = 1 };
        if (std.mem.eql(u8, key, "z")) return VGPUKeyTarget{ .path = "position", .index = 2 };
        if (std.mem.eql(u8, key, "rotateX")) return VGPUKeyTarget{ .path = "rotation", .index = 0, .degrees = true };
        if (std.mem.eql(u8, key, "rotateY")) return VGPUKeyTarget{ .path = "rotation", .index = 1, .degrees = true };
        if (std.mem.eql(u8, key, "rotateZ")) return VGPUKeyTarget{ .path = "rotation", .index = 2, .degrees = true };
        if (std.mem.eql(u8, key, "scaleX")) return VGPUKeyTarget{ .path = "scale", .index = 0 };
        if (std.mem.eql(u8, key, "scaleY")) return VGPUKeyTarget{ .path = "scale", .index = 1 };
        if (std.mem.eql(u8, key, "scaleZ")) return VGPUKeyTarget{ .path = "scale", .index = 2 };
    }
    if (key.len > 1) {
        const last = std.ascii.toLower(key[key.len - 1]);
        const idx: usize? = switch (last) {
            'x' => 0,
            'y' => 1,
            'z' => 2,
            'w' => 3,
            else => null,
        };
        if (axis_idx := idx) {
            const base = key[0 .. key.len - 1];
            if (std.mem.eql(u8, base, "position") or std.mem.eql(u8, base, "rotation") or std.mem.eql(u8, base, "scale")) {
                return VGPUKeyTarget{ .path = base, .index = axis_idx };
            }
        }
    }
    return VGPUKeyTarget{ .path = key };
}

pub struct VGPUPendingEntry {
    pub key: []const u8 = "",
    pub value: f64 = 0.0,
}

pub struct VGPUSubject {
    pub kind: VGPUSubjectKind = .SceneNode,
    pub position: [3]f64 = .{ 0.0, 0.0, 0.0 },
    pub quaternion: [4]f64 = .{ 0.0, 0.0, 0.0, 1.0 },
    pub shadow_rotation: [3]f64 = .{ 0.0, 0.0, 0.0 },
    pub scale: [3]f64 = .{ 1.0, 1.0, 1.0 },
    pub clear_color: LinearRGBA = LinearRGBA{},
    pub pending: [16]VGPUPendingEntry = undefined,
    pub pending_count: usize = 0,

    pub fn isNode(): bool {
        return _.kind == .SceneNode;
    }

    pub fn queue(*_, key: []const u8, value: f64): bool {
        let i: usize = 0;
        while (i < _.pending_count) : (i += 1) {
            if (std.mem.eql(u8, _.pending[i].key, key)) {
                _.pending[i].value = value;
                return true;
            }
        }
        if (_.pending_count < _.pending.len) {
            _.pending[_.pending_count] = VGPUPendingEntry{ .key = key, .value = value };
            _.pending_count += 1;
            return true;
        }
        return false;
    }

    pub fn flush(*_) {
        let rot_dirty = false;
        let i: usize = 0;
        while (i < _.pending_count) : (i += 1) {
            const entry = _.pending[i];
            const target = resolveVGPUKey(_.isNode(), entry.key);
            if (idx := target.index) {
                if (idx < 3) {
                    const v = if (target.degrees) entry.value * RADIANS_PER_DEGREE else entry.value;
                    if (std.mem.eql(u8, target.path, "position")) {
                        _.position[idx] = v;
                    } else if (std.mem.eql(u8, target.path, "rotation")) {
                        _.shadow_rotation[idx] = v;
                        rot_dirty = true;
                    } else if (std.mem.eql(u8, target.path, "scale")) {
                        _.scale[idx] = v;
                    }
                }
            } else if (std.mem.eql(u8, target.path, "scale")) {
                _.scale[0] = entry.value;
                _.scale[1] = entry.value;
                _.scale[2] = entry.value;
            }
        }
        if (rot_dirty) {
            _.quaternion = quatFromEuler(_.shadow_rotation);
        }
        _.pending_count = 0;
    }

    pub fn readInitial(key: []const u8): f64? {
        const target = resolveVGPUKey(_.isNode(), key);
        if (idx := target.index) {
            if (idx >= 3) return null;
            if (std.mem.eql(u8, target.path, "position")) return _.position[idx];
            if (std.mem.eql(u8, target.path, "scale")) return _.scale[idx];
            if (std.mem.eql(u8, target.path, "rotation")) {
                const euler = eulerFromQuaternion(_.quaternion);
                return if (target.degrees) euler[idx] / RADIANS_PER_DEGREE else euler[idx];
            }
        }
        if (std.mem.eql(u8, target.path, "scale")) return _.scale[0];
        return null;
    }
}
