// AboutMetadata & Icon/NativeIcon (ported from crates.io/muda@0.22.2/src/{about_metadata.rs,icon.rs})
const std = @import("std");
import { MudaError } from "./error.cp";

pub enum NativeIcon: u8 {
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

pub struct MudaRgbaIcon {
    pub rgba: []u8,
    pub width: u32,
    pub height: u32,

    pub static fn fromRgba(allocator: std.mem.Allocator, rgba: []const u8, width: u32, height: u32): !MudaRgbaIcon {
        if ((rgba.len % 4) != 0) return MudaError.ByteCountNotDivisibleBy4;
        if (rgba.len / 4 != @as(usize, width) * @as(usize, height)) {
            return MudaError.DimensionsVsPixelCount;
        }
        return MudaRgbaIcon {
            rgba: try allocator.dupe(u8, rgba),
            width: width,
            height: height,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.rgba);
    }

    pub fn clone(allocator: std.mem.Allocator): !MudaRgbaIcon {
        return MudaRgbaIcon.fromRgba(allocator, _.rgba, _.width, _.height);
    }

    pub fn toBgra(allocator: std.mem.Allocator): ![]u8 {
        let out = try allocator.alloc(u8, _.rgba.len);
        let i: usize = 0;
        while (i < _.rgba.len) : (i += 4) {
            out[i + 0] = _.rgba[i + 2];
            out[i + 1] = _.rgba[i + 1];
            out[i + 2] = _.rgba[i + 0];
            out[i + 3] = _.rgba[i + 3];
        }
        return out;
    }
}

/// Application About dialog metadata (`muda::AboutMetadata`).
pub struct AboutMetadata {
    pub name: ([]u8)?,
    pub version: ([]u8)?,
    pub short_version: ([]u8)?,
    pub authors: std.ArrayList([]u8),
    pub comments: ([]u8)?,
    pub copyright: ([]u8)?,
    pub license: ([]u8)?,
    pub website: ([]u8)?,
    pub website_label: ([]u8)?,
    pub credits: ([]u8)?,
    pub icon: MudaRgbaIcon?,

    pub static fn init(): AboutMetadata {
        return AboutMetadata {
            name: null,
            version: null,
            short_version: null,
            authors: .empty,
            comments: null,
            copyright: null,
            license: null,
            website: null,
            website_label: null,
            credits: null,
            icon: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.name) allocator.free(s);
        if (s := _.version) allocator.free(s);
        if (s := _.short_version) allocator.free(s);
        for (a of _.authors.items) allocator.free(a);
        _.authors.deinit(allocator);
        if (s := _.comments) allocator.free(s);
        if (s := _.copyright) allocator.free(s);
        if (s := _.license) allocator.free(s);
        if (s := _.website) allocator.free(s);
        if (s := _.website_label) allocator.free(s);
        if (s := _.credits) allocator.free(s);
        if (_.icon != null) _.icon.?.deinit(allocator);
    }

    pub fn setName(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (old := _.name) allocator.free(old);
        _.name = try allocator.dupe(u8, value);
    }

    pub fn setVersion(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (old := _.version) allocator.free(old);
        _.version = try allocator.dupe(u8, value);
    }

    pub fn setShortVersion(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (old := _.short_version) allocator.free(old);
        _.short_version = try allocator.dupe(u8, value);
    }

    pub fn addAuthor(*_, allocator: std.mem.Allocator, author: []const u8): !void {
        try _.authors.append(allocator, try allocator.dupe(u8, author));
    }

    pub fn setCopyright(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (old := _.copyright) allocator.free(old);
        _.copyright = try allocator.dupe(u8, value);
    }

    pub fn setLicense(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (old := _.license) allocator.free(old);
        _.license = try allocator.dupe(u8, value);
    }

    pub fn setWebsite(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        if (old := _.website) allocator.free(old);
        _.website = try allocator.dupe(u8, value);
    }

    pub fn clone(allocator: std.mem.Allocator): !AboutMetadata {
        let out = AboutMetadata.init();
        errdefer out.deinit(allocator);
        if (s := _.name) out.name = try allocator.dupe(u8, s);
        if (s := _.version) out.version = try allocator.dupe(u8, s);
        if (s := _.short_version) out.short_version = try allocator.dupe(u8, s);
        for (a of _.authors.items) try out.authors.append(allocator, try allocator.dupe(u8, a));
        if (s := _.comments) out.comments = try allocator.dupe(u8, s);
        if (s := _.copyright) out.copyright = try allocator.dupe(u8, s);
        if (s := _.license) out.license = try allocator.dupe(u8, s);
        if (s := _.website) out.website = try allocator.dupe(u8, s);
        if (s := _.website_label) out.website_label = try allocator.dupe(u8, s);
        if (s := _.credits) out.credits = try allocator.dupe(u8, s);
        if (ic := _.icon) out.icon = try ic.clone(allocator);
        return out;
    }
}
