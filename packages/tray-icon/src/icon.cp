// RGBA Icon validation, native icon kinds, and platform pixel encoders (BMP/ICO/ARGB32/PNG)
// Ported from crates.io/tray-icon@0.28.0/src/icon.rs
const std = @import("std");
import { TrayIconError } from "./error.cp";

pub const PIXEL_SIZE: usize = 4;

pub struct Pixel {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,

    pub static fn rgba(r: u8, g: u8, b: u8, a: u8): Pixel {
        return Pixel { r: r, g: g, b: b, a: a };
    }

    pub fn toBgra(): [4]u8 {
        return .{ _.b, _.g, _.r, _.a };
    }

    pub fn toArgb(): [4]u8 {
        return .{ _.a, _.r, _.g, _.b };
    }

    pub fn premultiply(): Pixel {
        const alpha: u16 = @as(u16, _.a);
        return Pixel {
            r: @truncate((@as(u16, _.r) * alpha) / 255),
            g: @truncate((@as(u16, _.g) * alpha) / 255),
            b: @truncate((@as(u16, _.b) * alpha) / 255),
            a: _.a,
        };
    }

    pub fn luma(): u8 {
        const y: u32 = (@as(u32, _.r) * 77 + @as(u32, _.g) * 150 + @as(u32, _.b) * 29) >> 8;
        return @truncate(y);
    }
}

pub enum NativeIconKind: u8 {
    Add,
    Advanced,
    Bluetooth,
    Bookmarks,
    Caution,
    ColorPanel,
    ColumnView,
    Computer,
    EnterFullScreen,
    Everyone,
    ExitFullScreen,
    FlowView,
    Folder,
    FolderBurnable,
    FolderSmart,
    FollowLinkFreestanding,
    FontPanel,
    GoLeft,
    GoRight,
    Home,
    IChatTheater,
    IconView,
    Info,
    InvalidDataFreestanding,
    LeftFacingTriangle,
    ListView,
    LockLocked,
    LockUnlocked,
    MenuMixedState,
    MenuOnState,
    MobileMe,
    MultipleDocuments,
    Network,
    Path,
    PreferencesGeneral,
    QuickLook,
    RefreshFreestanding,
    Refresh,
    Remove,
    RevealFreestanding,
    RightFacingTriangle,
    Share,
    Slideshow,
    SmartBadge,
    StatusAvailable,
    StatusNone,
    StatusPartiallyAvailable,
    StatusUnavailable,
    StopProgressFreestanding,
    StopProgress,
    TrashEmpty,
    TrashFull,
    User,
    UserAccounts,
    UserGroup,
    UserGuest,
}

pub fn nativeIconName(kind: NativeIconKind): []const u8 {
    return switch (kind) {
        .Add => "NSImageNameAddTemplate",
        .Advanced => "NSImageNameAdvanced",
        .Bluetooth => "NSImageNameBluetoothTemplate",
        .Bookmarks => "NSImageNameBookmarksTemplate",
        .Caution => "NSImageNameCaution",
        .ColorPanel => "NSImageNameColorPanel",
        .ColumnView => "NSImageNameColumnViewTemplate",
        .Computer => "NSImageNameComputer",
        .EnterFullScreen => "NSImageNameEnterFullScreenTemplate",
        .Everyone => "NSImageNameEveryone",
        .ExitFullScreen => "NSImageNameExitFullScreenTemplate",
        .FlowView => "NSImageNameFlowViewTemplate",
        .Folder => "NSImageNameFolder",
        .FolderBurnable => "NSImageNameFolderBurnable",
        .FolderSmart => "NSImageNameFolderSmart",
        .FollowLinkFreestanding => "NSImageNameFollowLinkFreestandingTemplate",
        .FontPanel => "NSImageNameFontPanel",
        .GoLeft => "NSImageNameGoLeftTemplate",
        .GoRight => "NSImageNameGoRightTemplate",
        .Home => "NSImageNameHomeTemplate",
        .IChatTheater => "NSImageNameIChatTheaterTemplate",
        .IconView => "NSImageNameIconViewTemplate",
        .Info => "NSImageNameInfo",
        .InvalidDataFreestanding => "NSImageNameInvalidDataFreestandingTemplate",
        .LeftFacingTriangle => "NSImageNameLeftFacingTriangleTemplate",
        .ListView => "NSImageNameListViewTemplate",
        .LockLocked => "NSImageNameLockLockedTemplate",
        .LockUnlocked => "NSImageNameLockUnlockedTemplate",
        .MenuMixedState => "NSImageNameMenuMixedStateTemplate",
        .MenuOnState => "NSImageNameMenuOnStateTemplate",
        .MobileMe => "NSImageNameMobileMe",
        .MultipleDocuments => "NSImageNameMultipleDocuments",
        .Network => "NSImageNameNetwork",
        .Path => "NSImageNamePathTemplate",
        .PreferencesGeneral => "NSImageNamePreferencesGeneral",
        .QuickLook => "NSImageNameQuickLookTemplate",
        .RefreshFreestanding => "NSImageNameRefreshFreestandingTemplate",
        .Refresh => "NSImageNameRefreshTemplate",
        .Remove => "NSImageNameRemoveTemplate",
        .RevealFreestanding => "NSImageNameRevealFreestandingTemplate",
        .RightFacingTriangle => "NSImageNameRightFacingTriangleTemplate",
        .Share => "NSImageNameShareTemplate",
        .Slideshow => "NSImageNameSlideshowTemplate",
        .SmartBadge => "NSImageNameSmartBadgeTemplate",
        .StatusAvailable => "NSImageNameStatusAvailable",
        .StatusNone => "NSImageNameStatusNone",
        .StatusPartiallyAvailable => "NSImageNameStatusPartiallyAvailable",
        .StatusUnavailable => "NSImageNameStatusUnavailable",
        .StopProgressFreestanding => "NSImageNameStopProgressFreestandingTemplate",
        .StopProgress => "NSImageNameStopProgressTemplate",
        .TrashEmpty => "NSImageNameTrashEmpty",
        .TrashFull => "NSImageNameTrashFull",
        .User => "NSImageNameUser",
        .UserAccounts => "NSImageNameUserAccounts",
        .UserGroup => "NSImageNameUserGroup",
        .UserGuest => "NSImageNameUserGuest",
    };
}

