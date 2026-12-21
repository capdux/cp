// Unified cross-platform TrayIcon, TrayIconBuilder, TrayIconAttributes, and TrayMenu
// Ported from crates.io/tray-icon@0.28.0/src/lib.rs
const std = @import("std");
import { TrayIconError, Counter, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import { Rect, PhysicalPosition, MouseButton, MouseButtonState, TrayIconEventChannel } from "./events.cp";
import { Win32TrayBackend } from "./platform_windows.cp";
import { MacOsStatusItem } from "./platform_macos.cp";
import { GtkAppIndicatorBackend, KsniTrayBackend, DbusMenuItem } from "./platform_linux.cp";

pub enum TrayPlatform: u8 {
    Windows,
    MacOs,
    LinuxGtk,
    LinuxKsni,
}

pub struct TrayMenuEntry {
    pub id: []u8,
    pub label: []u8,
    pub enabled: bool,
    pub is_separator: bool,
    pub is_check: bool,
    pub checked: bool,

    pub static fn item(allocator: std.mem.Allocator, id: []const u8, label: []const u8, enabled: bool): !TrayMenuEntry {
        return TrayMenuEntry {
            id: try unsafe { allocator.dupe(u8, id) },
            label: try unsafe { allocator.dupe(u8, label) },
            enabled: enabled,
            is_separator: false,
            is_check: false,
            checked: false,
        };
    }

    pub static fn separator(allocator: std.mem.Allocator, id: []const u8): !TrayMenuEntry {
        return TrayMenuEntry {
            id: try unsafe { allocator.dupe(u8, id) },
            label: try unsafe { allocator.dupe(u8, "") },
            enabled: true,
            is_separator: true,
            is_check: false,
            checked: false,
        };
    }

    pub static fn checkItem(allocator: std.mem.Allocator, id: []const u8, label: []const u8, enabled: bool, checked: bool): !TrayMenuEntry {
        return TrayMenuEntry {
            id: try unsafe { allocator.dupe(u8, id) },
            label: try unsafe { allocator.dupe(u8, label) },
            enabled: enabled,
            is_separator: false,
            is_check: true,
            checked: checked,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.id); }
        unsafe { allocator.free(_.label); }
    }

    pub fn clone(allocator: std.mem.Allocator): !TrayMenuEntry {
        return TrayMenuEntry {
            id: try unsafe { allocator.dupe(u8, _.id) },
            label: try unsafe { allocator.dupe(u8, _.label) },
            enabled: _.enabled,
            is_separator: _.is_separator,
            is_check: _.is_check,
            checked: _.checked,
        };
    }
}

pub struct TrayMenu {
    pub entries: std.ArrayList(TrayMenuEntry),

    pub static fn init(): TrayMenu {
        return TrayMenu { entries: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.deinit(allocator);
        }
        _.entries.deinit(allocator);
    }

    pub fn append(*_, allocator: std.mem.Allocator, entry: TrayMenuEntry): !void {
        try _.entries.append(allocator, entry);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn clone(allocator: std.mem.Allocator): !TrayMenu {
        let out = TrayMenu.init();
        errdefer out.deinit(allocator);
        for (e of _.entries.items) {
            try out.append(allocator, try e.clone(allocator));
        }
        return out;
    }
}

pub struct TrayIconAttributes {
    pub tooltip: ([]u8)?,
    pub icon: Icon?,
    pub title: ([]u8)?,
    pub menu: TrayMenu?,
    pub temp_dir_path: ([]u8)?,
    pub icon_is_template: bool,
    pub menu_on_left_click: bool,

    pub static fn init(): TrayIconAttributes {
        return TrayIconAttributes {
            tooltip: null,
            icon: null,
            title: null,
            menu: null,
            temp_dir_path: null,
            icon_is_template: false,
            menu_on_left_click: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (t := _.tooltip) {
            unsafe { allocator.free(t); }
            _.tooltip = null;
        }
        if (_.icon != null) {
            _.icon.?.deinit(allocator);
            _.icon = null;
        }
        if (t := _.title) {
            unsafe { allocator.free(t); }
            _.title = null;
        }
        if (_.menu != null) {
            _.menu.?.deinit(allocator);
            _.menu = null;
        }
        if (d := _.temp_dir_path) {
            unsafe { allocator.free(d); }
            _.temp_dir_path = null;
        }
    }
}

pub struct TrayIcon {
    pub id: TrayIconId,
    pub platform: TrayPlatform,
    pub win32: Win32TrayBackend?,
    pub macos: MacOsStatusItem?,
    pub linux_gtk: GtkAppIndicatorBackend?,
    pub linux_ksni: KsniTrayBackend?,
    pub menu: TrayMenu?,
    pub is_visible: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.id.deinit(allocator);
        if (_.win32 != null) {
            _.win32.?.deinit(allocator);
            _.win32 = null;
        }
        if (_.macos != null) {
            _.macos.?.deinit(allocator);
            _.macos = null;
        }
        if (_.linux_gtk != null) {
            _.linux_gtk.?.deinit(allocator);
            _.linux_gtk = null;
        }
        if (_.linux_ksni != null) {
            _.linux_ksni.?.deinit(allocator);
            _.linux_ksni = null;
        }
        if (_.menu != null) {
            _.menu.?.deinit(allocator);
            _.menu = null;
        }
    }

