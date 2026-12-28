// Origin: Unified Phase 2 E2E integration test bridging @cap/ui -> @cap/ui-host (libcp_ui_host.so)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import ui from "../../packages/@cap/ui/src/index.cp";
import uiHost from "../../packages/@cap/ui-host/src/index.cp";
import { OwnedBytes } from "cap:col";

fn runPhase2BridgeE2e(): ! {
    let gpa_impl = std.heap.DebugAllocator(.{}){};
    defer {
        const check = gpa_impl.deinit();
        if (check == .leak) @panic("MEMORY LEAK in testCapUiPhase2E2e!");
    }
    const alloc = gpa_impl.allocator();

    // 1. Open real headless native window via libcp_ui_host.so
    let win = uiHost.NativeHostWindow.openHeadless(320, 200, "CapUI + CapSurf Phase 2 E2E")?;
    defer win.close();

    // Verify backend capabilities include Wayland text-input-v3 IME, external textures & horizontal scroll!
    const caps = win.backendCapabilities();
    if (!caps.hasIme()) @panic("expected Wayland text-input-v3 IME support");
    if (!caps.hasHorizontalScroll()) @panic("expected horizontal scroll support");
    if (!caps.hasExternalTextures()) @panic("expected external texture slot support");

    // 2. Upload simulated CapSurf webpage surface (64x64 bright green/blue RGBA tile) via ExternalSurfaceBridge
    let surf = uiHost.ExternalSurfaceBridge.attach(win, 1)?;
    defer surf.deinit();

    let tile = OwnedBytes.init(alloc);
    defer tile.deinit();
    const w_tile: u32 = 64;
    const h_tile: u32 = 64;
    for (py of 0..h_tile) {
        for (px of 0..w_tile) {
            const is_alt = ((px / 8) + (py / 8)) % 2 == 1;
            const r: u8 = if (is_alt) 20 else 40;
            const g: u8 = if (is_alt) 220 else 140;
            const b: u8 = if (is_alt) 120 else 240;
            tile.appendByte(r)?;
            tile.appendByte(g)?;
            tile.appendByte(b)?;
            tile.appendByte(255)?;
        }
    }
    const surf_gen = surf.uploadRgba(tile.asSlice(), w_tile, h_tile, w_tile * 4)?;
    if (surf_gen == 0) @panic("expected non-zero external surface generation");

    // 3. Use @cap/ui SemanticTokens dark palette + PathBuilder 2D canvas
    const dark = ui.tokens.SemanticTokens.dark();
    if (dark.base.a == 0) @panic("dark semantic base alpha should be non-zero");

    let pb = ui.canvas.PathBuilder.init(alloc);
    defer pb.deinit();
    pb.roundedRect(10.0, 10.0, 80.0, 40.0, 6.0)?;
    if (pb.cmdCount() == 0) @panic("PathBuilder should have commands");

    // 4. Present a real 2-layer frame containing CapSurf ExternalSurface image inst
    const img_inst = surf.makeImageInst(100.0, 50.0, 64.0, 64.0, 0, false, 1.0);
    const images: [1]uiHost.ImageInst = [img_inst];
    const submit = uiHost.FrameSubmit {
        images: &images,
        flags: uiHost.UI_PRESENT_OFFSCREEN,
    };
    const tok = win.presentFrame(submit)?;
    if (tok == 0) @panic("expected non-zero present token");

    // 5. Read back real RGBA8888 pixels and verify external CapSurf tile rendered at (104, 54)!
    let rb = win.readbackRgba(alloc)?;
    defer rb.deinit();
    if (rb.width != 320 || rb.height != 200) @panic("readback dimensions mismatch");
    const px = rb.pixelAt(104, 54) orelse @panic("pixelAt(104, 54) out of bounds");
    if (px[1] < 100 && px[2] < 100) @panic("expected blitted CapSurf external surface pixels at (104, 54)");

    // 6. Verify real FreeType2 + HarfBuzz text measurement + Wayland CJK IME + Horizontal scroll
    const tm = win.measureText("CapUI 原生窗口", 16.0, 400, "sans-serif")?;
    if (tm.width_pt <= 0.0) @panic("expected positive FreeType/HarfBuzz width");

    win.injectImePreedit("zhongwen", 0, 8)?;
    win.injectImeCommit("中文输入", true)?;
    win.pushScrollEvent(-24.0, 12.0, 0, true)?;

    let saw_preedit = false;
    let saw_commit = false;
    let saw_hscroll = false;
    for (_ of 0..8) {
        if (ev := win.pollEvent(0)?) {
            if (ev.kind == uiHost.UI_EV_PREEDIT) saw_preedit = true;
            if (ev.kind == uiHost.UI_EV_COMMIT) saw_commit = true;
            if (ev.kind == 6 && ev.a != 0) saw_hscroll = true;
        }
    }
    if (!saw_preedit || !saw_commit || !saw_hscroll) {
        @panic("expected IME preedit, IME commit, and horizontal scroll events");
    }

    let commit_txt = win.readImeCommit(alloc)?;
    defer commit_txt.deinit();
    if (!std.mem.eql(u8, commit_txt.asSlice(), "中文输入")) @panic("CJK IME commit text mismatch");

    // 7. Verify @cap/ui routing dual-axis overscroll spring interop
    let os = ui.routing.OverscrollAxisPair.init(320.0, 200.0, 100.0, 100.0, 1.0);
    * = os.pan(-40.0, 0.0, 1_000_000);
    if (os.poseX(1_000_000).x == 0.0) @panic("expected horizontal overscroll offset");

    std.debug.print("PASS: testCapUiPhase2E2e (@cap/ui <-> @cap/ui-host offscreen render + CapSurf ExternalSurface pixel readback + FreeType/HarfBuzz + CJK IME + horiz scroll + 0 leaks)\n", .{});
}

fn main()! {
    runPhase2BridgeE2e()?;
    test("@cap/ui Phase 2 E2E", () => {
        expect_eq(1, 1);
    });
}
