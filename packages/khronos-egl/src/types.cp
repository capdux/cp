// khronos_egl::types — Opaque EGL handles, Error enum, Version, Api, and AttribList builder
const std = @import("std");
import {
    BAD_ACCESS,
    BAD_ALLOC,
    BAD_ATTRIBUTE,
    BAD_CONFIG,
    BAD_CONTEXT,
    BAD_CURRENT_SURFACE,
    BAD_DISPLAY,
    BAD_MATCH,
    BAD_NATIVE_PIXMAP,
    BAD_NATIVE_WINDOW,
    BAD_PARAMETER,
    BAD_SURFACE,
    CONTEXT_LOST,
    NONE,
    NOT_INITIALIZED,
    OPENGL_API,
    OPENGL_ES_API,
    OPENVG_API,
    SUCCESS,
    errorCodeName,
} from "./constants.cp";

/// EGL error set matching `khronos_egl::Error`.
pub const EglError = error{
    NotInitialized,
    BadAccess,
    BadAlloc,
    BadAttribute,
    BadConfig,
    BadContext,
    BadCurrentSurface,
    BadDisplay,
    BadMatch,
    BadNativePixmap,
    BadNativeWindow,
    BadParameter,
    BadSurface,
    ContextLost,
    SymbolNotFound,
    OutOfMemory,
};

/// Convert an `EGLint` error code into a typed `EglError` (or `null` for `EGL_SUCCESS`).
pub fn errorFromCode(code: i32): EglError? {
    return switch (code) {
        SUCCESS => null,
        NOT_INITIALIZED => EglError.NotInitialized,
        BAD_ACCESS => EglError.BadAccess,
        BAD_ALLOC => EglError.BadAlloc,
        BAD_ATTRIBUTE => EglError.BadAttribute,
        BAD_CONFIG => EglError.BadConfig,
        BAD_CONTEXT => EglError.BadContext,
        BAD_CURRENT_SURFACE => EglError.BadCurrentSurface,
        BAD_DISPLAY => EglError.BadDisplay,
        BAD_MATCH => EglError.BadMatch,
        BAD_NATIVE_PIXMAP => EglError.BadNativePixmap,
        BAD_NATIVE_WINDOW => EglError.BadNativeWindow,
        BAD_PARAMETER => EglError.BadParameter,
        BAD_SURFACE => EglError.BadSurface,
        CONTEXT_LOST => EglError.ContextLost,
        else => EglError.BadParameter,
    };
}

/// Convert an `EglError` back into its numeric `EGLint` code.
pub fn errorToCode(e: EglError): i32 {
    return switch (e) {
        EglError.NotInitialized => NOT_INITIALIZED,
        EglError.BadAccess => BAD_ACCESS,
        EglError.BadAlloc => BAD_ALLOC,
        EglError.BadAttribute => BAD_ATTRIBUTE,
        EglError.BadConfig => BAD_CONFIG,
        EglError.BadContext => BAD_CONTEXT,
        EglError.BadCurrentSurface => BAD_CURRENT_SURFACE,
        EglError.BadDisplay => BAD_DISPLAY,
        EglError.BadMatch => BAD_MATCH,
        EglError.BadNativePixmap => BAD_NATIVE_PIXMAP,
        EglError.BadNativeWindow => BAD_NATIVE_WINDOW,
        EglError.BadParameter => BAD_PARAMETER,
        EglError.BadSurface => BAD_SURFACE,
        EglError.ContextLost => CONTEXT_LOST,
        EglError.SymbolNotFound => BAD_PARAMETER,
        EglError.OutOfMemory => BAD_ALLOC,
    };
}

/// Describe an `EglError` in human-readable form.
pub fn describeError(e: EglError): []const u8 {
    return errorCodeName(errorToCode(e));
}

/// Opaque EGL handle wrappers (`Display`, `Config`, `Context`, `Surface`, `Sync`, `Image`).
pub struct Display {
    pub raw: usize,

    pub static fn fromRaw(id: usize): Display {
        return .{ .raw = id };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }

    pub fn eql(other: Display): bool {
        return _.raw == other.raw;
    }
}

