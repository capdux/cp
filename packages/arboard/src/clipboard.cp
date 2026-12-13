// arboard::clipboard — Cross-platform Clipboard, Get, Set & Clear ergonomic API (src/lib.rs)
const std = @import("std");
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags } from "./common.cp";
import { LinuxClipboard, LinuxSetOptions } from "./linux_mod.cp";
import { OsxClipboard } from "./osx.cp";
import { WindowsClipboard, WindowsSetOptions } from "./windows.cp";

/// Target OS clipboard backend selector.
pub const ClipboardPlatform = enum {
    LinuxX11,
    LinuxWayland,
    MacOs,
    Windows,

    pub fn label(): []const u8 {
        return switch (_) {
            .LinuxX11 => "linux-x11",
            .LinuxWayland => "linux-wayland",
            .MacOs => "macos",
            .Windows => "windows",
        };
    }
};

/// Internal platform backend union for `Clipboard`.
pub const PlatformBackend = union(enum) {
    linux: LinuxClipboard,
    osx: OsxClipboard,
    windows: WindowsClipboard,
};

/// Cross-platform OS clipboard handle (`arboard::Clipboard`).
pub struct Clipboard {
    pub platform: ClipboardPlatform,
    pub backend: PlatformBackend,

    /// Create a default `Clipboard` instance for the current host (X11/Linux default).
    pub static fn new(allocator: std.mem.Allocator): !Clipboard {
        return try Clipboard.withPlatform(allocator, .LinuxX11);
    }

    /// Create a `Clipboard` bound to a specific OS backend (`LinuxX11`, `LinuxWayland`, `MacOs`, `Windows`).
    pub static fn withPlatform(allocator: std.mem.Allocator, platform: ClipboardPlatform): !Clipboard {
        return switch (platform) {
            .LinuxX11 => .{
                .platform = .LinuxX11,
                .backend = .{ .linux = try LinuxClipboard.initX11(allocator, ":0") },
            },
            .LinuxWayland => .{
                .platform = .LinuxWayland,
                .backend = .{ .linux = try LinuxClipboard.initWayland(allocator, "wayland-0") },
            },
            .MacOs => .{
                .platform = .MacOs,
                .backend = .{ .osx = OsxClipboard.init() },
            },
            .Windows => .{
                .platform = .Windows,
                .backend = .{ .windows = WindowsClipboard.init() },
            },
        };
    }

    /// Fetch UTF-8 text from the clipboard (`Clipboard::get_text`).
    pub fn getText(*_, allocator: std.mem.Allocator): ![]u8 {
        return try _.get().text(allocator);
    }

    /// Place UTF-8 text onto the clipboard (`Clipboard::set_text`).
    pub fn setText(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        try _.set().text(allocator, text);
    }

    /// Place HTML + optional fallback plain text onto the clipboard (`Clipboard::set_html`).
    pub fn setHtml(*_, allocator: std.mem.Allocator, html: []const u8, alt_text: ([]const u8)?): !void {
        try _.set().html(allocator, html, alt_text);
    }

    /// Fetch HTML from the clipboard (`Clipboard::get().html()`).
    pub fn getHtml(*_, allocator: std.mem.Allocator): ![]u8 {
        return try _.get().html(allocator);
    }

    /// Fetch an RGBA8888 `ImageData` from the clipboard (`Clipboard::get_image`).
    pub fn getImage(*_, allocator: std.mem.Allocator): !ImageData {
        return try _.get().image(allocator);
    }

    /// Place an RGBA8888 `ImageData` onto the clipboard (`Clipboard::set_image`).
    pub fn setImage(*_, allocator: std.mem.Allocator, img: ImageData): !void {
        try _.set().image(allocator, img);
    }

    /// Clear all contents from the clipboard (`Clipboard::clear`).
    pub fn clear(*_, allocator: std.mem.Allocator): !void {
        try _.clearWith().execute(allocator);
    }

    /// Start a configurable `Get` builder (`Clipboard::get`).
    pub fn get(*_): GetBuilder {
        return GetBuilder.init(_);
    }

    /// Start a configurable `Set` builder (`Clipboard::set`).
    pub fn set(*_): SetBuilder {
        return SetBuilder.init(_);
    }

    /// Start a configurable `Clear` builder (`Clipboard::clear_with`).
    pub fn clearWith(*_): ClearBuilder {
        return ClearBuilder.init(_);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.backend) {
            .linux => |*l| l.deinit(allocator),
            .osx => |*o| o.deinit(allocator),
            .windows => |*w| w.deinit(allocator),
        }
    }
}

/// Configurable clipboard read builder (`arboard::Get`).
pub struct GetBuilder {
    pub clip: *Clipboard,
    pub linux_kind: LinuxClipboardKind = .Clipboard,

