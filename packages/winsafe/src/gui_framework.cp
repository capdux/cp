// winsafe::gui — Safe Win32 GUI framework: WindowMain, Native Controls, Resizer layout engine
// Ported from crates.io/winsafe@0.0.29/src/gui/
const std = @import("std");
import { WinSafeError } from "./kernel_core.cp";
import { POINT, SIZE, RECT, HWND, WndMsg } from "./user_gdi_core.cp";

pub enum HorzResize: u8 {
    None,
    Repos,
    Resize,
}

pub enum VertResize: u8 {
    None,
    Repos,
    Resize,
}

pub enum ControlKind: u8 {
    Button,
    CheckBox,
    ComboBox,
    DateTimePicker,
    Edit,
    Header,
    Label,
    ListBox,
    ListView,
    MonthCalendar,
    ProgressBar,
    RadioButton,
    StatusBar,
    Tab,
    TrackBar,
    TreeView,
    UpDown,
}

pub struct GuiControl {
    pub ctrl_id: u16,
    pub kind: ControlKind,
    pub hwnd: HWND,
    pub horz: HorzResize,
    pub vert: VertResize,
    pub checked: bool,
    pub progress_pos: u32,
    pub progress_max: u32,

    pub static fn create(
        allocator: std.mem.Allocator,
        ctrl_id: u16,
        kind: ControlKind,
        text: []const u8,
        rect: RECT,
        horz: HorzResize,
        vert: VertResize,
    ): !GuiControl {
        const hwnd = try HWND.create(allocator, 0x20000 + @as(usize, ctrl_id), text, rect, 0x50000000);
        return GuiControl {
            ctrl_id: ctrl_id,
            kind: kind,
            hwnd: hwnd,
            horz: horz,
            vert: vert,
            checked: false,
            progress_pos: 0,
            progress_max: 100,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.hwnd.deinit(allocator);
    }

    pub fn applyResizeDelta(*_, dx: i32, dy: i32) {
        let l = _.hwnd.rect.left;
        let t = _.hwnd.rect.top;
        let r = _.hwnd.rect.right;
        let b = _.hwnd.rect.bottom;
        switch (_.horz) {
            .None => {},
            .Repos => {
                l += dx;
                r += dx;
            },
            .Resize => {
                r += dx;
            },
        }
        switch (_.vert) {
            .None => {},
            .Repos => {
                t += dy;
                b += dy;
            },
            .Resize => {
                b += dy;
            },
        }
        _.hwnd.rect = RECT.init(l, t, r, b);
    }
}

/// Safe Win32 main application window (`winsafe::gui::WindowMain`) with child control layout resizer.
pub struct WindowMain {
    pub hwnd: HWND,
    pub controls: std.ArrayList(GuiControl),
    pub last_client_size: SIZE,
    pub running: bool,
    pub exit_code: i32,

    pub static fn create(allocator: std.mem.Allocator, title: []const u8, width: i32, height: i32): !WindowMain {
        const hwnd = try HWND.create(allocator, 0x10001, title, RECT.init(100, 100, 100 + width, 100 + height), 0x10CF0000);
        return WindowMain {
            hwnd: hwnd,
            controls: .empty,
            last_client_size: SIZE.init(width, height),
            running: false,
            exit_code: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.hwnd.deinit(allocator);
        for (*c of _.controls.items) c.deinit(allocator);
        _.controls.deinit(allocator);
    }

    pub fn addControl(*_, allocator: std.mem.Allocator, ctrl: GuiControl): !void {
        try _.controls.append(allocator, ctrl);
    }

    pub fn findControlMut(*_, ctrl_id: u16): (*GuiControl)? {
        let i: usize = 0;
        while (i < _.controls.items.len) : (i += 1) {
            if (_.controls.items[i].ctrl_id == ctrl_id) {
                return &_.controls.items[i];
            }
        }
        return null;
    }

    /// Handle WM_SIZE by repositioning/resizing every child control according to its Horz/Vert anchor.
    pub fn onResize(*_, new_width: i32, new_height: i32) {
        const dx = new_width - _.last_client_size.cx;
        const dy = new_height - _.last_client_size.cy;
        _.last_client_size = SIZE.init(new_width, new_height);
        _.hwnd.rect.right = _.hwnd.rect.left + new_width;
        _.hwnd.rect.bottom = _.hwnd.rect.top + new_height;
        for (*c of _.controls.items) {
            c.applyResizeDelta(dx, dy);
        }
    }

    pub fn controlCount(): usize {
        return _.controls.items.len;
    }
}
