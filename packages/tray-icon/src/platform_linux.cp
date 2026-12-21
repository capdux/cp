// Linux GTK AppIndicator & KSNI (StatusNotifierItem D-Bus) backends
// Ported from crates.io/tray-icon@0.28.0/src/platform_impl/{gtk,ksni}/
const std = @import("std");
import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon, RgbaIcon } from "./icon.cp";
import {
    PhysicalPosition,
    Rect,
    MouseButton,
    MouseButtonState,
    TrayIconEvent,
    TrayIconEventChannel,
} from "./events.cp";

pub enum AppIndicatorStatus: u8 {
    Passive = 0,
    Active = 1,
    Attention = 2,
}

pub enum AppIndicatorCategory: u8 {
    ApplicationStatus = 0,
    Communications = 1,
    SystemServices = 2,
    Hardware = 3,
    Other = 4,
}

/// Linux GTK libappindicator / libayatana-appindicator backend.
pub struct GtkAppIndicatorBackend {
    pub id: TrayIconId,
    pub title: ([]u8)?,
    pub temp_dir: ([]u8)?,
    pub active_icon_path: ([]u8)?,
    pub status: AppIndicatorStatus,
    pub category: AppIndicatorCategory,
    pub has_menu: bool,
    pub icon_write_count: usize,

    pub static fn create(allocator: std.mem.Allocator, id: []const u8, temp_dir: ([]const u8)?): !GtkAppIndicatorBackend {
        let td: ([]u8)? = null;
        if (dir := temp_dir) {
            td = try unsafe { allocator.dupe(u8, dir) };
        }
        return GtkAppIndicatorBackend {
            id: try TrayIconId.init(allocator, id),
            title: null,
            temp_dir: td,
            active_icon_path: null,
            status: AppIndicatorStatus.Active,
            category: AppIndicatorCategory.ApplicationStatus,
            has_menu: false,
            icon_write_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
        if (t := _.title) {
            unsafe { allocator.free(t); }
            _.title = null;
        }
        if (d := _.temp_dir) {
            unsafe { allocator.free(d); }
            _.temp_dir = null;
        }
        if (p := _.active_icon_path) {
            unsafe { allocator.free(p); }
            _.active_icon_path = null;
        }
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: ([]const u8)?): !void {
        if (old := _.title) {
            unsafe { allocator.free(old); }
            _.title = null;
        }
        if (t := title) {
            _.title = try unsafe { allocator.dupe(u8, t) };
        }
    }

    pub fn setVisible(*_, visible: bool) {
        _.status = if (visible) AppIndicatorStatus.Active else AppIndicatorStatus.Passive;
    }

    pub fn isVisible(): bool {
        return _.status != AppIndicatorStatus.Passive;
    }

    /// Compute deterministic temp icon filename for AppIndicator (`<dir>/tray-icon-<id>-<hash>.png`).
    pub fn updateIcon(*_, allocator: std.mem.Allocator, icon: Icon?): !void {
        if (old := _.active_icon_path) {
            unsafe { allocator.free(old); }
            _.active_icon_path = null;
        }
        if (ic := icon) {
            const base_dir: []const u8 = _.temp_dir orelse "/tmp";
            if (rgba := ic.rgba_icon) {
                const h = rgba.contentHash();
                _.active_icon_path = try std.fmt.allocPrint(
                    allocator,
                    "{s}/tray-icon-{s}-{x}.png",
                    .{ base_dir, _.id.asStr(), h },
                );
                _.icon_write_count += 1;
            } else if (path := ic.path_or_name) {
                _.active_icon_path = try unsafe { allocator.dupe(u8, path) };
                _.icon_write_count += 1;
            }
        }
    }
}

/// D-Bus StatusNotifierItem pixmap (`(iiay)` — width, height, ARGB32 big-endian bytes).
pub struct KsniIconPixmap {
    pub width: i32,
    pub height: i32,
    pub argb32: []u8,

    pub static fn fromRgba(allocator: std.mem.Allocator, rgba: RgbaIcon): !KsniIconPixmap {
        const bytes = try rgba.toArgb32BigEndian(allocator);
        return KsniIconPixmap {
            width: @intCast(rgba.width),
            height: @intCast(rgba.height),
            argb32: bytes,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.argb32); }
    }
}

pub enum DbusMenuItemKind: u8 {
    Standard,
    Separator,
    Checkmark,
    Submenu,
}

/// Serializable `com.canonical.dbusmenu` menu item node.
pub struct DbusMenuItem {
    pub id: i32,
    pub kind: DbusMenuItemKind,
    pub label: []u8,
    pub enabled: bool,
    pub visible: bool,
    pub checked: bool,
    pub icon_argb: ([]u8)?,
    pub children: std.ArrayList(DbusMenuItem),

    pub static fn standard(allocator: std.mem.Allocator, id: i32, label: []const u8, enabled: bool): !DbusMenuItem {
        return DbusMenuItem {
            id: id,
            kind: DbusMenuItemKind.Standard,
            label: try unsafe { allocator.dupe(u8, label) },
            enabled: enabled,
            visible: true,
            checked: false,
            icon_argb: null,
            children: .empty,
        };
    }

