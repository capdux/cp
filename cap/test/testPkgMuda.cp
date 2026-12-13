// Unit tests for packages/muda (crates.io/muda@0.22.2)
const std = @import("std");
import {
    MudaError,
    MenuId,
    MenuEventChannel,
    BoolStateCell,
    AboutMetadata,
    MudaRgbaIcon,
    NativeIcon,
    Modifiers,
    MOD_CONTROL,
    MOD_SHIFT,
    MOD_META,
    KeyCode,
    Accelerator,
    keyCodeToWin32Vk,
    keyCodeToGdkKeyval,
    MenuItemKind,
    PredefinedKind,
    MenuNode,
    Menu,
    MenuSnapshot,
    Win32MenuHandle,
    DarkMenuBarTheme,
    MacOsMenuBackend,
    GtkMenuBackend,
    MUDA_KEYMAP_PART1_COUNT,
    MUDA_KEYMAP_PART2_COUNT,
    MUDA_PARITY_01_COUNT,
} from "../../packages/muda/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. StateCell, AboutMetadata, Icon
    let cell = BoolStateCell.init(false);
    try std.testing.expect(cell.toggle());
    try std.testing.expectEqual(@as(u64, 2), cell.currentRevision());

    let about = AboutMetadata.init();
    defer about.deinit(allocator);
    try about.setName(allocator, "CP Studio");
    try about.setVersion(allocator, "1.0.0");
    try about.addAuthor(allocator, "CP Team");
    try about.setLicense(allocator, "MIT");
    try std.testing.expectEqualStrings("CP Studio", about.name.?);

    let px = std.mem.zeroes([16]u8);
    px[0] = 255;
    px[3] = 255;
    let ic = try MudaRgbaIcon.fromRgba(allocator, &px, 2, 2);
    defer ic.deinit(allocator);
    const bgra = try ic.toBgra(allocator);
    defer allocator.free(bgra);
    try std.testing.expectEqual(@as(u8, 255), bgra[2]);

    // 2. Accelerator parsing, display, Win32 VK, macOS mask, GTK keyval
    const acc_win = try Accelerator.parse("CmdOrCtrl+Shift+S", false);
    try std.testing.expect(acc_win.mods.contains(MOD_CONTROL));
    try std.testing.expect(acc_win.mods.contains(MOD_SHIFT));
    try std.testing.expectEqual(KeyCode.KeyS, acc_win.key);
    try std.testing.expectEqual(@as(u16, 0x53), keyCodeToWin32Vk(acc_win.key));
    try std.testing.expectEqual(@as(u32, 's'), keyCodeToGdkKeyval(acc_win.key));

    const acc_mac = try Accelerator.parse("CmdOrCtrl+Q", true);
    try std.testing.expect(acc_mac.mods.contains(MOD_META));
    try std.testing.expect(acc_mac.mods.toMacOsModifierMask() != 0);

    const disp_str = try acc_win.formatDisplay(allocator);
    defer allocator.free(disp_str);
    try std.testing.expectEqualStrings("Ctrl+Shift+S", disp_str);

    const gtk_str = try acc_win.formatGtkAccelerator(allocator);
    defer allocator.free(gtk_str);
    try std.testing.expectEqualStrings("<Primary><Shift>s", gtk_str);

    // 3. Menu tree, Submenu, Normal/Check/Icon/Predefined items, Activation & Snapshot
    let menu = try Menu.withId(allocator, "main-menu");
    defer menu.deinit(allocator);

    let file_sub = try MenuNode.submenu(allocator, "file", "File", true);
    try file_sub.append(allocator, try MenuNode.normal(allocator, "save", "Save", true, acc_win));
    try file_sub.append(allocator, try MenuNode.check(allocator, "autosave", "Auto Save", true, false, null));
    try file_sub.append(allocator, try MenuNode.iconItem(allocator, "share", "Share", true, ic, NativeIcon.Share, null));
    try file_sub.append(allocator, try MenuNode.predefined(allocator, PredefinedKind.Separator, null, null));
    try file_sub.append(allocator, try MenuNode.predefined(allocator, PredefinedKind.About, null, about));
    try file_sub.append(allocator, try MenuNode.predefined(allocator, PredefinedKind.Quit, null, null));
    try menu.append(allocator, file_sub);

    try std.testing.expectEqual(@as(usize, 7), menu.totalNodes());

    let chan = MenuEventChannel.init();
    defer chan.deinit(allocator);
    const act = try menu.activateItem(allocator, "autosave", &chan);
    try std.testing.expect(act);
    try std.testing.expect(menu.findByIdMut("autosave").?.checked);
    let ev = chan.tryRecv().?;
    defer ev.deinit(allocator);
    try std.testing.expectEqualStrings("autosave", ev.idStr());

    let snap = try MenuSnapshot.capture(allocator, menu);
    defer snap.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 7), snap.count());

    // 4. Platform backends: Win32 HMENU/ACCEL, macOS NSMenu, GTK4 GMenu
    let win_h = try Win32MenuHandle.initForHwnd(allocator, 0x1001, menu);
    defer win_h.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 1), win_h.accelCount());
    win_h.setTheme(DarkMenuBarTheme.light());
    try std.testing.expect(!win_h.theme.dark_mode_enabled);

    let mac_b = MacOsMenuBackend.initForNsApp(menu);
    mac_b.showContextMenuForNsView(120.0, 240.0);
    try std.testing.expectEqual(@as(usize, 1), mac_b.popup_show_count);

    let gtk_b = try GtkMenuBackend.initFromMenu(allocator, menu, true);
    defer gtk_b.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 6), gtk_b.actionCount());

    try std.testing.expect(MUDA_KEYMAP_PART1_COUNT > 0);
    try std.testing.expect(MUDA_KEYMAP_PART2_COUNT > 0);
    try std.testing.expect(MUDA_PARITY_01_COUNT > 0);
    std.debug.print("testPkgMuda PASS\n", .{});
}