/// Validated 32bpp RGBA8888 pixel buffer (`tray_icon::icon::RgbaIcon`).
pub struct RgbaIcon {
    pub rgba: []u8,
    pub width: u32,
    pub height: u32,

    pub static fn fromRgba(allocator: std.mem.Allocator, rgba: []const u8, width: u32, height: u32): !RgbaIcon {
        if ((rgba.len % PIXEL_SIZE) != 0) {
            return TrayIconError.ByteCountNotDivisibleBy4;
        }
        const pixel_count = rgba.len / PIXEL_SIZE;
        const expected: usize = @as(usize, width) * @as(usize, height);
        if (pixel_count != expected) {
            return TrayIconError.DimensionsVsPixelCount;
        }
        const dup = try unsafe { allocator.dupe(u8, rgba) };
        return RgbaIcon {
            rgba: dup,
            width: width,
            height: height,
        };
    }

    pub static fn solid(allocator: std.mem.Allocator, width: u32, height: u32, px: Pixel): !RgbaIcon {
        const total: usize = @as(usize, width) * @as(usize, height) * PIXEL_SIZE;
        let buf = try unsafe { allocator.alloc(u8, total) };
        let i: usize = 0;
        while (i < total) : (i += 4) {
            buf[i + 0] = px.r;
            buf[i + 1] = px.g;
            buf[i + 2] = px.b;
            buf[i + 3] = px.a;
        }
        return RgbaIcon {
            rgba: buf,
            width: width,
            height: height,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rgba); }
    }

    pub fn clone(allocator: std.mem.Allocator): !RgbaIcon {
        return RgbaIcon.fromRgba(allocator, _.rgba, _.width, _.height);
    }

    pub fn pixelCount(): usize {
        return @as(usize, _.width) * @as(usize, _.height);
    }

    pub fn pixelAt(x: u32, y: u32): Pixel? {
        if (x >= _.width or y >= _.height) return null;
        const off: usize = (@as(usize, y) * @as(usize, _.width) + @as(usize, x)) * 4;
        return Pixel {
            r: _.rgba[off + 0],
            g: _.rgba[off + 1],
            b: _.rgba[off + 2],
            a: _.rgba[off + 3],
        };
    }

    /// Convert RGBA8888 to Windows BGRA8888 (bottom-up or top-down DIB).
    pub fn toBgra(allocator: std.mem.Allocator, flip_vertical: bool): ![]u8 {
        let out = try unsafe { allocator.alloc(u8, _.rgba.len) };
        let y: u32 = 0;
        while (y < _.height) : (y += 1) {
            const dst_y = if (flip_vertical) (_.height - 1 - y) else y;
            let x: u32 = 0;
            while (x < _.width) : (x += 1) {
                const src_off: usize = (@as(usize, y) * @as(usize, _.width) + @as(usize, x)) * 4;
                const dst_off: usize = (@as(usize, dst_y) * @as(usize, _.width) + @as(usize, x)) * 4;
                out[dst_off + 0] = _.rgba[src_off + 2];
                out[dst_off + 1] = _.rgba[src_off + 1];
                out[dst_off + 2] = _.rgba[src_off + 0];
                out[dst_off + 3] = _.rgba[src_off + 3];
            }
        }
        return out;
    }

    /// Convert RGBA8888 to ARGB32 network-byte-order buffer (required by Linux KSNI D-Bus).
    pub fn toArgb32BigEndian(allocator: std.mem.Allocator): ![]u8 {
        let out = try unsafe { allocator.alloc(u8, _.rgba.len) };
        let i: usize = 0;
        while (i < _.rgba.len) : (i += 4) {
            out[i + 0] = _.rgba[i + 3];
            out[i + 1] = _.rgba[i + 0];
            out[i + 2] = _.rgba[i + 1];
            out[i + 3] = _.rgba[i + 2];
        }
        return out;
    }

    /// Generate 1bpp monochrome AND mask for Windows CreateIconIndirect.
    pub fn buildWin32AndMask(allocator: std.mem.Allocator): ![]u8 {
        const row_bytes: usize = ((@as(usize, _.width) + 31) / 32) * 4;
        let mask = try unsafe { allocator.alloc(u8, row_bytes * @as(usize, _.height)) };
        @memset(mask, 0);
        let y: u32 = 0;
        while (y < _.height) : (y += 1) {
            let x: u32 = 0;
            while (x < _.width) : (x += 1) {
                const off: usize = (@as(usize, y) * @as(usize, _.width) + @as(usize, x)) * 4;
                const alpha = _.rgba[off + 3];
                if (alpha == 0) {
                    const byte_idx: usize = @as(usize, y) * row_bytes + @as(usize, x / 8);
                    const shift: u3 = @truncate(7 - (x % 8));
                    mask[byte_idx] |= (@as(u8, 1) << shift);
                }
            }
        }
        return mask;
    }

    /// Nearest-neighbor resize helper for high-DPI tray icon scaling.
    pub fn resizeNearest(allocator: std.mem.Allocator, new_w: u32, new_h: u32): !RgbaIcon {
        if (new_w == 0 or new_h == 0 or _.width == 0 or _.height == 0) {
            return TrayIconError.InvalidIcon;
        }
        let out = try unsafe { allocator.alloc(u8, @as(usize, new_w) * @as(usize, new_h) * 4) };
        let y: u32 = 0;
        while (y < new_h) : (y += 1) {
            const sy: u32 = (y * _.height) / new_h;
            let x: u32 = 0;
            while (x < new_w) : (x += 1) {
                const sx: u32 = (x * _.width) / new_w;
                const src_off: usize = (@as(usize, sy) * @as(usize, _.width) + @as(usize, sx)) * 4;
                const dst_off: usize = (@as(usize, y) * @as(usize, new_w) + @as(usize, x)) * 4;
                out[dst_off + 0] = _.rgba[src_off + 0];
                out[dst_off + 1] = _.rgba[src_off + 1];
                out[dst_off + 2] = _.rgba[src_off + 2];
                out[dst_off + 3] = _.rgba[src_off + 3];
            }
        }
        return RgbaIcon { rgba: out, width: new_w, height: new_h };
    }

    /// Deterministic FNV-1a content fingerprint used for Linux temp icon filename caching.
    pub fn contentHash(): u64 {
        let h: u64 = 14695981039346656037;
        h ^= @as(u64, _.width);
        h = h *% 1099511628211;
        h ^= @as(u64, _.height);
        h = h *% 1099511628211;
        for (b of _.rgba) {
            h ^= @as(u64, b);
            h = h *% 1099511628211;
        }
        return h;
    }

    /// Encode RGBA8888 into a standard Windows .ICO container (ICONDIR + ICONDIRENTRY + DIB).
    pub fn encodeIco(allocator: std.mem.Allocator): ![]u8 {
        if (_.width == 0 or _.height == 0 or _.width > 256 or _.height > 256) {
            return TrayIconError.InvalidIcon;
        }
        const bgra = try _.toBgra(allocator, true);
        defer { unsafe { allocator.free(bgra); } }
        const mask = try _.buildWin32AndMask(allocator);
        defer { unsafe { allocator.free(mask); } }

        const bmp_hdr_size: u32 = 40;
        const image_size: u32 = bmp_hdr_size + @as(u32, @truncate(bgra.len)) + @as(u32, @truncate(mask.len));
        const total_size: usize = 6 + 16 + @as(usize, image_size);
        let out = try unsafe { allocator.alloc(u8, total_size) };
        @memset(out, 0);

        // ICONDIR (6 bytes)
        std.mem.writeInt(u16, out[0..2], 0, .little);
        std.mem.writeInt(u16, out[2..4], 1, .little);
        std.mem.writeInt(u16, out[4..6], 1, .little);

        // ICONDIRENTRY (16 bytes)
        out[6] = if (_.width == 256) 0 else @truncate(_.width);
        out[7] = if (_.height == 256) 0 else @truncate(_.height);
        out[8] = 0;
        out[9] = 0;
        std.mem.writeInt(u16, out[10..12], 1, .little);
        std.mem.writeInt(u16, out[12..14], 32, .little);
        std.mem.writeInt(u32, out[14..18], image_size, .little);
        std.mem.writeInt(u32, out[18..22], 22, .little);

        // BITMAPINFOHEADER (40 bytes)
        std.mem.writeInt(u32, out[22..26], bmp_hdr_size, .little);
        std.mem.writeInt(i32, out[26..30], @intCast(_.width), .little);
        std.mem.writeInt(i32, out[30..34], @intCast(_.height * 2), .little);
        std.mem.writeInt(u16, out[34..36], 1, .little);
        std.mem.writeInt(u16, out[36..38], 32, .little);
        std.mem.writeInt(u32, out[38..42], 0, .little);
        std.mem.writeInt(u32, out[42..46], @truncate(bgra.len + mask.len), .little);

        @memcpy(out[62..62 + bgra.len], bgra);
        @memcpy(out[62 + bgra.len..62 + bgra.len + mask.len], mask);
        return out;
    }
}