    pub static fn separator(allocator: std.mem.Allocator, id: i32): !DbusMenuItem {
        return DbusMenuItem {
            id: id,
            kind: DbusMenuItemKind.Separator,
            label: try unsafe { allocator.dupe(u8, "") },
            enabled: true,
            visible: true,
            checked: false,
            icon_argb: null,
            children: .empty,
        };
    }

    pub static fn checkmark(allocator: std.mem.Allocator, id: i32, label: []const u8, enabled: bool, checked: bool): !DbusMenuItem {
        return DbusMenuItem {
            id: id,
            kind: DbusMenuItemKind.Checkmark,
            label: try unsafe { allocator.dupe(u8, label) },
            enabled: enabled,
            visible: true,
            checked: checked,
            icon_argb: null,
            children: .empty,
        };
    }

    pub fn addChild(*_, allocator: std.mem.Allocator, child: DbusMenuItem): !void {
        _.kind = DbusMenuItemKind.Submenu;
        try _.children.append(allocator, child);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
        if (ic := _.icon_argb) {
            unsafe { allocator.free(ic); }
            _.icon_argb = null;
        }
        for (*ch of _.children.items) {
            ch.deinit(allocator);
        }
        _.children.deinit(allocator);
    }

    pub fn totalNodeCount(): usize {
        let total: usize = 1;
        for (ch of _.children.items) {
            total += ch.totalNodeCount();
        }
        return total;
    }
}

/// Linux KSNI (`org.kde.StatusNotifierItem`) D-Bus tray service backend.
pub struct KsniTrayBackend {
    pub id: TrayIconId,
    pub title: ([]u8)?,
    pub tooltip: ([]u8)?,
    pub pixmap: KsniIconPixmap?,
    pub menu_root: std.ArrayList(DbusMenuItem),
    pub is_visible: bool,
    pub revision: u32,
    pub activate_count: usize,
    pub secondary_activate_count: usize,

    pub static fn create(allocator: std.mem.Allocator, id: []const u8): !KsniTrayBackend {
        return KsniTrayBackend {
            id: try TrayIconId.init(allocator, id),
            title: null,
            tooltip: null,
            pixmap: null,
            menu_root: .empty,
            is_visible: true,
            revision: 1,
            activate_count: 0,
            secondary_activate_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
        if (t := _.title) {
            unsafe { allocator.free(t); }
            _.title = null;
        }
        if (tip := _.tooltip) {
            unsafe { allocator.free(tip); }
            _.tooltip = null;
        }
        if (_.pixmap != null) {
            _.pixmap.?.deinit(allocator);
            _.pixmap = null;
        }
        for (*item of _.menu_root.items) {
            item.deinit(allocator);
        }
        _.menu_root.deinit(allocator);
    }

    pub fn setIcon(*_, allocator: std.mem.Allocator, icon: Icon?): !void {
        if (_.pixmap != null) {
            _.pixmap.?.deinit(allocator);
            _.pixmap = null;
        }
        if (ic := icon) {
            if (rgba := ic.rgba_icon) {
                _.pixmap = try KsniIconPixmap.fromRgba(allocator, rgba);
            }
        }
        _.revision += 1;
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: ([]const u8)?): !void {
        if (old := _.title) {
            unsafe { allocator.free(old); }
            _.title = null;
        }
        if (t := title) {
            _.title = try unsafe { allocator.dupe(u8, t) };
        }
        _.revision += 1;
    }

    pub fn setTooltip(*_, allocator: std.mem.Allocator, tooltip: ([]const u8)?): !void {
        if (old := _.tooltip) {
            unsafe { allocator.free(old); }
            _.tooltip = null;
        }
        if (tip := tooltip) {
            _.tooltip = try unsafe { allocator.dupe(u8, tip) };
        }
        _.revision += 1;
    }

    pub fn setVisible(*_, visible: bool) {
        _.is_visible = visible;
        _.revision += 1;
    }

    pub fn appendMenuItem(*_, allocator: std.mem.Allocator, item: DbusMenuItem): !void {
        try _.menu_root.append(allocator, item);
        _.revision += 1;
    }

    /// Handle D-Bus `Activate(x, y)` method call (primary left click).
    pub fn onActivate(
        *_,
        allocator: std.mem.Allocator,
        x: i32,
        y: i32,
        channel: *TrayIconEventChannel,
    ): !void {
        _.activate_count += 1;
        const pos = PhysicalPosition.init(@floatFromInt(x), @floatFromInt(y));
        const rect = Rect.init(@floatFromInt(x), @floatFromInt(y), 24, 24);
        const ev = try TrayIconEvent.click(allocator, _.id.asStr(), pos, rect, MouseButton.Left, MouseButtonState.Up);
        try channel.send(allocator, ev);
    }

    /// Handle D-Bus `SecondaryActivate(x, y)` method call (middle click).
    pub fn onSecondaryActivate(
        *_,
        allocator: std.mem.Allocator,
        x: i32,
        y: i32,
        channel: *TrayIconEventChannel,
    ): !void {
        _.secondary_activate_count += 1;
        const pos = PhysicalPosition.init(@floatFromInt(x), @floatFromInt(y));
        const rect = Rect.init(@floatFromInt(x), @floatFromInt(y), 24, 24);
        const ev = try TrayIconEvent.click(allocator, _.id.asStr(), pos, rect, MouseButton.Middle, MouseButtonState.Up);
        try channel.send(allocator, ev);
    }
}
