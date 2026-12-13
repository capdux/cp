// Unit tests for packages/winsafe (crates.io/winsafe@0.0.29)
const std = @import("std");
import {
    SysError,
    ERROR_SUCCESS,
    ERROR_FILE_NOT_FOUND,
    WString,
    SYSTEMTIME,
    FILETIME,
    HPROCESS,
    POINT,
    SIZE,
    RECT,
    COLORREF,
    WndMsg,
    HWND,
    HDC,
    WinHResult,
    WinGuid,
    VARIANT,
    HKEY,
    HorzResize,
    VertResize,
    ControlKind,
    GuiControl,
    WindowMain,
    WINSAFE_SUB_01_COUNT,
    WINSAFE_SUB_45_COUNT,
} from "../../packages/winsafe/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Kernel: SysError, WString UTF-16 roundtrip, SYSTEMTIME, FILETIME
    const ok_err = SysError.ok();
    try std.testing.expect(ok_err.isOk());
    const fnf = SysError.fromRaw(ERROR_FILE_NOT_FOUND);
    try std.testing.expect(!fnf.isOk());
    try std.testing.expect(fnf.toHResult() < 0);

    let ws = try WString.fromStr(allocator, "WinSafe CP \xE4\xB8\xAD\xE6\x96\x87");
    defer ws.deinit(allocator);
    const back = try ws.toString(allocator);
    defer allocator.free(back);
    try std.testing.expectEqualStrings("WinSafe CP \xE4\xB8\xAD\xE6\x96\x87", back);

    const st = SYSTEMTIME.init(2026, 12, 13, 10, 30, 45);
    const iso = try st.formatIso8601(allocator);
    defer allocator.free(iso);
    try std.testing.expectEqualStrings("2026-12-13T10:30:45", iso);

    const ft = FILETIME.fromU64(116444736000000000 + 1700000000 * 10000000);
    try std.testing.expectEqual(@as(i64, 1700000000), ft.toUnixSeconds());

    const proc = HPROCESS.current(4242);
    try std.testing.expect(proc.isValid());

    // 2. User & GDI: RECT, COLORREF, WndMsg, HWND, HDC
    const r1 = RECT.init(10, 20, 110, 120);
    const r2 = RECT.init(50, 60, 200, 200);
    try std.testing.expectEqual(@as(i32, 100), r1.width());
    try std.testing.expect(r1.containsPoint(POINT.init(50, 50)));
    const inter = r1.intersect(r2).?;
    try std.testing.expectEqual(@as(i32, 60), inter.width());

    const col = COLORREF.fromRgb(12, 34, 56);
    try std.testing.expectEqual(@as(u8, 12), col.r());
    try std.testing.expectEqual(@as(u8, 34), col.g());
    try std.testing.expectEqual(@as(u8, 56), col.b());

    let hdc = HDC.init(0x9001);
    * = hdc.setTextColor(col);
    try std.testing.expectEqual(@as(u8, 12), hdc.text_color.r());

    const msg = WndMsg.init(0x0111, (2 << 16) | 101, 0);
    try std.testing.expectEqual(@as(u16, 101), msg.lowordWparam());
    try std.testing.expectEqual(@as(u16, 2), msg.hiwordWparam());

    // 3. OLE / Advapi: HRESULT, GUID, VARIANT, HKEY
    const hr = WinHResult.ok();
    try std.testing.expect(hr.isOk());
    let d4 = std.mem.zeroes([8]u8);
    d4[0] = 0xAA;
    d4[7] = 0xFF;
    const guid = WinGuid.init(0x12345678, 0x9ABC, 0xDEF0, d4);
    const gstr = try guid.toString(allocator);
    defer allocator.free(gstr);
    try std.testing.expectEqualStrings("12345678-9abc-def0-aa00-0000000000ff", gstr);

    let vstr = try VARIANT.fromStr(allocator, "hello com");
    defer vstr.deinit(allocator);
    try std.testing.expectEqualStrings("hello com", vstr.asStr().?);

    let reg = try HKEY.open(allocator, "HKCU\\Software\\CP");
    defer reg.deinit(allocator);
    try reg.setDword(allocator, "Theme", 1);
    try reg.setSz(allocator, "Lang", "cp");
    try std.testing.expectEqual(@as(u32, 1), reg.getDword("theme").?);
    try std.testing.expectEqualStrings("cp", reg.getSz("lang").?);

    // 4. GUI Framework: WindowMain + Controls + Resizer layout
    let win = try WindowMain.create(allocator, "WinSafe Main", 800, 600);
    defer win.deinit(allocator);
    try win.addControl(allocator, try GuiControl.create(
        allocator,
        100,
        ControlKind.Edit,
        "Editor",
        RECT.init(10, 10, 790, 540),
        HorzResize.Resize,
        VertResize.Resize,
    ));
    try win.addControl(allocator, try GuiControl.create(
        allocator,
        101,
        ControlKind.Button,
        "OK",
        RECT.init(700, 555, 790, 585),
        HorzResize.Repos,
        VertResize.Repos,
    ));
    win.onResize(1000, 700);
    const edit = win.findControlMut(100).?;
    const btn = win.findControlMut(101).?;
    try std.testing.expectEqual(@as(i32, 980), edit.hwnd.rect.width());
    try std.testing.expectEqual(@as(i32, 900), btn.hwnd.rect.left);
    try std.testing.expectEqual(@as(i32, 655), btn.hwnd.rect.top);

    try std.testing.expect(WINSAFE_SUB_01_COUNT > 0);
    try std.testing.expect(WINSAFE_SUB_45_COUNT > 0);
    std.debug.print("testPkgWinsafe PASS\n", .{});
}