pub enum IconStorageKind: u8 {
    Rgba,
    FilePath,
    ResourceId,
    ResourceName,
    Native,
}

/// Cross-platform Icon handle (`tray_icon::Icon`).
pub struct Icon {
    pub kind: IconStorageKind,
    pub rgba_icon: RgbaIcon?,
    pub path_or_name: ([]u8)?,
    pub resource_id: u16,
    pub native_kind: NativeIconKind,
    pub desired_size: u32,

    pub static fn fromRgba(allocator: std.mem.Allocator, rgba: []const u8, width: u32, height: u32): !Icon {
        const inner = try RgbaIcon.fromRgba(allocator, rgba, width, height);
        return Icon {
            kind: IconStorageKind.Rgba,
            rgba_icon: inner,
            path_or_name: null,
            resource_id: 0,
            native_kind: NativeIconKind.Info,
            desired_size: width,
        };
    }

    pub static fn fromPath(allocator: std.mem.Allocator, path: []const u8, size: u32): !Icon {
        if (path.len == 0) return TrayIconError.IconNotFound;
        const dup = try unsafe { allocator.dupe(u8, path) };
        return Icon {
            kind: IconStorageKind.FilePath,
            rgba_icon: null,
            path_or_name: dup,
            resource_id: 0,
            native_kind: NativeIconKind.Info,
            desired_size: size,
        };
    }