    pub fn idStr(): []const u8 {
        return _.id.asStr();
    }

    pub fn setIcon(*_, allocator: std.mem.Allocator, icon: Icon?): !void {
        switch (_.platform) {
            .Windows => try _.win32.?.setIcon(allocator, icon),
            .MacOs => try _.macos.?.setIcon(allocator, icon),
            .LinuxGtk => try _.linux_gtk.?.updateIcon(allocator, icon),
            .LinuxKsni => try _.linux_ksni.?.setIcon(allocator, icon),
        }
    }

    pub fn setTooltip(*_, allocator: std.mem.Allocator, tooltip: ([]const u8)?): !void {
        switch (_.platform) {
            .Windows => try _.win32.?.setTooltip(allocator, tooltip),
            .MacOs => try _.macos.?.setTooltip(allocator, tooltip),
            .LinuxGtk => {},
            .LinuxKsni => try _.linux_ksni.?.setTooltip(allocator, tooltip),
        }
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: ([]const u8)?): !void {
        switch (_.platform) {
            .Windows => {},
            .MacOs => try _.macos.?.setTitle(allocator, title),
            .LinuxGtk => try _.linux_gtk.?.setTitle(allocator, title),
            .LinuxKsni => try _.linux_ksni.?.setTitle(allocator, title),
        }
    }

    pub fn setMenu(*_, allocator: std.mem.Allocator, menu: TrayMenu?): !void {
        if (_.menu != null) {
            _.menu.?.deinit(allocator);
            _.menu = null;
        }
        if (m := menu) {
            _.menu = try m.clone(allocator);
            if (_.platform == TrayPlatform.MacOs) {
                _.macos.?.setHasMenu(true);
            } else if (_.platform == TrayPlatform.LinuxGtk) {
                _.linux_gtk.?.has_menu = true;
            } else if (_.platform == TrayPlatform.LinuxKsni) {
                let idx: i32 = 1;
                for (entry of m.entries.items) {
                    const ditem = if (entry.is_separator)
                        try DbusMenuItem.separator(allocator, idx)
                    else if (entry.is_check)
                        try DbusMenuItem.checkmark(allocator, idx, entry.label, entry.enabled, entry.checked)
                    else
                        try DbusMenuItem.standard(allocator, idx, entry.label, entry.enabled);
                    try _.linux_ksni.?.appendMenuItem(allocator, ditem);
                    idx += 1;
                }
            }
        } else {
            if (_.platform == TrayPlatform.MacOs) {
                _.macos.?.setHasMenu(false);
            } else if (_.platform == TrayPlatform.LinuxGtk) {
                _.linux_gtk.?.has_menu = false;
            }
        }
    }

    pub fn setVisible(*_, visible: bool) {
        _.is_visible = visible;
        switch (_.platform) {
            .Windows => _.win32.?.setVisible(visible),
            .MacOs => _.macos.?.setVisible(visible),
            .LinuxGtk => _.linux_gtk.?.setVisible(visible),
            .LinuxKsni => _.linux_ksni.?.setVisible(visible),
        }
    }

    pub fn setIconAsTemplate(*_, is_template: bool) {
        if (_.platform == TrayPlatform.MacOs) {
            _.macos.?.setIconAsTemplate(is_template);
        }
    }

    pub fn setShowMenuOnLeftClick(*_, enable: bool) {
        if (_.platform == TrayPlatform.Windows) {
            _.win32.?.setShowMenuOnLeftClick(enable);
        } else if (_.platform == TrayPlatform.MacOs) {
            _.macos.?.setShowMenuOnLeftClick(enable);
        }
    }