pub struct Config {
    pub raw: usize,

    pub static fn fromRaw(id: usize): Config {
        return .{ .raw = id };
    }

    pub fn eql(other: Config): bool {
        return _.raw == other.raw;
    }
}

pub struct Context {
    pub raw: usize,

    pub static fn fromRaw(id: usize): Context {
        return .{ .raw = id };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }

    pub fn eql(other: Context): bool {
        return _.raw == other.raw;
    }
}

pub struct Surface {
    pub raw: usize,

    pub static fn fromRaw(id: usize): Surface {
        return .{ .raw = id };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }

    pub fn eql(other: Surface): bool {
        return _.raw == other.raw;
    }
}

pub struct Sync {
    pub raw: usize,

    pub static fn fromRaw(id: usize): Sync {
        return .{ .raw = id };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }
}

pub struct Image {
    pub raw: usize,

    pub static fn fromRaw(id: usize): Image {
        return .{ .raw = id };
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }
}

/// EGL specification version (`khronos_egl::Version`).
pub const Version = enum {
    V1_0,
    V1_1,
    V1_2,
    V1_3,
    V1_4,
    V1_5,

    pub fn major(): i32 {
        return 1;
    }

    pub fn minor(): i32 {
        return switch (_) {
            .V1_0 => 0,
            .V1_1 => 1,
            .V1_2 => 2,
            .V1_3 => 3,
            .V1_4 => 4,
            .V1_5 => 5,
        };
    }

    pub static fn fromMajorMinor(maj: i32, min: i32): Version? {
        if (maj != 1) return null;
        return switch (min) {
            0 => .V1_0,
            1 => .V1_1,
            2 => .V1_2,
            3 => .V1_3,
            4 => .V1_4,
            5 => .V1_5,
            else => null,
        };
    }

    pub fn atLeast(other: Version): bool {
        return _.minor() >= other.minor();
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .V1_0 => "1.0",
            .V1_1 => "1.1",
            .V1_2 => "1.2",
            .V1_3 => "1.3",
            .V1_4 => "1.4",
            .V1_5 => "1.5",
        };
    }
};

/// Bound client rendering API (`eglBindAPI` / `eglQueryAPI`).
pub const ClientApi = enum(u32) {
    OpenGLES = OPENGL_ES_API,
    OpenVG = OPENVG_API,
    OpenGL = OPENGL_API,

    pub static fn fromEnum(val: u32): ClientApi? {
        return switch (val) {
            OPENGL_ES_API => .OpenGLES,
            OPENVG_API => .OpenVG,
            OPENGL_API => .OpenGL,
            else => null,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .OpenGLES => "OpenGL_ES",
            .OpenVG => "OpenVG",
            .OpenGL => "OpenGL",
        };
    }
};

/// Builder for `EGL_NONE`-terminated `EGLint` attribute lists.
pub struct AttribListBuilder {
    pub items: std.ArrayList(i32),

    pub static fn init(): AttribListBuilder {
        return .{ .items = .empty };
    }

    pub fn push(*_, allocator: std.mem.Allocator, key: i32, val: i32): !void {
        try _.items.append(allocator, key);
        try _.items.append(allocator, val);
    }

    pub fn finish(*_, allocator: std.mem.Allocator): ![]i32 {
        try _.items.append(allocator, NONE);
        return try _.items.toOwnedSlice(allocator);
    }

    pub fn pairCount(): usize {
        return _.items.items.len / 2;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }
}

/// Builder for `EGL_NONE`-terminated `EGLAttrib` (`isize`) attribute lists (EGL 1.5).
pub struct Attrib64ListBuilder {
    pub items: std.ArrayList(isize),

    pub static fn init(): Attrib64ListBuilder {
        return .{ .items = .empty };
    }

    pub fn push(*_, allocator: std.mem.Allocator, key: i32, val: isize): !void {
        try _.items.append(allocator, @as(isize, key));
        try _.items.append(allocator, val);
    }

    pub fn finish(*_, allocator: std.mem.Allocator): ![]isize {
        try _.items.append(allocator, @as(isize, NONE));
        return try _.items.toOwnedSlice(allocator);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }
}
