// Windows Shell_NotifyIconW / NOTIFYICONDATAW backend
// Ported from crates.io/tray-icon@0.28.0/src/platform_impl/windows/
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

pub const NIF_MESSAGE: u32 = 0x00000001;
pub const NIF_ICON: u32 = 0x00000002;
pub const NIF_TIP: u32 = 0x00000004;
pub const NIF_STATE: u32 = 0x00000008;
pub const NIF_INFO: u32 = 0x00000010;
pub const NIF_GUID: u32 = 0x00000020;
pub const NIF_SHOWTIP: u32 = 0x00000080;

pub const NIM_ADD: u32 = 0x00000000;
pub const NIM_MODIFY: u32 = 0x00000001;
pub const NIM_DELETE: u32 = 0x00000002;
pub const NIM_SETFOCUS: u32 = 0x00000003;
pub const NIM_SETVERSION: u32 = 0x00000004;

pub const NOTIFYICON_VERSION_4: u32 = 4;
pub const NIS_HIDDEN: u32 = 0x00000001;
pub const WM_USER_TRAYICON: u32 = 6002;

pub const WM_MOUSEMOVE: u32 = 0x0200;
pub const WM_LBUTTONDOWN: u32 = 0x0201;
pub const WM_LBUTTONUP: u32 = 0x0202;
pub const WM_LBUTTONDBLCLK: u32 = 0x0203;
pub const WM_RBUTTONDOWN: u32 = 0x0204;
pub const WM_RBUTTONUP: u32 = 0x0205;
pub const WM_RBUTTONDBLCLK: u32 = 0x0206;
pub const WM_MBUTTONDOWN: u32 = 0x0207;
pub const WM_MBUTTONUP: u32 = 0x0208;
pub const WM_MBUTTONDBLCLK: u32 = 0x0209;
pub const WM_MOUSELEAVE: u32 = 0x02A3;

pub struct Win32NotifyIconData {
    pub hwnd: usize,
    pub uid: u32,
    pub flags: u32,
    pub callback_message: u32,
    pub hicon: usize,
    pub tip: [128]u16,
    pub tip_len: usize,
    pub state: u32,
    pub state_mask: u32,
    pub version: u32,

    pub static fn init(hwnd: usize, uid: u32): Win32NotifyIconData {
        return Win32NotifyIconData {
            hwnd: hwnd,
            uid: uid,
            flags: NIF_MESSAGE | NIF_SHOWTIP,
            callback_message: WM_USER_TRAYICON,
            hicon: 0,
            tip: std.mem.zeroes([128]u16),
            tip_len: 0,
            state: 0,
            state_mask: 0,
            version: NOTIFYICON_VERSION_4,
        };
    }

    pub fn setTooltipUtf8(*_, tooltip: []const u8) {
        @memset(&_.tip, 0);
        let written: usize = 0;
        let i: usize = 0;
        while (i < tooltip.len and written < 127) : (i += 1) {
            _.tip[written] = @as(u16, tooltip[i]);
            written += 1;
        }
        _.tip[written] = 0;
        _.tip_len = written;
        _.flags |= NIF_TIP | NIF_SHOWTIP;
    }

    pub fn setHidden(*_, hidden: bool) {
        _.flags |= NIF_STATE;
        _.state_mask = NIS_HIDDEN;
        _.state = if (hidden) NIS_HIDDEN else 0;
    }

    pub fn isHidden(): bool {
        return (_.state & NIS_HIDDEN) != 0;
    }
}

pub struct Win32TrayBackend {
    pub id: TrayIconId,
    pub data: Win32NotifyIconData,
    pub icon: Icon?,
    pub tooltip: ([]u8)?,
    pub rect: Rect,
    pub menu_on_left_click: bool,
    pub is_cursor_inside: bool,
    pub is_visible: bool,
    pub shell_add_count: usize,
    pub shell_modify_count: usize,
    pub shell_delete_count: usize,
    pub popup_menu_open_count: usize,
    pub taskbar_recreate_count: usize,

