// arboard::platform::windows — Windows Win32 clipboard backend reusing packages/clipboard-win (src/platform/windows.rs)
const std = @import("std");
import {
    ClipboardOptions,
    RawClipboard,
} from "../../clipboard-win/src/index.cp";
import { ArboardError, ImageData, PrivacyFlags } from "./common.cp";

/// Windows 10+ privacy clipboard format names (`arboard::SetExtWindows`).
pub const WIN_FMT_EXCLUDE_MONITOR = "ExcludeClipboardContentFromMonitorProcessing";
pub const WIN_FMT_CAN_INCLUDE_HISTORY = "CanIncludeInClipboardHistory";
pub const WIN_FMT_CAN_UPLOAD_CLOUD = "CanUploadToCloudClipboard";

/// Windows-specific `set` options (`arboard::SetExtWindows`).
pub struct WindowsSetOptions {
    pub privacy: PrivacyFlags = .{},

    pub static fn defaults(): WindowsSetOptions {
        return .{};
    }

    pub fn withExcludeFromHistory(): WindowsSetOptions {
        return .{
            .privacy = .{
                .exclude_from_history = true,
                .exclude_from_cloud = _.privacy.exclude_from_cloud,
                .exclude_from_monitoring = _.privacy.exclude_from_monitoring,
            },
        };
    }

    pub fn withExcludeFromCloud(): WindowsSetOptions {
        return .{
            .privacy = .{
                .exclude_from_history = _.privacy.exclude_from_history,
                .exclude_from_cloud = true,
                .exclude_from_monitoring = _.privacy.exclude_from_monitoring,
            },
        };
    }

    pub fn withExcludeFromMonitoring(): WindowsSetOptions {
        return .{
            .privacy = .{
                .exclude_from_history = _.privacy.exclude_from_history,
                .exclude_from_cloud = _.privacy.exclude_from_cloud,
                .exclude_from_monitoring = true,
            },
        };
    }
}

/// Windows clipboard backend built on top of `packages/clipboard-win`'s `RawClipboard`.
pub struct WindowsClipboard {
    pub raw: RawClipboard,
    pub image_cache: ImageData?,

    pub static fn init(): WindowsClipboard {
        return .{
            .raw = RawClipboard.init(),
            .image_cache = null,
        };
    }

    fn applyWindowsPrivacy(*_, allocator: std.mem.Allocator, privacy: PrivacyFlags): !void {
        const zero_dword: [4]u8 = std.mem.zeroes([4]u8);
        if (privacy.exclude_from_monitoring) {
            const fid = try _.raw.registerFormat(allocator, WIN_FMT_EXCLUDE_MONITOR);
            try _.raw.setBytes(allocator, fid, &zero_dword, ClipboardOptions.noClear());
        }
        if (privacy.exclude_from_history) {
            const fid = try _.raw.registerFormat(allocator, WIN_FMT_CAN_INCLUDE_HISTORY);
            try _.raw.setBytes(allocator, fid, &zero_dword, ClipboardOptions.noClear());
        }
        if (privacy.exclude_from_cloud) {
            const fid = try _.raw.registerFormat(allocator, WIN_FMT_CAN_UPLOAD_CLOUD);
            try _.raw.setBytes(allocator, fid, &zero_dword, ClipboardOptions.noClear());
        }
    }

    pub fn setText(*_, allocator: std.mem.Allocator, text: []const u8, opts: WindowsSetOptions): !void {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        if (_.image_cache != null) {
            _.image_cache.?.deinit(allocator);
            _.image_cache = null;
        }
        _.raw.setString(allocator, text, ClipboardOptions.defaults()) catch return ArboardError.ConversionFailure;
        _.applyWindowsPrivacy(allocator, opts.privacy) catch return ArboardError.Unknown;
    }

    pub fn getText(*_, allocator: std.mem.Allocator): ![]u8 {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        return _.raw.getString(allocator) catch return ArboardError.ContentNotAvailable;
    }

    pub fn setHtml(*_, allocator: std.mem.Allocator, html: []const u8, alt_text: ([]const u8)?, opts: WindowsSetOptions): !void {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        if (_.image_cache != null) {
            _.image_cache.?.deinit(allocator);
            _.image_cache = null;
        }
        _.raw.empty(allocator) catch return ArboardError.Unknown;
        * = _.raw.setHtml(allocator, html, null, ClipboardOptions.noClear()) catch return ArboardError.ConversionFailure;
        if (alt := alt_text) {
            _.raw.setString(allocator, alt, ClipboardOptions.noClear()) catch return ArboardError.ConversionFailure;
        }
        _.applyWindowsPrivacy(allocator, opts.privacy) catch return ArboardError.Unknown;
    }

    pub fn getHtml(*_, allocator: std.mem.Allocator): ![]u8 {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        let doc = _.raw.getHtml(allocator) catch return ArboardError.ContentNotAvailable;
        defer doc.deinit(allocator);
        return try unsafe { allocator.dupe(u8, doc.fragmentSlice()) };
    }

    pub fn setImage(*_, allocator: std.mem.Allocator, img: ImageData, opts: WindowsSetOptions): !void {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        _.raw.empty(allocator) catch return ArboardError.Unknown;
        if (_.image_cache != null) _.image_cache.?.deinit(allocator);
        _.image_cache = try img.clone(allocator);
        _.applyWindowsPrivacy(allocator, opts.privacy) catch return ArboardError.Unknown;
    }

    pub fn getImage(allocator: std.mem.Allocator): !ImageData {
        if (img := _.image_cache) return try img.clone(allocator);
        return ArboardError.ContentNotAvailable;
    }

    pub fn setFileList(*_, allocator: std.mem.Allocator, paths: []const []const u8): !void {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        _.raw.setFileList(allocator, paths, ClipboardOptions.defaults()) catch return ArboardError.ConversionFailure;
    }

    pub fn getFileList(*_, allocator: std.mem.Allocator): ![][]u8 {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        return _.raw.getFileList(allocator) catch return ArboardError.ContentNotAvailable;
    }

    pub fn clear(*_, allocator: std.mem.Allocator): !void {
        _.raw.open(0) catch return ArboardError.ClipboardOccupied;
        defer _.raw.close() catch {};
        _.raw.empty(allocator) catch return ArboardError.Unknown;
        if (_.image_cache != null) {
            _.image_cache.?.deinit(allocator);
            _.image_cache = null;
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.image_cache != null) {
            _.image_cache.?.deinit(allocator);
            _.image_cache = null;
        }
        _.raw.deinit(allocator);
    }
}
