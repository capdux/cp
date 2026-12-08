// packages/motion/src/three.cp — Three.js Object3D / Material / Uniforms motion bindings
const std = @import("std");

pub const DEG_TO_RAD: f64 = std.math.pi / 180.0;
pub const RAD_TO_DEG: f64 = 180.0 / std.math.pi;

pub struct Vec4 {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub z: f64 = 0.0,
    pub w: f64 = 1.0,

    pub fn getAxis(axis: u8): f64? {
        return switch (axis) {
            'x', 'X' => _.x,
            'y', 'Y' => _.y,
            'z', 'Z' => _.z,
            'w', 'W' => _.w,
            else => null,
        };
    }

    pub fn setAxis(*_, axis: u8, val: f64): bool {
        switch (axis) {
            'x', 'X' => _.x = val,
            'y', 'Y' => _.y = val,
            'z', 'Z' => _.z = val,
            'w', 'W' => _.w = val,
            else => return false,
        }
        return true;
    }
}

pub struct UniformSlot {
    pub name: []const u8 = "",
    pub value: f64 = 0.0,
    pub vec: Vec4 = Vec4{},
    pub is_vector: bool = false,
    pub is_uniform_node: bool = false,
}

pub struct ThreeMaterial {
    pub is_material: bool = true,
    pub opacity: f64 = 1.0,
    pub roughness: f64 = 0.5,
    pub metalness: f64 = 0.0,
    pub wireframe: bool = false,
    pub color: Vec4 = Vec4{ .x = 1.0, .y = 1.0, .z = 1.0, .w = 1.0 },
    pub uniforms: [8]UniformSlot = undefined,
    pub uniform_count: usize = 0,

    pub fn setUniform(*_, name: []const u8, val: f64): bool {
        let i: usize = 0;
        while (i < _.uniform_count) : (i += 1) {
            if (std.mem.eql(u8, _.uniforms[i].name, name)) {
                _.uniforms[i].value = val;
                return true;
            }
        }
        if (_.uniform_count < _.uniforms.len) {
            _.uniforms[_.uniform_count] = UniformSlot{ .name = name, .value = val };
            _.uniform_count += 1;
            return true;
        }
        return false;
    }

    pub fn getUniform(name: []const u8): f64? {
        let i: usize = 0;
        while (i < _.uniform_count) : (i += 1) {
            if (std.mem.eql(u8, _.uniforms[i].name, name)) {
                return _.uniforms[i].value;
            }
        }
        return null;
    }
}

pub struct ThreeObject {
    pub is_object_3d: bool = true,
    pub position: Vec4 = Vec4{ .x = 0.0, .y = 0.0, .z = 0.0, .w = 0.0 },
    pub rotation: Vec4 = Vec4{ .x = 0.0, .y = 0.0, .z = 0.0, .w = 0.0 },
    pub scale: Vec4 = Vec4{ .x = 1.0, .y = 1.0, .z = 1.0, .w = 1.0 },
    pub intensity: f64 = 1.0,
    pub fov: f64 = 50.0,
    pub visible: bool = true,
    pub material: ThreeMaterial? = null,
    pub uniforms: [8]UniformSlot = undefined,
    pub uniform_count: usize = 0,
}

pub enum TransformGroup {
    Position,
    Rotation,
    Scale,
}

pub struct TransformMapping {
    pub key: []const u8,
    pub group: TransformGroup,
    pub axis: u8,
    pub is_degrees: bool,
}

pub const THREE_TRANSFORM_MAP: [9]TransformMapping = .{
    TransformMapping{ .key = "x", .group = .Position, .axis = 'x', .is_degrees = false },
    TransformMapping{ .key = "y", .group = .Position, .axis = 'y', .is_degrees = false },
    TransformMapping{ .key = "z", .group = .Position, .axis = 'z', .is_degrees = false },
    TransformMapping{ .key = "rotateX", .group = .Rotation, .axis = 'x', .is_degrees = true },
    TransformMapping{ .key = "rotateY", .group = .Rotation, .axis = 'y', .is_degrees = true },
    TransformMapping{ .key = "rotateZ", .group = .Rotation, .axis = 'z', .is_degrees = true },
    TransformMapping{ .key = "scaleX", .group = .Scale, .axis = 'x', .is_degrees = false },
    TransformMapping{ .key = "scaleY", .group = .Scale, .axis = 'y', .is_degrees = false },
    TransformMapping{ .key = "scaleZ", .group = .Scale, .axis = 'z', .is_degrees = false },
};

