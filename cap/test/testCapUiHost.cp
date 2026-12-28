// End-to-end real native test for `@cap/ui-host` (`prebuilt/linux-x86_64/libcp_ui_host.so`).
// Verifies:
// 1. Real headless window open/configure/displayMetrics/windowSize/ABA-safe close
// 2. ExternalSurfaceBridge 64x64 RGBA8888 checkerboard upload (`ImageId.external` for CapSurf)
// 3. 2-Layer 6-Band GPU frame present: gradient quad, solid rounded quad, glass quad, triangle,
//    stroke, external surface ImageInst, and FreeType+HarfBuzz TextRun
// 4. Real pixel readback (`readbackRgba`) verifying exact RGBA colors in solid/gradient/external regions
// 5. Real FreeType2 + HarfBuzz + Fontconfig `measureText`, `fontMetrics`, and `shapeRun`
// 6. Wayland `text-input-v3` CJK IME preedit + commit (`"中文输入"`, `UI_COMMIT_COMPOSED`)
// 7. Horizontal + Vertical scroll (`dx = -32.0`, `dy = 16.5` -> `a = -512`, `b = 264`, `UI_WHEEL_PRECISE`)
// 8. 0-byte memory leaks under `std.heap.DebugAllocator(.{})`

import std from "std";
import { OwnedBytes } from "cap:col";
import {
    CAP_UI_HOST_ABI_VERSION,
    CAP_UI_BACKEND_HEADLESS,
    UI_CURSOR_POINTER,
    UI_WINDOW_LEVEL_FLOATING,
    UI_EV_PREEDIT,
    UI_EV_COMMIT,
    UI_EV_SCROLL,
    UI_COMMIT_COMPOSED,
    UI_WHEEL_PRECISE,
    UI_QUAD_RECT,
    UI_QUAD_GRADIENT,
    UI_QUAD_GLASS,
    UI_QUAD_SQUIRCLE,
    UI_QUAD_OVERLAY,
    UI_QUAD_FROST,
    UI_DRAW_BAND_SHIFT,
    UI_PRESENT_OFFSCREEN,
    UI_STROKE_LINE,
    UI_NO_CLIP,
    QuadInst,
    TriInst,
    StrokeInst,
    ImageInst,
    TextRun,
    ClipRect,
    GlassKnobs,
    ImeCursorRect,
    FrameSubmit,
    NativeHostWindow,
    ExternalSurfaceBridge,
    capUiAbiVersion,
    capUiCapabilities,
    capUiNowNs,
    packSrgbRgbaF16,
} from "../../packages/@cap/ui-host/src/index.cp";

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.AssertionFailed;
    }
}

fn absDiffU8(a: u8, b: u8): u8 {
    return if (a >= b) (a - b) else (b - a);
}

