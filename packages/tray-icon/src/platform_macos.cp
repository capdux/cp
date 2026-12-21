// macOS NSStatusBar / NSStatusItem / NSStatusBarButton backend
// Ported from crates.io/tray-icon@0.28.0/src/platform_impl/macos/
const std = @import("std");
import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import {
    PhysicalPosition,
    PhysicalSize,
    Rect,
    MouseButton,
    MouseButtonState,
    TrayIconEvent,
    TrayIconEventChannel,
} from "./events.cp";

pub const NS_VARIABLE_STATUS_ITEM_LENGTH: f64 = -1.0;
pub const NS_SQUARE_STATUS_ITEM_LENGTH: f64 = -2.0;

pub struct MacOsStatusItem {
    pub id: TrayIconId,
    pub length: f64,
    pub title: ([]u8)?,
    pub tooltip: ([]u8)?,
    pub icon: Icon?,
    pub icon_is_template: bool,
    pub is_visible: bool,
    pub menu_on_left_click: bool,
    pub has_menu: bool,
    pub rect: Rect,
    pub scale_factor: f64,
    pub highlight_active: bool,
    pub popup_open_count: usize,
    pub is_tracking_mouse: bool,

    pub static fn create(
        allocator: std.mem.Allocator,
        id: []const u8,
        menu_on_left_click: bool,
    ): !MacOsStatusItem {
        return MacOsStatusItem {
            id: try TrayIconId.init(allocator, id),
            length: NS_VARIABLE_STATUS_ITEM_LENGTH,
            title: null,
            tooltip: null,
            icon: null,
            icon_is_template: false,
            is_visible: true,
            menu_on_left_click: menu_on_left_click,
            has_menu: false,
            rect: Rect.init(1400.0, 0.0, 28, 22),
            scale_factor: 2.0,
            highlight_active: false,
            popup_open_count: 0,
            is_tracking_mouse: false,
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
        if (_.icon != null) {
            _.icon.?.deinit(allocator);
            _.icon = null;
        }
    }

    pub fn setIcon(*_, allocator: std.mem.Allocator, icon: Icon?): !void {
        if (_.icon != null) {
            _.icon.?.deinit(allocator);
            _.icon = null;
        }
        if (ic := icon) {
            _.icon = try ic.clone(allocator);
        }
    }

    pub fn setIconWithTemplate(*_, allocator: std.mem.Allocator, icon: Icon?, is_template: bool): !void {
        try _.setIcon(allocator, icon);
        _.icon_is_template = is_template;
    }

    pub fn setIconAsTemplate(*_, is_template: bool) {
        _.icon_is_template = is_template;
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

    pub fn setTooltip(*_, allocator: std.mem.Allocator, tooltip: ([]const u8)?): !void {
        if (old := _.tooltip) {
            unsafe { allocator.free(old); }
            _.tooltip = null;
        }
        if (tip := tooltip) {
            _.tooltip = try unsafe { allocator.dupe(u8, tip) };
        }
    }

    pub fn setVisible(*_, visible: bool) {
        _.is_visible = visible;
    }

    pub fn setHasMenu(*_, has_menu: bool) {
        _.has_menu = has_menu;
    }

    pub fn setShowMenuOnLeftClick(*_, enable: bool) {
        _.menu_on_left_click = enable;
    }

    pub fn getRect(): Rect {
        return _.rect;
    }

    /// Translate AppKit NSEvent mouse down/up/move/enter/exit into TrayIconEvent.
    pub fn handleMouseClick(
        *_,
        allocator: std.mem.Allocator,
        button: MouseButton,
        state: MouseButtonState,
        click_count: u32,
        pos: PhysicalPosition,
        channel: *TrayIconEventChannel,
    ): !void {
        if (click_count >= 2 and state == MouseButtonState.Down) {
            const ev = try TrayIconEvent.doubleClick(allocator, _.id.asStr(), pos, _.rect, button);
            try channel.send(allocator, ev);
            return;
        }
        const ev = try TrayIconEvent.click(allocator, _.id.asStr(), pos, _.rect, button, state);
        try channel.send(allocator, ev);
        if (state == MouseButtonState.Down) {
            _.highlight_active = true;
            const should_open = _.has_menu and (button == MouseButton.Right or (button == MouseButton.Left and _.menu_on_left_click));
            if (should_open) {
                _.popup_open_count += 1;
            }
        } else {
            _.highlight_active = false;
        }
    }

    pub fn handleMouseEntered(
        *_,
        allocator: std.mem.Allocator,
        pos: PhysicalPosition,
        channel: *TrayIconEventChannel,
    ): !void {
        _.is_tracking_mouse = true;
        const ev = try TrayIconEvent.enter(allocator, _.id.asStr(), pos, _.rect);
        try channel.send(allocator, ev);
    }

    pub fn handleMouseMoved(
        *_,
        allocator: std.mem.Allocator,
        pos: PhysicalPosition,
        channel: *TrayIconEventChannel,
    ): !void {
        const ev = try TrayIconEvent.move(allocator, _.id.asStr(), pos, _.rect);
        try channel.send(allocator, ev);
    }

    pub fn handleMouseExited(
        *_,
        allocator: std.mem.Allocator,
        pos: PhysicalPosition,
        channel: *TrayIconEventChannel,
    ): !void {
        _.is_tracking_mouse = false;
        const ev = try TrayIconEvent.leave(allocator, _.id.asStr(), pos, _.rect);
        try channel.send(allocator, ev);
    }
}