    pub fn rect(): Rect? {
        return switch (_.platform) {
            .Windows => _.win32.?.getRect(),
            .MacOs => _.macos.?.getRect(),
            .LinuxGtk => null,
            .LinuxKsni => null,
        };
    }
}

let g_tray_counter = Counter.init(1);

pub struct TrayIconBuilder {
    pub id: TrayIconId?,
    pub attrs: TrayIconAttributes,
    pub platform: TrayPlatform,

    pub static fn init(platform: TrayPlatform): TrayIconBuilder {
        return TrayIconBuilder {
            id: null,
            attrs: TrayIconAttributes.init(),
            platform: platform,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id != null) {
            _.id.?.deinit(allocator);
            _.id = null;
        }
        _.attrs.deinit(allocator);
    }

    pub fn withId(*_, allocator: std.mem.Allocator, id: []const u8): !void {
        if (_.id != null) {
            _.id.?.deinit(allocator);
        }
        _.id = try TrayIconId.init(allocator, id);
    }

    pub fn withTooltip(*_, allocator: std.mem.Allocator, tooltip: []const u8): !void {
        if (old := _.attrs.tooltip) {
            unsafe { allocator.free(old); }
        }
        _.attrs.tooltip = try unsafe { allocator.dupe(u8, tooltip) };
    }

    pub fn withTitle(*_, allocator: std.mem.Allocator, title: []const u8): !void {
        if (old := _.attrs.title) {
            unsafe { allocator.free(old); }
        }
        _.attrs.title = try unsafe { allocator.dupe(u8, title) };
    }

    pub fn withIcon(*_, allocator: std.mem.Allocator, icon: Icon): !void {
        if (_.attrs.icon != null) {
            _.attrs.icon.?.deinit(allocator);
        }
        _.attrs.icon = try icon.clone(allocator);
    }

    pub fn withMenu(*_, allocator: std.mem.Allocator, menu: TrayMenu): !void {
        if (_.attrs.menu != null) {
            _.attrs.menu.?.deinit(allocator);
        }
        _.attrs.menu = try menu.clone(allocator);
    }

    pub fn withTempDirPath(*_, allocator: std.mem.Allocator, dir: []const u8): !void {
        if (old := _.attrs.temp_dir_path) {
            unsafe { allocator.free(old); }
        }
        _.attrs.temp_dir_path = try unsafe { allocator.dupe(u8, dir) };
    }

    pub fn withIconAsTemplate(*_, is_template: bool) {
        _.attrs.icon_is_template = is_template;
    }

    pub fn withMenuOnLeftClick(*_, enable: bool) {
        _.attrs.menu_on_left_click = enable;
    }

    pub fn build(*_, allocator: std.mem.Allocator): !TrayIcon {
        let final_id = try TrayIconId.fromCounter(allocator, &g_tray_counter);
        if (id_val := _.id) {
            final_id.deinit(allocator);
            final_id = try id_val.clone(allocator);
        }

        let tray = TrayIcon {
            id: final_id,
            platform: _.platform,
            win32: null,
            macos: null,
            linux_gtk: null,
            linux_ksni: null,
            menu: null,
            is_visible: true,
        };
        errdefer tray.deinit(allocator);

        switch (_.platform) {
            .Windows => {
                const uid = g_tray_counter.next();
                tray.win32 = try Win32TrayBackend.create(allocator, tray.id.asStr(), uid, 0x5000 + uid, _.attrs.menu_on_left_click);
            },
            .MacOs => {
                tray.macos = try MacOsStatusItem.create(allocator, tray.id.asStr(), _.attrs.menu_on_left_click);
                tray.macos.?.setIconAsTemplate(_.attrs.icon_is_template);
            },
            .LinuxGtk => {
                tray.linux_gtk = try GtkAppIndicatorBackend.create(allocator, tray.id.asStr(), _.attrs.temp_dir_path);
            },
            .LinuxKsni => {
                tray.linux_ksni = try KsniTrayBackend.create(allocator, tray.id.asStr());
            },
        }

        if (_.attrs.icon != null) {
            try tray.setIcon(allocator, _.attrs.icon);
        }
        if (tip := _.attrs.tooltip) {
            try tray.setTooltip(allocator, tip);
        }
        if (title := _.attrs.title) {
            try tray.setTitle(allocator, title);
        }
        if (_.attrs.menu != null) {
            try tray.setMenu(allocator, _.attrs.menu);
        }

        return tray;
    }
}