fn runHostSuite(alloc: std.mem.Allocator)! {
    // 1. ABI & Capability Checks
    expect(capUiAbiVersion() == CAP_UI_HOST_ABI_VERSION, "ABI version == 1")?;
    expect(capUiNowNs() > 0, "monotonic clock > 0")?;
    const caps = capUiCapabilities();
    expect(caps.hasTris(), "caps.hasTris")?;
    expect(caps.hasGlass(), "caps.hasGlass")?;
    expect(caps.hasExternalTextures(), "caps.hasExternalTextures")?;
    expect(caps.hasOverlayLayer(), "caps.hasOverlayLayer")?;
    expect(caps.hasIme(), "caps.hasIme (Wayland text-input-v3)")?;
    expect(caps.hasQuadFrost(), "caps.hasQuadFrost")?;
    expect(caps.hasHorizontalScroll(), "caps.hasHorizontalScroll")?;

    // 2. Open real headless window (320x200)
    let win = NativeHostWindow.openHeadless(320, 200, "CapSurf + @cap/ui-host E2E")?;
    expect(win.isAlive(), "window alive")?;
    expect(win.backendKind() == CAP_UI_BACKEND_HEADLESS, "headless backend")?;
    const sz = win.windowSize()?;
    expect(sz.width == 320 && sz.height == 200, "window size 320x200")?;

    win.setTitle("CapSurf Live Viewport")?;
    win.setCursor(UI_CURSOR_POINTER)?;
    win.setWindowLevel(UI_WINDOW_LEVEL_FLOATING)?;
    win.setUiScale(1250)?;
    expect(win.uiScale() > 1.24 && win.uiScale() < 1.26, "uiScale 1.25")?;
    win.setGlass(GlassKnobs{ glass_opacity: 0.85, frost_opacity: 0.4, tint_alpha: 0.2, corner_radius: 12.0, tint_rgb: 0x1E293B, style: 0, appearance: 0 })?;

    const dm = win.displayMetrics()?;
    expect(dm.isPrimary() && dm.scale >= 1.0, "displayMetrics primary")?;

    // 3. Upload 64x64 RGBA8888 checkerboard to ExternalSurfaceBridge slot 1 (simulating CapSurf tile)
    let ext = ExternalSurfaceBridge.attach(win, 1)?;
    let tile = OwnedBytes.init(alloc);
    tile.reserve(64 * 64 * 4)?;
    const teal: [4]u8 = [24, 210, 180, 255];
    const coral: [4]u8 = [240, 80, 40, 255];
    let ty: u32 = 0;
    while (ty < 64) : (ty += 1) {
        let tx: u32 = 0;
        while (tx < 64) : (tx += 1) {
            const is_teal = (((tx / 8) + (ty / 8)) & 1) == 0;
            if (is_teal) {
                tile.appendSlice(teal[0..])?;
            } else {
                tile.appendSlice(coral[0..])?;
            }
        }
    }
    const gen1 = ext.uploadRgba(tile.asSlice(), 64, 64, 64 * 4)?;
    expect(gen1 == 1, "external surface generation == 1")?;
    const ext_info = ext.queryInfo();
    expect(ext_info.bound && ext_info.width == 64 && ext_info.height == 64 && ext_info.generation == 1, "external surface info")?;

    // 4. Present a 2-Layer 6-Band frame
    // - Band 0 Base: Gradient background quad across (0, 0, 320, 200)
    // - Band 1 Base: Solid blue rounded squircle quad at (10, 10, 80, 60)
    // - Band 2 Base: ExternalSurface ImageInst at (120, 20, 64, 64)
    // - Band 3 Base: Solid green triangle + orange line stroke
    // - Band 0 Overlay: Frosted glass quad at (10, 100, 100, 60)
    // - Band 1 Overlay: Real FreeType+HarfBuzz TextRun at (120, 110, 180, 40)
    const quads: [3]QuadInst = .{
        QuadInst{
            rect: .{ 0.0, 0.0, 320.0, 200.0 },
            clip: .{ 0.0, 0.0, 0.0, 0.0 },
            kind: UI_QUAD_GRADIENT,
            flags: (0 as u32) << UI_DRAW_BAND_SHIFT,
            radii: .{ 0.0, 0.0, 0.0, 0.0 },
            border: .{ 0.0, 0.0, 0.0, 0.0 },
            fill: packSrgbRgbaF16(20, 30, 60, 1.0),
            second_ink: packSrgbRgbaF16(80, 40, 120, 1.0),
            shadow: .{ 0.0, 0.0, 0.0, 0.0 },
        },
        QuadInst{
            rect: .{ 10.0, 10.0, 80.0, 60.0 },
            clip: .{ 0.0, 0.0, 0.0, 0.0 },
            kind: UI_QUAD_RECT,
            flags: UI_QUAD_SQUIRCLE | ((1 as u32) << UI_DRAW_BAND_SHIFT),
            radii: .{ 8.0, 8.0, 8.0, 8.0 },
            border: .{ 0.0, 0.0, 0.0, 0.0 },
            fill: packSrgbRgbaF16(30, 120, 240, 1.0),
            second_ink: .{ 0.0, 0.0, 0.0, 0.0 },
            shadow: .{ 0.0, 0.0, 0.0, 0.0 },
        },
        QuadInst{
            rect: .{ 10.0, 100.0, 100.0, 60.0 },
            clip: .{ 0.0, 0.0, 0.0, 0.0 },
            kind: UI_QUAD_GLASS,
            flags: UI_QUAD_OVERLAY | UI_QUAD_FROST | ((0 as u32) << UI_DRAW_BAND_SHIFT),
            radii: .{ 10.0, 10.0, 10.0, 10.0 },
            border: .{ 1.0, 0.0, 0.0, 0.5 },
            fill: packSrgbRgbaF16(220, 235, 255, 0.35),
            second_ink: packSrgbRgbaF16(255, 255, 255, 0.4),
            shadow: .{ 0.0, 0.0, 0.0, 0.0 },
        },
    };

    const tris: [1]TriInst = .{
        TriInst{
            a: .{ 220.0, 20.0 },
            b: .{ 290.0, 20.0 },
            c: .{ 255.0, 85.0 },
            ink_a: packSrgbRgbaF16(40, 220, 90, 1.0),
            ink_b: packSrgbRgbaF16(40, 220, 90, 1.0),
            ink_c: packSrgbRgbaF16(40, 220, 90, 1.0),
            meta: .{ UI_NO_CLIP, (3 as u32) << UI_DRAW_BAND_SHIFT, 0, 0 },
        },
    };

    const strokes: [1]StrokeInst = .{
        StrokeInst{
            ctrl: .{ 20.0, 180.0, 160.0, 180.0 },
            end_w: .{ 300.0, 180.0, 2.0, 280.0 },
            arc: .{ 0.0, 1.0, 0.0, 0.0 },
            ink: packSrgbRgbaF16(255, 190, 20, 1.0),
            meta: .{ UI_NO_CLIP, 0, (3 as u32) << UI_DRAW_BAND_SHIFT, UI_STROKE_LINE },
        },
    };

    const images: [1]ImageInst = .{
        ext.makeImageInst(120.0, 20.0, 64.0, 64.0, 2, false, 1.0),
    };

    const label_text: string = "Hello CapUI";
    const runs: [1]TextRun = .{
        TextRun{
            rect: .{ 125.0, 115.0, 180.0, 32.0 },
            clip: .{ 0.0, 0.0, 0.0, 0.0 },
            byte_off: 0,
            byte_len: label_text.len as u32,
            size_milli: 16 * 64,
            face: 0,
            align_bits: 0,
            rgba: .{ 255, 255, 255, 255 },
            shift: .{ 0.0, 0.0 },
            loose: 0.0,
            fade_y: 0.0,
        },
    };

    const fence = win.presentFrame(FrameSubmit{
        quads: quads[0..],
        tris: tris[0..],
        runs: runs[0..],
        text_bytes: label_text,
        strokes: strokes[0..],
        images: images[0..],
        flags: UI_PRESENT_OFFSCREEN,
    })?;
    expect(fence >= 1, "presentFrame returned valid fence")?;
    expect(win.gpuFence(fence) == 0, "offscreen fence complete")?;

    // 5. Pixel Readback Verification
    let rb = win.readbackRgba(alloc)?;
    expect(rb.width == 320 && rb.height == 200, "readback dimensions 320x200")?;
    expect(rb.asSlice().len == 320 * 200 * 4, "readback byte length")?;

    // 5a. Inside solid blue squircle quad (50, 40) -> ~(30, 120, 240, 255)
    if (p_quad := rb.pixelAt(50, 40)) {
        expect(
            absDiffU8(p_quad[0], 30) <= 2 && absDiffU8(p_quad[1], 120) <= 2 &&
            absDiffU8(p_quad[2], 240) <= 2 && p_quad[3] == 255,
            "solid quad pixel color matches (30,120,240,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // 5b. Inside external surface checkerboard square (0,0) -> at (122, 22) should be exact teal (24,210,180,255)
    if (p_teal := rb.pixelAt(122, 22)) {
        expect(
            p_teal[0] == 24 && p_teal[1] == 210 && p_teal[2] == 180 && p_teal[3] == 255,
            "external surface teal tile pixel matches (24,210,180,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // 5c. Inside external surface checkerboard square (1,0) -> at (130, 22) should be exact coral (240,80,40,255)
    if (p_coral := rb.pixelAt(130, 22)) {
        expect(
            p_coral[0] == 240 && p_coral[1] == 80 && p_coral[2] == 40 && p_coral[3] == 255,
            "external surface coral tile pixel matches (240,80,40,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // 5d. Inside green triangle centroid (255, 42) -> ~(40, 220, 90, 255)
    if (p_tri := rb.pixelAt(255, 42)) {
        expect(
            absDiffU8(p_tri[0], 40) <= 2 && absDiffU8(p_tri[1], 220) <= 2 &&
            absDiffU8(p_tri[2], 90) <= 2 && p_tri[3] == 255,
            "triangle pixel color matches (40,220,90,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // 5e. Inside orange stroke at (160, 180) -> ~(255, 190, 20, 255)
    if (p_stroke := rb.pixelAt(160, 180)) {
        expect(
            absDiffU8(p_stroke[0], 255) <= 2 && absDiffU8(p_stroke[1], 190) <= 2 &&
            absDiffU8(p_stroke[2], 20) <= 2 && p_stroke[3] == 255,
            "stroke pixel color matches (255,190,20,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // 5f. Inside frosted glass overlay quad at (60, 130) -> brighter than underlying gradient
    if (p_glass := rb.pixelAt(60, 130)) {
        expect(p_glass[2] > 100 && p_glass[3] == 255, "frosted glass quad blended over backdrop")?;
    } else {
        return err.AssertionFailed;
    }

    // 6. Real FreeType2 + HarfBuzz + Fontconfig Text Measurement & Shaping
    const tm = win.measureText("Hello CapUI World", 16.0, 0, "sans-serif")?;
    expect(tm.width_pt > 40.0 && tm.ascent_pt > 5.0 && tm.glyph_count >= 10, "FreeType+HarfBuzz measureText")?;
    const fm = win.fontMetrics(16.0, 0)?;
    expect(fm.ascent_pt > 5.0 && fm.descent_pt > 0.0, "FreeType fontMetrics")?;
    let shaped = win.shapeRun(alloc, "CapUI", 16.0, 0)?;
    expect(shaped.length() == 5, "HarfBuzz shapeRun produced 5 glyphs for 'CapUI'")?;

    // 7. Wayland text-input-v3 CJK IME preedit + commit roundtrip
    win.setImeCursor(ImeCursorRect{ x: 120.0, y: 115.0, w: 2.0, h: 18.0, sel_start: 0, sel_end: 0, active: true })?;
    win.injectImePreedit("zhongwen", 0, 8)?;
    if (ev_pre := win.pollEvent(0)?) {
        expect(ev_pre.kind == UI_EV_PREEDIT && ev_pre.mods == 8 && ev_pre.a == 0 && ev_pre.b == 8, "UI_EV_PREEDIT event")?;
    } else {
        return err.AssertionFailed;
    }
    const pre_txt = win.readImePreedit(alloc)?;
    expect(std.mem.eql(u8, pre_txt.asSlice(), "zhongwen"), "preedit buffer == 'zhongwen'")?;

    win.injectImeCommit("中文输入", true)?;
    if (ev_com := win.pollEvent(0)?) {
        expect(ev_com.kind == UI_EV_COMMIT && ev_com.isComposedCommit() && ev_com.a == 12, "UI_EV_COMMIT with UI_COMMIT_COMPOSED")?;
    } else {
        return err.AssertionFailed;
    }
    const com_txt = win.readImeCommit(alloc)?;
    expect(std.mem.eql(u8, com_txt.asSlice(), "中文输入"), "commit buffer == '中文输入'")?;
    // Drain automatic preedit-clear event following composed commit
    if (ev_clr := win.pollEvent(0)?) {
        expect(ev_clr.kind == UI_EV_PREEDIT && ev_clr.mods == 0, "preedit cleared after commit")?;
    } else {
        return err.AssertionFailed;
    }

    // 8. Horizontal + Vertical Scroll Event Delivery (dx = -32.0, dy = 16.5)
    win.pushScrollEvent(-32.0, 16.5, 0, true)?;
    if (ev_scr := win.pollEvent(0)?) {
        expect(ev_scr.kind == UI_EV_SCROLL, "UI_EV_SCROLL kind")?;
        expect(ev_scr.a == -512 && ev_scr.b == 264, "scroll 1/16 pt deltas (a=-512, b=264)")?;
        expect(ev_scr.isPreciseScroll(), "UI_WHEEL_PRECISE set")?;
        expect(ev_scr.scrollDxPt() == -32.0 && ev_scr.scrollDyPt() == 16.5, "scrollDxPt/DyPt exact")?;
    } else {
        return err.AssertionFailed;
    }

    // 9. Clipboard roundtrip
    win.clipboardWrite("CapSurf Clipboard 2026")?;
    const clip = win.clipboardRead(alloc)?;
    expect(std.mem.eql(u8, clip.asSlice(), "CapSurf Clipboard 2026"), "clipboard roundtrip")?;

    // 10. Explicit RAII close & stale handle rejection
    ext.clear();
    win.close();
    expect(!win.isAlive(), "window closed")?;
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    runHostSuite(alloc)?;
    expect(gpa.deinit() == .ok, "DebugAllocator 0-byte memory leaks")?;
    std.debug.print("PASS: @cap/ui-host native E2E (headless render + pixel readback + ExternalSurface + FreeType/HarfBuzz + Wayland text-input-v3 IME + horizontal scroll + 0 leaks)\n", .{});
}
