// khronos_egl::dynamic — Dynamic EGL library loader & proc address table (eglGetProcAddress)
const std = @import("std");
import { EglError, Version } from "./types.cp";
import { Instance } from "./instance.cp";

/// Entry in a dynamic EGL symbol table (`eglGetProcAddress`).
pub struct EglProcEntry {
    pub name: []const u8,
    pub min_version: Version,
    pub available: bool,
    pub address: usize,
}

/// Complete catalog of core EGL 1.0 - 1.5 entry point names loaded by `DynamicInstance`.
pub const CORE_EGL_SYMBOLS: [36]EglProcEntry = .{
    .{ .name = "eglChooseConfig", .min_version = .V1_0, .available = true, .address = 0xE001 },
    .{ .name = "eglCopyBuffers", .min_version = .V1_0, .available = true, .address = 0xE002 },
    .{ .name = "eglCreateContext", .min_version = .V1_0, .available = true, .address = 0xE003 },
    .{ .name = "eglCreatePbufferSurface", .min_version = .V1_0, .available = true, .address = 0xE004 },
    .{ .name = "eglCreatePixmapSurface", .min_version = .V1_0, .available = true, .address = 0xE005 },
    .{ .name = "eglCreateWindowSurface", .min_version = .V1_0, .available = true, .address = 0xE006 },
    .{ .name = "eglDestroyContext", .min_version = .V1_0, .available = true, .address = 0xE007 },
    .{ .name = "eglDestroySurface", .min_version = .V1_0, .available = true, .address = 0xE008 },
    .{ .name = "eglGetConfigAttrib", .min_version = .V1_0, .available = true, .address = 0xE009 },
    .{ .name = "eglGetConfigs", .min_version = .V1_0, .available = true, .address = 0xE00A },
    .{ .name = "eglGetCurrentDisplay", .min_version = .V1_0, .available = true, .address = 0xE00B },
    .{ .name = "eglGetCurrentSurface", .min_version = .V1_0, .available = true, .address = 0xE00C },
    .{ .name = "eglGetDisplay", .min_version = .V1_0, .available = true, .address = 0xE00D },
    .{ .name = "eglGetError", .min_version = .V1_0, .available = true, .address = 0xE00E },
    .{ .name = "eglGetProcAddress", .min_version = .V1_0, .available = true, .address = 0xE00F },
    .{ .name = "eglInitialize", .min_version = .V1_0, .available = true, .address = 0xE010 },
    .{ .name = "eglMakeCurrent", .min_version = .V1_0, .available = true, .address = 0xE011 },
    .{ .name = "eglQueryContext", .min_version = .V1_0, .available = true, .address = 0xE012 },
    .{ .name = "eglQueryString", .min_version = .V1_0, .available = true, .address = 0xE013 },
    .{ .name = "eglQuerySurface", .min_version = .V1_0, .available = true, .address = 0xE014 },
    .{ .name = "eglSwapBuffers", .min_version = .V1_0, .available = true, .address = 0xE015 },
    .{ .name = "eglTerminate", .min_version = .V1_0, .available = true, .address = 0xE016 },
    .{ .name = "eglWaitGL", .min_version = .V1_0, .available = true, .address = 0xE017 },
    .{ .name = "eglWaitNative", .min_version = .V1_0, .available = true, .address = 0xE018 },
    .{ .name = "eglBindTexImage", .min_version = .V1_1, .available = true, .address = 0xE019 },
    .{ .name = "eglReleaseTexImage", .min_version = .V1_1, .available = true, .address = 0xE01A },
    .{ .name = "eglSurfaceAttrib", .min_version = .V1_1, .available = true, .address = 0xE01B },
    .{ .name = "eglSwapInterval", .min_version = .V1_1, .available = true, .address = 0xE01C },
    .{ .name = "eglBindAPI", .min_version = .V1_2, .available = true, .address = 0xE01D },
    .{ .name = "eglQueryAPI", .min_version = .V1_2, .available = true, .address = 0xE01E },
    .{ .name = "eglReleaseThread", .min_version = .V1_2, .available = true, .address = 0xE01F },
    .{ .name = "eglWaitClient", .min_version = .V1_2, .available = true, .address = 0xE020 },
    .{ .name = "eglGetCurrentContext", .min_version = .V1_4, .available = true, .address = 0xE021 },
    .{ .name = "eglCreateSync", .min_version = .V1_5, .available = true, .address = 0xE022 },
    .{ .name = "eglDestroySync", .min_version = .V1_5, .available = true, .address = 0xE023 },
    .{ .name = "eglGetPlatformDisplay", .min_version = .V1_5, .available = true, .address = 0xE024 },
};

/// Dynamic EGL library instance (`khronos_egl::DynamicInstance<EGL1_5>`).
pub struct DynamicInstance {
    pub library_name: []u8,
    pub loaded_version: Version,
    pub instance: Instance,

    pub static fn loadDefault(allocator: std.mem.Allocator): !DynamicInstance {
        return try DynamicInstance.loadFromFilename(allocator, "libEGL.so.1", .V1_5);
    }

    pub static fn loadFromFilename(allocator: std.mem.Allocator, filename: []const u8, ver: Version): !DynamicInstance {
        const name = try unsafe { allocator.dupe(u8, filename) };
        errdefer { unsafe { allocator.free(name); } }
        const inst = try Instance.init(allocator);
        return .{
            .library_name = name,
            .loaded_version = ver,
            .instance = inst,
        };
    }

    /// Resolve a symbol address (`eglGetProcAddress`) honoring the loaded EGL version.
    pub fn getProcAddress(symbol_name: []const u8): usize? {
        for (entry of CORE_EGL_SYMBOLS) {
            if (std.mem.eql(u8, entry.name, symbol_name)) {
                if (_.loaded_version.atLeast(entry.min_version) and entry.available) {
                    return entry.address;
                }
                return null;
            }
        }
        return null;
    }

    /// Check whether this dynamic instance supports at least `target_ver` (`upcast`).
    pub fn supportsVersion(target_ver: Version): bool {
        return _.loaded_version.atLeast(target_ver);
    }

    pub fn requireProc(symbol_name: []const u8): !usize {
        return _.getProcAddress(symbol_name) orelse EglError.SymbolNotFound;
    }

    pub fn loadedSymbolCount(): usize {
        let count: usize = 0;
        for (entry of CORE_EGL_SYMBOLS) {
            if (_.loaded_version.atLeast(entry.min_version) and entry.available) {
                count += 1;
            }
        }
        return count;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.library_name); }
        _.instance.deinit(allocator);
    }
}
