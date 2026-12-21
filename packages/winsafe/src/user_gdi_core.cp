// winsafe::user & winsafe::gdi — POINT, SIZE, RECT, COLORREF, MSG, HWND, HDC, HMENU, HFONT, HBRUSH
// Ported from crates.io/winsafe@0.0.29/src/{user,gdi}/
const std = @import("std");
import { WinSafeError } from "./kernel_core.cp";

pub struct POINT {
    pub x: i32,
    pub y: i32,

    pub static fn init(x: i32, y: i32): POINT {
        return POINT { x: x, y: y };
    }

    pub fn offset(dx: i32, dy: i32): POINT {
        return POINT { x: _.x + dx, y: _.y + dy };
    }
}

pub struct SIZE {
    pub cx: i32,
    pub cy: i32,

    pub static fn init(cx: i32, cy: i32): SIZE {
        return SIZE { cx: cx, cy: cy };
    }

    pub fn area(): i64 {
        return @as(i64, _.cx) * @as(i64, _.cy);
    }
}

pub struct RECT {
    pub left: i32,
    pub top: i32,
    pub right: i32,
    pub bottom: i32,

    pub static fn init(left: i32, top: i32, right: i32, bottom: i32): RECT {
        return RECT { left: left, top: top, right: right, bottom: bottom };
    }

    pub static fn fromPosSize(pos: POINT, sz: SIZE): RECT {
        return RECT {
            left: pos.x,
            top: pos.y,
            right: pos.x + sz.cx,
            bottom: pos.y + sz.cy,
        };
    }

    pub fn width(): i32 {
        return _.right - _.left;
    }

    pub fn height(): i32 {
        return _.bottom - _.top;
    }

    pub fn size(): SIZE {
        return SIZE { cx: _.width(), cy: _.height() };
    }

    pub fn containsPoint(pt: POINT): bool {
        return pt.x >= _.left and pt.x < _.right and pt.y >= _.top and pt.y < _.bottom;
    }

    pub fn inflate(dx: i32, dy: i32): RECT {
        return RECT {
            left: _.left - dx,
            top: _.top - dy,
            right: _.right + dx,
            bottom: _.bottom + dy,
        };
    }

    pub fn offset(dx: i32, dy: i32): RECT {
        return RECT {
            left: _.left + dx,
            top: _.top + dy,
            right: _.right + dx,
            bottom: _.bottom + dy,
        };
    }

    pub fn intersect(other: RECT): RECT? {
        const l = if (_.left > other.left) _.left else other.left;
        const t = if (_.top > other.top) _.top else other.top;
        const r = if (_.right < other.right) _.right else other.right;
        const b = if (_.bottom < other.bottom) _.bottom else other.bottom;
        if (r <= l or b <= t) return null;
        return RECT { left: l, top: t, right: r, bottom: b };
    }
}

/// Win32 `COLORREF` (0x00BBGGRR).
pub struct COLORREF {
    pub raw: u32,

    pub static fn fromRgb(red: u8, green: u8, blue: u8): COLORREF {
        return COLORREF {
            raw: @as(u32, red) | (@as(u32, green) << 8) | (@as(u32, blue) << 16),
        };
    }

    pub fn r(): u8 { return @truncate(_.raw & 0xFF); }
    pub fn g(): u8 { return @truncate((_.raw >> 8) & 0xFF); }
    pub fn b(): u8 { return @truncate((_.raw >> 16) & 0xFF); }
}

pub struct WndMsg {
    pub msg_id: u32,
    pub wparam: usize,
    pub lparam: isize,

    pub static fn init(msg_id: u32, wparam: usize, lparam: isize): WndMsg {
        return WndMsg { msg_id: msg_id, wparam: wparam, lparam: lparam };
    }

    pub fn lowordWparam(): u16 {
        return @truncate(_.wparam & 0xFFFF);
    }

    pub fn hiwordWparam(): u16 {
        return @truncate((_.wparam >> 16) & 0xFFFF);
    }

    pub fn lowordLparam(): i16 {
        const u: usize = @bitCast(_.lparam);
        return @bitCast(@as(u16, @truncate(u & 0xFFFF)));
    }

    pub fn hiwordLparam(): i16 {
        const u: usize = @bitCast(_.lparam);
        return @bitCast(@as(u16, @truncate((u >> 16) & 0xFFFF)));
    }
}

/// Safe Win32 window handle (`winsafe::HWND`).
pub struct HWND {
    pub raw: usize,
    pub title: ([]u8)?,
    pub rect: RECT,
    pub style: u32,
    pub ex_style: u32,
    pub visible: bool,
    pub enabled: bool,
    pub sent_messages: usize,

    pub static fn create(allocator: std.mem.Allocator, raw: usize, title: []const u8, rect: RECT, style: u32): !HWND {
        return HWND {
            raw: raw,
            title: try unsafe { allocator.dupe(u8, title) },
            rect: rect,
            style: style,
            ex_style: 0,
            visible: true,
            enabled: true,
            sent_messages: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (t := _.title) {
            unsafe { allocator.free(t); }
            _.title = null;
        }
    }

    pub fn isNull(): bool {
        return _.raw == 0;
    }

    pub fn getWindowText(): []const u8 {
        return _.title orelse "";
    }

    pub fn setWindowText(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, text) };
        if (old := _.title) unsafe { allocator.free(old); }
        _.title = dup;
    }

    pub fn getClientRect(): RECT {
        return RECT.init(0, 0, _.rect.width(), _.rect.height());
    }

    pub fn getWindowRect(): RECT {
        return _.rect;
    }

    pub fn moveWindow(*_, x: i32, y: i32, width: i32, height: i32) {
        _.rect = RECT.init(x, y, x + width, y + height);
    }

    pub fn showWindow(*_, show: bool) {
        _.visible = show;
    }

    pub fn enableWindow(*_, enable: bool) {
        _.enabled = enable;
    }

    pub fn sendMessage(*_, msg: WndMsg): isize {
        * = msg;
        _.sent_messages += 1;
        return 0;
    }
}

pub struct HDC {
    pub raw: usize,
    pub text_color: COLORREF,
    pub bk_color: COLORREF,

    pub static fn init(raw: usize): HDC {
        return HDC {
            raw: raw,
            text_color: COLORREF.fromRgb(0, 0, 0),
            bk_color: COLORREF.fromRgb(255, 255, 255),
        };
    }

    pub fn setTextColor(*_, color: COLORREF): COLORREF {
        const prev = _.text_color;
        _.text_color = color;
        return prev;
    }

    pub fn setBkColor(*_, color: COLORREF): COLORREF {
        const prev = _.bk_color;
        _.bk_color = color;
        return prev;
    }
}

pub struct HMENU { pub raw: usize }
pub struct HICON { pub raw: usize }
pub struct HFONT { pub raw: usize }
pub struct HBRUSH { pub raw: usize }
pub struct HBITMAP { pub raw: usize }
pub struct HMONITOR { pub raw: usize }
