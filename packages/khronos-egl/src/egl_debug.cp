// khronos_egl::egl_debug — EGL_KHR_debug severity/object labels, debug logger & version negotiator
const std = @import("std");
import { Version } from "./types.cp";

/// `EGL_KHR_debug` object type tokens (`0x33B0..=0x33B7`).
pub const OBJECT_THREAD_KHR: u32 = 0x33B0;
pub const OBJECT_DISPLAY_KHR: u32 = 0x33B1;
pub const OBJECT_CONTEXT_KHR: u32 = 0x33B2;
pub const OBJECT_SURFACE_KHR: u32 = 0x33B3;
pub const OBJECT_IMAGE_KHR: u32 = 0x33B4;
pub const OBJECT_SYNC_KHR: u32 = 0x33B5;
pub const OBJECT_STREAM_KHR: u32 = 0x33B6;

/// `EGL_KHR_debug` message severity tokens (`0x33B9..=0x33BC`).
pub const DEBUG_MSG_CRITICAL_KHR: u32 = 0x33B9;
pub const DEBUG_MSG_ERROR_KHR: u32 = 0x33BA;
pub const DEBUG_MSG_WARN_KHR: u32 = 0x33BB;
pub const DEBUG_MSG_INFO_KHR: u32 = 0x33BC;

/// Structured severity level for `EGL_KHR_debug`.
pub const DebugSeverity = enum(u32) {
    Critical = DEBUG_MSG_CRITICAL_KHR,
    Error = DEBUG_MSG_ERROR_KHR,
    Warn = DEBUG_MSG_WARN_KHR,
    Info = DEBUG_MSG_INFO_KHR,

    pub fn label(): []const u8 {
        return switch (_) {
            .Critical => "CRITICAL",
            .Error => "ERROR",
            .Warn => "WARN",
            .Info => "INFO",
        };
    }
};

/// Single diagnostic message emitted by `EGL_KHR_debug`.
pub struct DebugMessage {
    pub error_code: i32,
    pub command: []u8,
    pub severity: DebugSeverity,
    pub message: []u8,

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "[EGL/{s}] {s} (0x{x}): {s}",
            .{ _.severity.label(), _.command, _.error_code, _.message },
        );
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.command); }
        unsafe { allocator.free(_.message); }
    }
}

/// Object debug label entry (`eglLabelObjectKHR`).
pub struct ObjectLabel {
    pub object_type: u32,
    pub handle: usize,
    pub label: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
    }
}

/// `EGL_KHR_debug` message collector and object-label registry.
pub struct EglDebugLogger {
    pub critical_enabled: bool = true,
    pub error_enabled: bool = true,
    pub warn_enabled: bool = true,
    pub info_enabled: bool = false,
    pub messages: std.ArrayList(DebugMessage),
    pub labels: std.ArrayList(ObjectLabel),

    pub static fn init(): EglDebugLogger {
        return .{
            .critical_enabled = true,
            .error_enabled = true,
            .warn_enabled = true,
            .info_enabled = false,
            .messages = .empty,
            .labels = .empty,
        };
    }

    pub fn setEnabled(*_, severity: DebugSeverity, enabled: bool) {
        switch (severity) {
            .Critical => _.critical_enabled = enabled,
            .Error => _.error_enabled = enabled,
            .Warn => _.warn_enabled = enabled,
            .Info => _.info_enabled = enabled,
        }
    }

    pub fn isEnabled(severity: DebugSeverity): bool {
        return switch (severity) {
            .Critical => _.critical_enabled,
            .Error => _.error_enabled,
            .Warn => _.warn_enabled,
            .Info => _.info_enabled,
        };
    }

    pub fn log(*_, allocator: std.mem.Allocator, error_code: i32, command: []const u8, severity: DebugSeverity, msg: []const u8): !void {
        if (!_.isEnabled(severity)) return;
        const dc = try unsafe { allocator.dupe(u8, command) };
        errdefer { unsafe { allocator.free(dc); } }
        const dm = try unsafe { allocator.dupe(u8, msg) };
        try _.messages.append(allocator, .{
            .error_code = error_code,
            .command = dc,
            .severity = severity,
            .message = dm,
        });
    }

    pub fn labelObject(*_, allocator: std.mem.Allocator, object_type: u32, handle: usize, label: []const u8): !void {
        let i: usize = 0;
        while (i < _.labels.items.len) : (i += 1) {
            if (_.labels.items[i].object_type == object_type and _.labels.items[i].handle == handle) {
                unsafe { allocator.free(_.labels.items[i].label); }
                _.labels.items[i].label = try unsafe { allocator.dupe(u8, label) };
                return;
            }
        }
        try _.labels.append(allocator, .{
            .object_type = object_type,
            .handle = handle,
            .label = try unsafe { allocator.dupe(u8, label) },
        });
    }

    pub fn getObjectLabel(object_type: u32, handle: usize): ([]const u8)? {
        for (l of _.labels.items) {
            if (l.object_type == object_type and l.handle == handle) return l.label;
        }
        return null;
    }

    pub fn messageCount(): usize {
        return _.messages.items.len;
    }

    pub fn clearMessages(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.messages.items.len) : (i += 1) _.messages.items[i].deinit(allocator);
        _.messages.clearRetainingCapacity();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clearMessages(allocator);
        _.messages.deinit(allocator);
        let i: usize = 0;
        while (i < _.labels.items.len) : (i += 1) _.labels.items[i].deinit(allocator);
        _.labels.deinit(allocator);
    }
}

/// Negotiate the highest common EGL `Version` between client requirements and display capabilities.
pub fn negotiateVersion(requested_min: Version, display_max: Version): Version? {
    if (!display_max.atLeast(requested_min)) return null;
    return display_max;
}

/// Parse an EGL version string such as `"1.5 Mesa 24.0"` into a `Version` enum.
pub fn parseVersionString(ver_str: []const u8): Version? {
    const trimmed = std.mem.trimStart(u8, ver_str, " \t");
    const sp = std.mem.indexOfAny(u8, trimmed, " \t\r\n") orelse trimmed.len;
    const token = trimmed[0..sp];
    const dot = std.mem.indexOfScalar(u8, token, '.') orelse return null;
    const maj = std.fmt.parseInt(i32, token[0..dot], 10) catch return null;
    const min = std.fmt.parseInt(i32, token[dot + 1 ..], 10) catch return null;
    return Version.fromMajorMinor(maj, min);
}

/// Return a human-readable object type name for an `EGL_KHR_debug` object token.
pub fn debugObjectTypeName(obj_type: u32): []const u8 {
    return switch (obj_type) {
        OBJECT_THREAD_KHR => "Thread",
        OBJECT_DISPLAY_KHR => "Display",
        OBJECT_CONTEXT_KHR => "Context",
        OBJECT_SURFACE_KHR => "Surface",
        OBJECT_IMAGE_KHR => "Image",
        OBJECT_SYNC_KHR => "Sync",
        OBJECT_STREAM_KHR => "Stream",
        else => "Unknown",
    };
}

/// Check whether a `DebugSeverity` represents a failure (`Critical` or `Error`).
pub fn isErrorSeverity(sev: DebugSeverity): bool {
    return sev == .Critical or sev == .Error;
}

/// Check whether a `DebugSeverity` is informational (`Warn` or `Info`).
pub fn isInformationalSeverity(sev: DebugSeverity): bool {
    return sev == .Warn or sev == .Info;
}