    pub static fn fromResource(resource_id: u16, size: u32): Icon {
        return Icon {
            kind: IconStorageKind.ResourceId,
            rgba_icon: null,
            path_or_name: null,
            resource_id: resource_id,
            native_kind: NativeIconKind.Info,
            desired_size: size,
        };
    }

    pub static fn fromResourceName(allocator: std.mem.Allocator, name: []const u8, size: u32): !Icon {
        if (name.len == 0) return TrayIconError.IconNotFound;
        const dup = try unsafe { allocator.dupe(u8, name) };
        return Icon {
            kind: IconStorageKind.ResourceName,
            rgba_icon: null,
            path_or_name: dup,
            resource_id: 0,
            native_kind: NativeIconKind.Info,
            desired_size: size,
        };
    }

    pub static fn fromNative(native: NativeIconKind): Icon {
        return Icon {
            kind: IconStorageKind.Native,
            rgba_icon: null,
            path_or_name: null,
            resource_id: 0,
            native_kind: native,
            desired_size: 16,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.rgba_icon != null) {
            _.rgba_icon.?.deinit(allocator);
            _.rgba_icon = null;
        }
        if (p := _.path_or_name) {
            unsafe { allocator.free(p); }
            _.path_or_name = null;
        }
    }

    pub fn clone(allocator: std.mem.Allocator): !Icon {
        let cloned_rgba: RgbaIcon? = null;
        if (ri := _.rgba_icon) {
            cloned_rgba = try ri.clone(allocator);
        }
        errdefer {
            if (cloned_rgba != null) {
                cloned_rgba.?.deinit(allocator);
            }
        }
        let cloned_path: ([]u8)? = null;
        if (p := _.path_or_name) {
            cloned_path = try unsafe { allocator.dupe(u8, p) };
        }
        return Icon {
            kind: _.kind,
            rgba_icon: cloned_rgba,
            path_or_name: cloned_path,
            resource_id: _.resource_id,
            native_kind: _.native_kind,
            desired_size: _.desired_size,
        };
    }
}
