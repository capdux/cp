// arboard::platform_caps — Cross-platform capability matrix, environment probe & diagnostics
const std = @import("std");
import { Clipboard, ClipboardPlatform } from "./clipboard.cp";
import { ImageData } from "./common.cp";

/// Capability matrix describing supported features for each `ClipboardPlatform`.
pub struct PlatformCapabilities {
    pub platform: ClipboardPlatform,
    pub supports_text: bool,
    pub supports_html: bool,
    pub supports_image: bool,
    pub supports_file_list: bool,
    pub supports_primary_selection: bool,
    pub supports_secondary_selection: bool,
    pub supports_history_exclusion: bool,
    pub supports_cloud_exclusion: bool,
    pub requires_owner_daemon: bool,

    pub static fn forPlatform(platform: ClipboardPlatform): PlatformCapabilities {
        return switch (platform) {
            .LinuxX11 => .{
                .platform = .LinuxX11,
                .supports_text = true,
                .supports_html = true,
                .supports_image = true,
                .supports_file_list = true,
                .supports_primary_selection = true,
                .supports_secondary_selection = true,
                .supports_history_exclusion = true,
                .supports_cloud_exclusion = false,
                .requires_owner_daemon = true,
            },
            .LinuxWayland => .{
                .platform = .LinuxWayland,
                .supports_text = true,
                .supports_html = true,
                .supports_image = true,
                .supports_file_list = true,
                .supports_primary_selection = true,
                .supports_secondary_selection = false,
                .supports_history_exclusion = true,
                .supports_cloud_exclusion = false,
                .requires_owner_daemon = true,
            },
            .MacOs => .{
                .platform = .MacOs,
                .supports_text = true,
                .supports_html = true,
                .supports_image = true,
                .supports_file_list = true,
                .supports_primary_selection = false,
                .supports_secondary_selection = false,
                .supports_history_exclusion = true,
                .supports_cloud_exclusion = false,
                .requires_owner_daemon = false,
            },
            .Windows => .{
                .platform = .Windows,
                .supports_text = true,
                .supports_html = true,
                .supports_image = true,
                .supports_file_list = true,
                .supports_primary_selection = false,
                .supports_secondary_selection = false,
                .supports_history_exclusion = true,
                .supports_cloud_exclusion = true,
                .requires_owner_daemon = false,
            },
        };
    }

    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "{s}: text={} html={} img={} files={} primary={} exclude_hist={} daemon={}",
            .{
                _.platform.label(),
                _.supports_text,
                _.supports_html,
                _.supports_image,
                _.supports_file_list,
                _.supports_primary_selection,
                _.supports_history_exclusion,
                _.requires_owner_daemon,
            },
        );
    }
}

/// Environment probe input used to select the best `ClipboardPlatform`.
pub struct EnvProbe {
    pub os_name: []const u8,
    pub wayland_display: ([]const u8)? = null,
    pub x11_display: ([]const u8)? = null,

    pub fn recommendPlatform(): ClipboardPlatform? {
        if (std.mem.eql(u8, _.os_name, "windows")) return .Windows;
        if (std.mem.eql(u8, _.os_name, "macos") or std.mem.eql(u8, _.os_name, "darwin")) return .MacOs;
        if (wd := _.wayland_display) {
            if (wd.len > 0) return .LinuxWayland;
        }
        if (xd := _.x11_display) {
            if (xd.len > 0) return .LinuxX11;
        }
        return null;
    }
}

/// Diagnostic result of running a round-trip self-test against a `ClipboardPlatform`.
pub struct DiagnosticResult {
    pub platform: ClipboardPlatform,
    pub text_ok: bool,
    pub html_ok: bool,
    pub image_ok: bool,
    pub clear_ok: bool,

    pub fn allPassed(): bool {
        return _.text_ok and _.html_ok and _.image_ok and _.clear_ok;
    }
}

/// Execute a non-destructive self-diagnostic round-trip on an isolated `Clipboard` backend.
pub fn runBackendDiagnostic(allocator: std.mem.Allocator, platform: ClipboardPlatform): !DiagnosticResult {
    let clip = try Clipboard.withPlatform(allocator, platform);
    defer clip.deinit(allocator);

    try clip.setText(allocator, "arboard-diag-text");
    const got_text = try clip.getText(allocator);
    defer { unsafe { allocator.free(got_text); } }
    const text_ok = std.mem.eql(u8, got_text, "arboard-diag-text");

    try clip.setHtml(allocator, "<p>diag</p>", "diag");
    const got_html = try clip.getHtml(allocator);
    defer { unsafe { allocator.free(got_html); } }
    const html_ok = std.mem.eql(u8, got_html, "<p>diag</p>");

    let img = try ImageData.solid(allocator, 2, 2, 10, 20, 30, 255);
    defer img.deinit(allocator);
    try clip.setImage(allocator, img);
    let got_img = try clip.getImage(allocator);
    defer got_img.deinit(allocator);
    const image_ok = img.eql(got_img);

    try clip.clear(allocator);
    let clear_ok = true;
    const after_clear: ([]u8)? = clip.getText(allocator) catch null;
    if (t := after_clear) {
        unsafe { allocator.free(t); }
        clear_ok = false;
    }

    return .{
        .platform = platform,
        .text_ok = text_ok,
        .html_ok = html_ok,
        .image_ok = image_ok,
        .clear_ok = clear_ok,
    };
}