    pub static fn init(clip: *Clipboard): GetBuilder {
        return .{ .clip = clip, .linux_kind = .Clipboard };
    }

    pub fn clipboard(kind: LinuxClipboardKind): GetBuilder {
        return .{ .clip = _.clip, .linux_kind = kind };
    }

    pub fn text(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.clip.backend) {
            .linux => |*l| try l.getText(allocator, _.linux_kind),
            .osx => |*o| try o.getText(allocator),
            .windows => |*w| try w.getText(allocator),
        };
    }

    pub fn html(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.clip.backend) {
            .linux => |*l| try l.getHtml(allocator, _.linux_kind),
            .osx => |*o| try o.getHtml(allocator),
            .windows => |*w| try w.getHtml(allocator),
        };
    }

    pub fn image(allocator: std.mem.Allocator): !ImageData {
        return switch (_.clip.backend) {
            .linux => |*l| try l.getImage(allocator, _.linux_kind),
            .osx => |*o| try o.getImage(allocator),
            .windows => |*w| try w.getImage(allocator),
        };
    }

    pub fn fileList(allocator: std.mem.Allocator): ![][]u8 {
        return switch (_.clip.backend) {
            .linux => |*l| try l.getFileList(allocator, _.linux_kind),
            .osx => |*o| try o.getFileList(allocator),
            .windows => |*w| try w.getFileList(allocator),
        };
    }
}

/// Configurable clipboard write builder (`arboard::Set`).
pub struct SetBuilder {
    pub clip: *Clipboard,
    pub linux_opts: LinuxSetOptions = .{},
    pub win_opts: WindowsSetOptions = .{},
    pub privacy: PrivacyFlags = .{},

    pub static fn init(clip: *Clipboard): SetBuilder {
        return .{
            .clip = clip,
            .linux_opts = LinuxSetOptions.defaults(),
            .win_opts = WindowsSetOptions.defaults(),
            .privacy = PrivacyFlags.none(),
        };
    }

    pub fn clipboard(kind: LinuxClipboardKind): SetBuilder {
        return .{
            .clip = _.clip,
            .linux_opts = _.linux_opts.withKind(kind),
            .win_opts = _.win_opts,
            .privacy = _.privacy,
        };
    }

    pub fn excludeFromHistory(): SetBuilder {
        return .{
            .clip = _.clip,
            .linux_opts = _.linux_opts.withExcludeFromHistory(),
            .win_opts = _.win_opts.withExcludeFromHistory(),
            .privacy = PrivacyFlags.sensitive(),
        };
    }

    pub fn text(allocator: std.mem.Allocator, value: []const u8): !void {
        switch (_.clip.backend) {
            .linux => |*l| try l.setText(allocator, _.linux_opts, value),
            .osx => |*o| try o.setText(allocator, value, _.privacy),
            .windows => |*w| try w.setText(allocator, value, _.win_opts),
        }
    }

    pub fn html(allocator: std.mem.Allocator, html_str: []const u8, alt_text: ([]const u8)?): !void {
        switch (_.clip.backend) {
            .linux => |*l| try l.setHtml(allocator, _.linux_opts, html_str, alt_text),
            .osx => |*o| try o.setHtml(allocator, html_str, alt_text, _.privacy),
            .windows => |*w| try w.setHtml(allocator, html_str, alt_text, _.win_opts),
        }
    }

    pub fn image(allocator: std.mem.Allocator, img: ImageData): !void {
        switch (_.clip.backend) {
            .linux => |*l| try l.setImage(allocator, _.linux_opts, img),
            .osx => |*o| try o.setImage(allocator, img, _.privacy),
            .windows => |*w| try w.setImage(allocator, img, _.win_opts),
        }
    }

    pub fn fileList(allocator: std.mem.Allocator, paths: []const []const u8): !void {
        switch (_.clip.backend) {
            .linux => |*l| try l.setFileList(allocator, _.linux_opts.kind, paths),
            .osx => |*o| try o.setFileList(allocator, paths),
            .windows => |*w| try w.setFileList(allocator, paths),
        }
    }
}

/// Configurable clipboard clear builder (`arboard::Clear`).
pub struct ClearBuilder {
    pub clip: *Clipboard,
    pub linux_kind: LinuxClipboardKind = .Clipboard,

    pub static fn init(clip: *Clipboard): ClearBuilder {
        return .{ .clip = clip, .linux_kind = .Clipboard };
    }

    pub fn clipboard(kind: LinuxClipboardKind): ClearBuilder {
        return .{ .clip = _.clip, .linux_kind = kind };
    }

    pub fn execute(allocator: std.mem.Allocator): !void {
        switch (_.clip.backend) {
            .linux => |*l| try l.clear(allocator, _.linux_kind),
            .osx => |*o| {
                * = o.clearContents(allocator);
            },
            .windows => |*w| try w.clear(allocator),
        }
    }
}
