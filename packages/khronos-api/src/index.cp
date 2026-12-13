// Source: crates.io/khronos_api@3.1.0 (https://github.com/brendanzab/gl-rs/, Apache-2.0) | Upstream LOC: 47 -> CP LOC: 45 (95.7%)
// Khronos OpenGL / EGL / WGL / GLX / ANGLE / WebGL specification registry descriptors.

const std = @import("std");

pub struct SpecDescriptor {
    pub id: []const u8,
    pub path: []const u8,
    pub upstream_url: []const u8,
}

pub const GL_XML_SPEC = SpecDescriptor{ .id = "gl", .path = "api/xml/gl.xml", .upstream_url = "https://github.com/KhronosGroup/OpenGL-Registry/blob/master/xml/gl.xml" };
pub const EGL_XML_SPEC = SpecDescriptor{ .id = "egl", .path = "api_egl/api/egl.xml", .upstream_url = "https://github.com/KhronosGroup/EGL-Registry/blob/master/api/egl.xml" };
pub const WGL_XML_SPEC = SpecDescriptor{ .id = "wgl", .path = "api/xml/wgl.xml", .upstream_url = "https://github.com/KhronosGroup/OpenGL-Registry/blob/master/xml/wgl.xml" };
pub const GLX_XML_SPEC = SpecDescriptor{ .id = "glx", .path = "api/xml/glx.xml", .upstream_url = "https://github.com/KhronosGroup/OpenGL-Registry/blob/master/xml/glx.xml" };
pub const GL_ANGLE_EXT_SPEC = SpecDescriptor{ .id = "gl_angle_ext", .path = "api_angle/scripts/gl_angle_ext.xml", .upstream_url = "https://github.com/google/angle/blob/master/scripts/gl_angle_ext.xml" };
pub const EGL_ANGLE_EXT_SPEC = SpecDescriptor{ .id = "egl_angle_ext", .path = "api_angle/scripts/egl_angle_ext.xml", .upstream_url = "https://github.com/google/angle/blob/master/scripts/egl_angle_ext.xml" };
pub const WEBGL_IDL_SPEC = SpecDescriptor{ .id = "webgl", .path = "api_webgl/specs/latest/1.0/webgl.idl", .upstream_url = "https://github.com/KhronosGroup/WebGL/blob/master/specs/latest/1.0/webgl.idl" };
pub const WEBGL2_IDL_SPEC = SpecDescriptor{ .id = "webgl2", .path = "api_webgl/specs/latest/2.0/webgl2.idl", .upstream_url = "https://github.com/KhronosGroup/WebGL/blob/master/specs/latest/2.0/webgl2.idl" };

pub const ALL_SPECS: [8]SpecDescriptor = .{
    GL_XML_SPEC,
    EGL_XML_SPEC,
    WGL_XML_SPEC,
    GLX_XML_SPEC,
    GL_ANGLE_EXT_SPEC,
    EGL_ANGLE_EXT_SPEC,
    WEBGL_IDL_SPEC,
    WEBGL2_IDL_SPEC,
};

/// Look up a Khronos registry specification descriptor by short ID (`"gl"`, `"egl"`, `"webgl2"`, ...).
pub fn findSpec(id: []const u8): SpecDescriptor? {
    let i: usize = 0;
    while (i < ALL_SPECS.len) {
        if (std.mem.eql(u8, ALL_SPECS[i].id, id)) return ALL_SPECS[i];
        i += 1;
    }
    return null;
}

/// Return true if a spec ID is one of the WebGL IDL specs.
pub fn isWebGlSpec(id: []const u8): bool {
    return std.mem.eql(u8, id, "webgl") or std.mem.eql(u8, id, "webgl2");
}
