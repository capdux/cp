// Unit tests for packages/tray-icon (crates.io/tray-icon@0.28.0)
const std = @import("std");
import {
    TrayIconError,
    Counter,
    TrayIconId,
    Pixel,
    RgbaIcon,
    Icon,
    NativeIconKind,
    nativeIconName,
    PhysicalPosition,
    PhysicalSize,
    Rect,
    MouseButton,
    MouseButtonState,
    TrayIconEventKind,
    TrayIconEventChannel,
    WM_MOUSEMOVE,
    WM_LBUTTONUP,
    WM_RBUTTONUP,
    WM_MOUSELEAVE,
    parseIcoDirectory,
    selectBestIcoEntry,
    Win32HIcon,
    TaskbarMetrics,
    NSBitmapImageRep,
    NSImageContainer,
    CocoaScreenCoordConverter,
    DbusMenuItem,
    KsniProtocolService,
    KsniStatus,
    TrayPlatform,
    TrayMenu,
    TrayMenuEntry,
    TrayIconBuilder,
    BalloonNotification,
    BalloonIconKind,
    TrayIconAnimation,
    DoubleClickDetector,
    TrayIconManager,
} from "../../packages/tray-icon/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Counter & TrayIconId
    let counter = Counter.init(10);
    try std.testing.expectEqual(@as(u32, 10), counter.next());
    try std.testing.expectEqual(@as(u32, 11), counter.next());

    let tid = try TrayIconId.init(allocator, "main-tray");
    defer tid.deinit(allocator);
    try std.testing.expect(tid.eqlStr("main-tray"));

    // 2. RgbaIcon, ICO encoding/parsing, Win32 HICON, TaskbarMetrics
    let rgba = try RgbaIcon.solid(allocator, 16, 16, Pixel.rgba(30, 144, 255, 255));
    defer rgba.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 256), rgba.pixelCount());

    const ico_bytes = try rgba.encodeIco(allocator);
    defer allocator.free(ico_bytes);
    const ico_entries = try parseIcoDirectory(allocator, ico_bytes);
    defer allocator.free(ico_entries);
    try std.testing.expectEqual(@as(usize, 1), ico_entries.len);
    const best = selectBestIcoEntry(ico_entries, 16).?;
    try std.testing.expectEqual(@as(u32, 16), best.width);

    let hicon = try Win32HIcon.fromRgbaIcon(allocator, 42, rgba);
    defer hicon.deinit(allocator);
    try std.testing.expect(hicon.byteFootprint() > 1024);

    const metrics = TaskbarMetrics.standard1080p(144);
    try std.testing.expectEqual(@as(u32, 24), metrics.smallIconSize());
    const slot_rect = metrics.computeTraySlotRect(0);
    try std.testing.expect(slot_rect.size.width > 0);

    // 3. macOS NSImageContainer & Cocoa coordinate flip
    let img_box = NSImageContainer.init(18.0, 18.0, true);
    defer img_box.deinit(allocator);
    const rep2x = try NSBitmapImageRep.fromRgbaIcon(allocator, rgba, 2);
    try img_box.addRepresentation(allocator, rep2x);
    try std.testing.expect(img_box.bestRepForScale(2) != null);
    let tinted = try NSImageContainer.renderTemplateTint(allocator, rgba, true);
    defer tinted.deinit(allocator);
    try std.testing.expectEqual(@as(u8, 255), tinted.pixelAt(0, 0).?.r);

    const conv = CocoaScreenCoordConverter.init(900.0, 2.0);
    const phys = conv.cocoaPointToPhysical(100.0, 880.0);
    try std.testing.expectEqual(@as(f64, 200.0), phys.x);
    try std.testing.expectEqual(@as(f64, 40.0), phys.y);

    // 4. TrayIconBuilder across Windows, macOS, Linux GTK, Linux KSNI
    let icon = try Icon.fromRgba(allocator, rgba.rgba, 16, 16);
    defer icon.deinit(allocator);

    let menu = TrayMenu.init();
    defer menu.deinit(allocator);
    try menu.append(allocator, try TrayMenuEntry.item(allocator, "open", "Open App", true));
    try menu.append(allocator, try TrayMenuEntry.separator(allocator, "sep1"));
    try menu.append(allocator, try TrayMenuEntry.checkItem(allocator, "auto", "Start on Boot", true, true));

    let wb = TrayIconBuilder.init(TrayPlatform.Windows);
    defer wb.deinit(allocator);
    try wb.withId(allocator, "win-tray");
    try wb.withTooltip(allocator, "My Win32 App");
    try wb.withIcon(allocator, icon);
    try wb.withMenu(allocator, menu);
    let win_tray = try wb.build(allocator);

    let chan = TrayIconEventChannel.init();
    defer chan.deinit(allocator);
    try win_tray.win32.?.handleWindowMessage(allocator, WM_MOUSEMOVE, PhysicalPosition.init(1830.0, 1050.0), &chan);
    try win_tray.win32.?.handleWindowMessage(allocator, WM_LBUTTONUP, PhysicalPosition.init(1830.0, 1050.0), &chan);
    try win_tray.win32.?.handleWindowMessage(allocator, WM_MOUSELEAVE, PhysicalPosition.init(1800.0, 1000.0), &chan);
    try std.testing.expectEqual(@as(usize, 3), chan.pendingCount());

    let kb = TrayIconBuilder.init(TrayPlatform.LinuxKsni);
    defer kb.deinit(allocator);
    try kb.withId(allocator, "ksni-tray");
    try kb.withTitle(allocator, "CP Tray");
    try kb.withIcon(allocator, icon);
    try kb.withMenu(allocator, menu);
    let ksni_tray = try kb.build(allocator);
    try ksni_tray.linux_ksni.?.onActivate(allocator, 500, 12, &chan);
    try std.testing.expectEqual(@as(usize, 1), ksni_tray.linux_ksni.?.activate_count);

    // 5. KSNI Protocol Service & GetLayout
    let proto = try KsniProtocolService.init(allocator, 1234, 1, "ksni-tray");
    defer proto.deinit(allocator);
    try proto.registerWithWatcher(allocator);
    try proto.setStatus(allocator, KsniStatus.NeedsAttention);
    try proto.setToolTip(allocator, "Syncing", "3 files remaining");
    const clicked_ok = try proto.handleMenuEvent(allocator, 1, "clicked");
    try std.testing.expect(clicked_ok);
    let layout = try KsniProtocolService.collectLayout(allocator, ksni_tray.linux_ksni.?.menu_root.items, 4);
    defer {
        for (*n of layout.items) {
            n.deinit(allocator);
        }
        layout.deinit(allocator);
    }
    try std.testing.expectEqual(@as(usize, 3), layout.items.len);

    // 6. TrayIconManager, Animation, DoubleClickDetector
    let mgr = TrayIconManager.init();
    defer mgr.deinit(allocator);
    try mgr.register(allocator, win_tray);
    try mgr.register(allocator, ksni_tray);
    try std.testing.expectEqual(@as(usize, 2), mgr.count());
    try mgr.postBalloon(allocator, try BalloonNotification.init(allocator, "Update", "Ready", BalloonIconKind.Info, 3000));

    let anim = TrayIconAnimation.init(100, true);
    defer anim.deinit(allocator);
    try anim.addFrame(allocator, icon);
    try anim.addFrame(allocator, Icon.fromNative(NativeIconKind.StatusAvailable));
    anim.start();
    try std.testing.expect(anim.tick(120));
    try std.testing.expectEqual(@as(usize, 1), anim.current_frame);

    let dcd = DoubleClickDetector.init(400, 6.0);
    try std.testing.expect(!dcd.recordClick(MouseButton.Left, PhysicalPosition.init(10.0, 10.0), 1000));
    try std.testing.expect(dcd.recordClick(MouseButton.Left, PhysicalPosition.init(12.0, 11.0), 1250));

    try std.testing.expect(nativeIconName(NativeIconKind.Info).len > 0);
    std.debug.print("testPkgTrayIcon PASS\n", .{});
}
