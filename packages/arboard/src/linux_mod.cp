// arboard::platform::linux — Automatic Wayland/X11 dispatcher & Linux-specific extensions (src/platform/linux/mod.rs)
const std = @import("std");
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags, WaitConfig } from "./common.cp";
import { WaylandClipboard } from "./linux_wayland.cp";
import { X11Clipboard } from "./linux_x11.cp";

/// Active Linux display server backend selected at runtime.
pub const LinuxBackendKind = enum {
    Wayland,
    X11,

    pub fn label(): []const u8 {
        return switch (_) {
            .Wayland => "wayland",
            .X11 => "x11",
        };
    }
};

/// Select the preferred Linux clipboard backend given `$WAYLAND_DISPLAY` and `$DISPLAY`.
pub fn detectLinuxBackend(wayland_display: ([]const u8)?, x11_display: ([]const u8)?): !LinuxBackendKind {
    if (wd := wayland_display) {
        if (wd.len > 0) return .Wayland;
    }
    if (xd := x11_display) {
        if (xd.len > 0) return .X11;
    }
    return ArboardError.ClipboardNotSupported;
}

/// Linux-specific `set` options (`arboard::SetExtLinux`).
pub struct LinuxSetOptions {
    pub kind: LinuxClipboardKind = .Clipboard,
    pub wait: WaitConfig = .None,
    pub wait_timeout_ms: u64 = 0,
    pub privacy: PrivacyFlags = .{},

    pub static fn defaults(): LinuxSetOptions {
        return .{};
    }

    pub fn withKind(k: LinuxClipboardKind): LinuxSetOptions {
        return .{
            .kind = k,
            .wait = _.wait,
            .wait_timeout_ms = _.wait_timeout_ms,
            .privacy = _.privacy,
        };
    }

    pub fn withWait(): LinuxSetOptions {
        return .{
            .kind = _.kind,
            .wait = .UntilReplaced,
            .wait_timeout_ms = 0,
            .privacy = _.privacy,
        };
    }

    pub fn withExcludeFromHistory(): LinuxSetOptions {
        return .{
            .kind = _.kind,
            .wait = _.wait,
            .wait_timeout_ms = _.wait_timeout_ms,
            .privacy = PrivacyFlags.sensitive(),
        };
    }
}

/// Unified Linux clipboard wrapping either `WaylandClipboard` or `X11Clipboard`.
pub const LinuxClipboard = union(enum) {
    wayland: WaylandClipboard,
    x11: X11Clipboard,

    pub static fn initWayland(allocator: std.mem.Allocator, display: []const u8): !LinuxClipboard {
        return .{ .wayland = try WaylandClipboard.init(allocator, display) };
    }

    pub static fn initX11(allocator: std.mem.Allocator, display: []const u8): !LinuxClipboard {
        return .{ .x11 = try X11Clipboard.init(allocator, display) };
    }

    pub fn backendKind(): LinuxBackendKind {
        return switch (_) {
            .wayland => .Wayland,
            .x11 => .X11,
        };
    }

    pub fn setText(*_, allocator: std.mem.Allocator, opts: LinuxSetOptions, text: []const u8): !void {
        switch (_.*) {
            .wayland => |*w| try w.setText(allocator, opts.kind, text, opts.privacy),
            .x11 => |*x| try x.setText(allocator, opts.kind, text, opts.privacy),
        }
    }

    pub fn getText(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8 {
        return switch (_.*) {
            .wayland => |*w| try w.getText(allocator, kind),
            .x11 => |*x| try x.getText(allocator, kind),
        };
    }

    pub fn setHtml(*_, allocator: std.mem.Allocator, opts: LinuxSetOptions, html: []const u8, alt_text: ([]const u8)?): !void {
        switch (_.*) {
            .wayland => |*w| try w.setHtml(allocator, opts.kind, html, alt_text, opts.privacy),
            .x11 => |*x| try x.setHtml(allocator, opts.kind, html, alt_text, opts.privacy),
        }
    }

    pub fn getHtml(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8 {
        return switch (_.*) {
            .wayland => |*w| try w.getHtml(allocator, kind),
            .x11 => |*x| try x.getHtml(allocator, kind),
        };
    }

    pub fn setImage(*_, allocator: std.mem.Allocator, opts: LinuxSetOptions, img: ImageData): !void {
        switch (_.*) {
            .wayland => |*w| try w.setImage(allocator, opts.kind, img, opts.privacy),
            .x11 => |*x| try x.setImage(allocator, opts.kind, img, opts.privacy),
        }
    }

    pub fn getImage(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !ImageData {
        return switch (_.*) {
            .wayland => |*w| try w.getImage(allocator, kind),
            .x11 => |*x| try x.getImage(allocator, kind),
        };
    }

    pub fn setFileList(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, paths: []const []const u8): !void {
        switch (_.*) {
            .wayland => |*w| try w.setFileList(allocator, kind, paths),
            .x11 => |*x| try x.setFileList(allocator, kind, paths),
        }
    }

    pub fn getFileList(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![][]u8 {
        return switch (_.*) {
            .wayland => |*w| try w.getFileList(allocator, kind),
            .x11 => |*x| try x.getFileList(allocator, kind),
        };
    }

    pub fn clear(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !void {
        switch (_.*) {
            .wayland => |*w| try w.clear(allocator, kind),
            .x11 => |*x| x.clear(allocator, kind),
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .wayland => |*w| w.deinit(allocator),
            .x11 => |*x| x.deinit(allocator),
        }
    }
};