    pub static fn create(
        allocator: std.mem.Allocator,
        id: []const u8,
        uid: u32,
        hwnd: usize,
        menu_on_left_click: bool,
    ): !Win32TrayBackend {
        return Win32TrayBackend {
            id: try TrayIconId.init(allocator, id),
            data: Win32NotifyIconData.init(hwnd, uid),
            icon: null,
            tooltip: null,
            rect: Rect.init(1820.0, 1040.0, 24, 24),
            menu_on_left_click: menu_on_left_click,
            is_cursor_inside: false,
            is_visible: true,
            shell_add_count: 1,
            shell_modify_count: 0,
            shell_delete_count: 0,
            popup_menu_open_count: 0,
            taskbar_recreate_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.shell_delete_count += 1;
        _.id.deinit(allocator);
        if (_.icon != null) {
            _.icon.?.deinit(allocator);
            _.icon = null;
        }
        if (t := _.tooltip) {
            unsafe { allocator.free(t); }
            _.tooltip = null;
        }
    }

    pub fn setIcon(*_, allocator: std.mem.Allocator, icon: Icon?): !void {
        if (_.icon != null) {
            _.icon.?.deinit(allocator);
            _.icon = null;
        }
        if (ic := icon) {
            _.icon = try ic.clone(allocator);
            _.data.hicon = 0x1000 + _.data.uid;
            _.data.flags |= NIF_ICON;
        } else {
            _.data.hicon = 0;
        }
        _.shell_modify_count += 1;
    }

    pub fn setTooltip(*_, allocator: std.mem.Allocator, tooltip: ([]const u8)?): !void {
        if (old := _.tooltip) {
            unsafe { allocator.free(old); }
            _.tooltip = null;
        }
        if (tip := tooltip) {
            _.tooltip = try unsafe { allocator.dupe(u8, tip) };
            _.data.setTooltipUtf8(tip);
        } else {
            _.data.setTooltipUtf8("");
        }
        _.shell_modify_count += 1;
    }

    pub fn setVisible(*_, visible: bool) {
        _.is_visible = visible;
        _.data.setHidden(!visible);
        _.shell_modify_count += 1;
    }

    pub fn setShowMenuOnLeftClick(*_, enable: bool) {
        _.menu_on_left_click = enable;
    }

    pub fn getRect(): Rect {
        return _.rect;
    }

    pub fn setRect(*_, rect: Rect) {
        _.rect = rect;
    }

    /// Handle Explorer restart (`TaskbarCreated` broadcast message).
    pub fn onTaskbarCreated(*_) {
        _.taskbar_recreate_count += 1;
        _.shell_add_count += 1;
    }

    /// Process a Win32 tray callback message (`WM_USER_TRAYICON`) and emit TrayIconEvent(s).
    pub fn handleWindowMessage(
        *_,
        allocator: std.mem.Allocator,
        msg: u32,
        cursor_pos: PhysicalPosition,
        channel: *TrayIconEventChannel,
    ): !void {
        switch (msg) {
            WM_MOUSEMOVE => {
                if (!_.is_cursor_inside) {
                    _.is_cursor_inside = true;
                    const ev = try TrayIconEvent.enter(allocator, _.id.asStr(), cursor_pos, _.rect);
                    try channel.send(allocator, ev);
                } else {
                    const ev = try TrayIconEvent.move(allocator, _.id.asStr(), cursor_pos, _.rect);
                    try channel.send(allocator, ev);
                }
            },
            WM_MOUSELEAVE => {
                if (_.is_cursor_inside) {
                    _.is_cursor_inside = false;
                    const ev = try TrayIconEvent.leave(allocator, _.id.asStr(), cursor_pos, _.rect);
                    try channel.send(allocator, ev);
                }
            },
            WM_LBUTTONDOWN => {
                const ev = try TrayIconEvent.click(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Left,
                    MouseButtonState.Down,
                );
                try channel.send(allocator, ev);
            },
            WM_LBUTTONUP => {
                const ev = try TrayIconEvent.click(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Left,
                    MouseButtonState.Up,
                );
                try channel.send(allocator, ev);
                if (_.menu_on_left_click) {
                    _.popup_menu_open_count += 1;
                }
            },
            WM_LBUTTONDBLCLK => {
                const ev = try TrayIconEvent.doubleClick(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Left,
                );
                try channel.send(allocator, ev);
            },
            WM_RBUTTONDOWN => {
                const ev = try TrayIconEvent.click(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Right,
                    MouseButtonState.Down,
                );
                try channel.send(allocator, ev);
            },
            WM_RBUTTONUP => {
                const ev = try TrayIconEvent.click(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Right,
                    MouseButtonState.Up,
                );
                try channel.send(allocator, ev);
                _.popup_menu_open_count += 1;
            },
            WM_RBUTTONDBLCLK => {
                const ev = try TrayIconEvent.doubleClick(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Right,
                );
                try channel.send(allocator, ev);
            },
            WM_MBUTTONDOWN => {
                const ev = try TrayIconEvent.click(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Middle,
                    MouseButtonState.Down,
                );
                try channel.send(allocator, ev);
            },
            WM_MBUTTONUP => {
                const ev = try TrayIconEvent.click(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Middle,
                    MouseButtonState.Up,
                );
                try channel.send(allocator, ev);
            },
            WM_MBUTTONDBLCLK => {
                const ev = try TrayIconEvent.doubleClick(
                    allocator,
                    _.id.asStr(),
                    cursor_pos,
                    _.rect,
                    MouseButton.Middle,
                );
                try channel.send(allocator, ev);
            },
            else => {},
        }
    }
}