pub fn lookupThreeTransform(key: []const u8): TransformMapping? {
    for (entry of THREE_TRANSFORM_MAP) {
        if (std.mem.eql(u8, entry.key, key)) return entry;
    }
    return null;
}

pub fn isThreeSubject(obj: ThreeObject): bool {
    if (obj.is_object_3d) return true;
    if (mat := obj.material) {
        if (mat.is_material) return true;
    }
    return obj.uniform_count > 0;
}

pub fn getThreeObjectValue(obj: *const ThreeObject, key: []const u8): f64? {
    let i: usize = 0;
    while (i < obj.uniform_count) : (i += 1) {
        if (std.mem.eql(u8, obj.uniforms[i].name, key)) {
            return obj.uniforms[i].value;
        }
    }
    if (mapping := lookupThreeTransform(key)) {
        const raw = switch (mapping.group) {
            .Position => obj.position.getAxis(mapping.axis),
            .Rotation => obj.rotation.getAxis(mapping.axis),
            .Scale => obj.scale.getAxis(mapping.axis),
        };
        if (v := raw) {
            return if (mapping.is_degrees) v * RAD_TO_DEG else v;
        }
        return null;
    }
    if (std.mem.eql(u8, key, "scale")) return obj.scale.x;
    if (std.mem.eql(u8, key, "intensity")) return obj.intensity;
    if (std.mem.eql(u8, key, "fov")) return obj.fov;
    if (mat := obj.material) {
        if (std.mem.eql(u8, key, "opacity")) return mat.opacity;
        if (std.mem.eql(u8, key, "roughness")) return mat.roughness;
        if (std.mem.eql(u8, key, "metalness")) return mat.metalness;
        if (u := mat.getUniform(key)) return u;
    }
    if (key.len > 1) {
        const base = key[0 .. key.len - 1];
        const axis = key[key.len - 1];
        if (std.mem.eql(u8, base, "position")) return obj.position.getAxis(axis);
        if (std.mem.eql(u8, base, "rotation")) return obj.rotation.getAxis(axis);
        if (std.mem.eql(u8, base, "scale")) return obj.scale.getAxis(axis);
    }
    return null;
}

pub fn setThreeObjectValue(obj: *ThreeObject, key: []const u8, val: f64): bool {
    let i: usize = 0;
    while (i < obj.uniform_count) : (i += 1) {
        if (std.mem.eql(u8, obj.uniforms[i].name, key)) {
            obj.uniforms[i].value = val;
            return true;
        }
    }
    if (mapping := lookupThreeTransform(key)) {
        const scaled = if (mapping.is_degrees) val * DEG_TO_RAD else val;
        return switch (mapping.group) {
            .Position => obj.position.setAxis(mapping.axis, scaled),
            .Rotation => obj.rotation.setAxis(mapping.axis, scaled),
            .Scale => obj.scale.setAxis(mapping.axis, scaled),
        };
    }
    if (std.mem.eql(u8, key, "scale")) {
        obj.scale.x = val;
        obj.scale.y = val;
        obj.scale.z = val;
        return true;
    }
    if (std.mem.eql(u8, key, "intensity")) {
        obj.intensity = val;
        return true;
    }
    if (std.mem.eql(u8, key, "fov")) {
        obj.fov = val;
        return true;
    }
    if (obj.material != null) {
        let mat = &obj.material.?;
        if (std.mem.eql(u8, key, "opacity")) {
            mat.opacity = val;
            return true;
        }
        if (std.mem.eql(u8, key, "roughness")) {
            mat.roughness = val;
            return true;
        }
        if (std.mem.eql(u8, key, "metalness")) {
            mat.metalness = val;
            return true;
        }
        if (mat.setUniform(key, val)) return true;
    }
    if (key.len > 1) {
        const base = key[0 .. key.len - 1];
        const axis = key[key.len - 1];
        if (std.mem.eql(u8, base, "position")) return obj.position.setAxis(axis, val);
        if (std.mem.eql(u8, base, "rotation")) return obj.rotation.setAxis(axis, val);
        if (std.mem.eql(u8, base, "scale")) return obj.scale.setAxis(axis, val);
    }
    return false;
}
