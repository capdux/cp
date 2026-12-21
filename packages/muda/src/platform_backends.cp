// Platform menu backends: Windows (HMENU/ACCEL/DarkMenuBar), macOS (NSMenu), iOS (UIMenu), GTK3 & GTK4
// Ported from crates.io/muda@0.22.2/src/platform_impl/{windows,macos,ios,gtk,gtk4}/
const std = @import("std");
import { MudaError } from "./error.cp";
import { Accelerator, keyCodeToWin32Vk, keyCodeToGdkKeyval } from "./accelerator.cp";
import { Menu, MenuNode, MenuItemKind, PredefinedKind } from "./items.cp";

pub const MF_STRING: u32 = 0x0000;
pub const MF_SEPARATOR: u32 = 0x0800;
pub const MF_POPUP: u32 = 0x0010;
pub const MF_CHECKED: u32 = 0x0008;
pub const MF_GRAYED: u32 = 0x0001;

pub struct Win32AccelEntry {
    pub f_virt: u8,
    pub key_vk: u16,
    pub cmd_id: u16,
}

/// Windows Dark Menu Bar theme palette (`platform_impl/windows/dark_menu_bar.rs`).
pub struct DarkMenuBarTheme {
    pub dark_mode_enabled: bool,
    pub bg_color_rgb: u32,
    pub hot_bg_color_rgb: u32,
    pub text_color_rgb: u32,
    pub disabled_text_rgb: u32,
    pub bottom_border_rgb: u32,

    pub static fn dark(): DarkMenuBarTheme {
        return DarkMenuBarTheme {
            dark_mode_enabled: true,
            bg_color_rgb: 0x202020,
            hot_bg_color_rgb: 0x383838,
            text_color_rgb: 0xFFFFFF,
            disabled_text_rgb: 0x6D6D6D,
            bottom_border_rgb: 0x2B2B2B,
        };
    }

    pub static fn light(): DarkMenuBarTheme {
        return DarkMenuBarTheme {
            dark_mode_enabled: false,
            bg_color_rgb: 0xF3F3F3,
            hot_bg_color_rgb: 0xE5E5E5,
            text_color_rgb: 0x000000,
            disabled_text_rgb: 0x8A8A8A,
            bottom_border_rgb: 0xD9D9D9,
        };
    }
}

/// Compiled Win32 HMENU & ACCEL table representation for a `muda::Menu`.
pub struct Win32MenuHandle {
    pub hwnd: usize,
    pub hmenu_id: usize,
    pub accel_table: std.ArrayList(Win32AccelEntry),
    pub theme: DarkMenuBarTheme,
    pub visible: bool,
    pub command_count: u16,

    pub static fn initForHwnd(allocator: std.mem.Allocator, hwnd: usize, menu: Menu): !Win32MenuHandle {
        let accels: std.ArrayList(Win32AccelEntry) = .empty;
        errdefer accels.deinit(allocator);
        let cmd_id: u16 = 1;
        for (item of menu.items.items) {
            try collectWin32Accels(allocator, item, &accels, &cmd_id);
        }
        return Win32MenuHandle {
            hwnd: hwnd,
            hmenu_id: 0x7000 + (hwnd & 0xFFF),
            accel_table: accels,
            theme: DarkMenuBarTheme.dark(),
            visible: true,
            command_count: cmd_id - 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.accel_table.deinit(allocator);
    }

    pub fn setVisible(*_, visible: bool) {
        _.visible = visible;
    }

    pub fn setTheme(*_, theme: DarkMenuBarTheme) {
        _.theme = theme;
    }

    pub fn accelCount(): usize {
        return _.accel_table.items.len;
    }
}

fn collectWin32Accels(
    allocator: std.mem.Allocator,
    node: MenuNode,
    out: *std.ArrayList(Win32AccelEntry),
    cmd_id: *u16,
): !void {
    const my_id = cmd_id.*;
    cmd_id.* += 1;
    if (acc := node.accelerator) {
        try out.append(allocator, Win32AccelEntry {
            f_virt: acc.mods.toWin32FVirt(),
            key_vk: keyCodeToWin32Vk(acc.key),
            cmd_id: my_id,
        });
    }
    for (ch of node.children.items) {
        try collectWin32Accels(allocator, ch, out, cmd_id);
    }
}

/// macOS AppKit `NSMenu` / `NSApplication.mainMenu` backend state.
pub struct MacOsMenuBackend {
    pub is_app_menu: bool,
    pub item_count: usize,
    pub window_menu_assigned: bool,
    pub services_menu_assigned: bool,
    pub popup_show_count: usize,

    pub static fn initForNsApp(menu: Menu): MacOsMenuBackend {
        return MacOsMenuBackend {
            is_app_menu: true,
            item_count: menu.totalNodes(),
            window_menu_assigned: false,
            services_menu_assigned: false,
            popup_show_count: 0,
        };
    }

    pub fn showContextMenuForNsView(*_, x: f64, y: f64) {
        * = x;
        * = y;
        _.popup_show_count += 1;
    }
}

/// GTK3 & GTK4 `GMenu` / `GSimpleActionGroup` backend representation.
pub struct GtkMenuBackend {
    pub is_gtk4: bool,
    pub action_names: std.ArrayList([]u8),
    pub accel_strings: std.ArrayList([]u8),
    pub visible: bool,

    pub static fn initFromMenu(allocator: std.mem.Allocator, menu: Menu, is_gtk4: bool): !GtkMenuBackend {
        let actions: std.ArrayList([]u8) = .empty;
        errdefer {
            for (a of actions.items) unsafe { allocator.free(a); }
            actions.deinit(allocator);
        }
        let accels: std.ArrayList([]u8) = .empty;
        errdefer {
            for (a of accels.items) unsafe { allocator.free(a); }
            accels.deinit(allocator);
        }
        for (item of menu.items.items) {
            try collectGtkActions(allocator, item, &actions, &accels);
        }
        return GtkMenuBackend {
            is_gtk4: is_gtk4,
            action_names: actions,
            accel_strings: accels,
            visible: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (a of _.action_names.items) unsafe { allocator.free(a); }
        _.action_names.deinit(allocator);
        for (a of _.accel_strings.items) unsafe { allocator.free(a); }
        _.accel_strings.deinit(allocator);
    }

    pub fn actionCount(): usize {
        return _.action_names.items.len;
    }
}

fn collectGtkActions(
    allocator: std.mem.Allocator,
    node: MenuNode,
    actions: *std.ArrayList([]u8),
    accels: *std.ArrayList([]u8),
): !void {
    if (node.kind != MenuItemKind.Submenu) {
        try actions.append(allocator, try std.fmt.allocPrint(allocator, "muda.{s}", .{node.id.asStr()}));
        if (acc := node.accelerator) {
            try accels.append(allocator, try acc.formatGtkAccelerator(allocator));
        }
    }
    for (ch of node.children.items) {
        try collectGtkActions(allocator, ch, actions, accels);
    }
}
