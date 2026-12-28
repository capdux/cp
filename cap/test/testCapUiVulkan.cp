// End-to-end real Vulkan 1.3 + SPIR-V Hardware GPU Rendering test for `@cap/ui-host`.
// Verifies:
// 1. Real Vulkan 1.3 device enumeration & activation (`isVulkanActive() == true`, `hasVulkanGpu() == true`)
// 2. Real GPU device name telemetry (`gpuDeviceName(alloc)`)
// 3. Real Vulkan `quad.vert` + `quad.frag` SPIR-V SDF rounded rectangle rendering (solid + border + corner SDF)
// 4. Real Vulkan `image.vert` + `image.frag` SPIR-V `sampler2D` external surface rendering (`ImageId.external`)
// 5. Real `vkCmdCopyImageToBuffer` GPU pixel readback verifying:
//    (a) background clear region,
//    (b) inside Vulkan-rendered bright red/orange rounded quad,
//    (c) outside rounded corner (background preserved & transparent alpha == 0 on HUD surface, proving SDF rounding),
//    (d) inside Vulkan-rendered 64x64 cyan/green `ImageId.external` texture region
// 6. 0-byte memory leaks under `std.heap.DebugAllocator(.{})`

import std from "std";
import { OwnedBytes } from "cap:col";
import {
    UI_WINDOW_OVERLAY_HUD,
    UI_WINDOW_HEADLESS_DAEMON,
    UI_QUAD_RECT,
    UI_DRAW_BAND_SHIFT,
    UI_PRESENT_OFFSCREEN,
    QuadInst,
    ImageInst,
    FrameSubmit,
    NativeHostWindow,
    ExternalSurfaceBridge,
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

fn runVulkanSuite(alloc: std.mem.Allocator)! {
    // 1. Open real headless window (320x200) and verify Vulkan 1.3 + SPIR-V is active
    let win = NativeHostWindow.openHeadless(320, 200, "CapUI Vulkan 1.3 SPIR-V Test")?;
    expect(win.isAlive(), "window is alive")?;
    expect(win.isVulkanActive(), "Vulkan 1.3 pipeline is active")?;
    expect(win.backendCapabilities().hasVulkanGpu(), "backendCapabilities().hasVulkanGpu() == true")?;

    const dev_name = win.gpuDeviceName(alloc)?;
    expect(dev_name.length() > 0, "gpuDeviceName is non-empty")?;
    std.debug.print("[vulkan] Active GPU device: {s}\n", .{dev_name.asSlice()});

    // 2. Upload 64x64 cyan/green RGBA8888 tile to ExternalSurfaceBridge slot 1 (`ImageId.external`)
    let ext = ExternalSurfaceBridge.attach(win, 1)?;
    let tile = OwnedBytes.init(alloc);
    tile.reserve(64 * 64 * 4)?;
    const cyan: [4]u8 = [16, 224, 210, 255];
    const green: [4]u8 = [32, 235, 96, 255];
    let ty: u32 = 0;
    while (ty < 64) : (ty += 1) {
        let tx: u32 = 0;
        while (tx < 64) : (tx += 1) {
            const is_cyan = (((tx / 16) + (ty / 16)) & 1) == 0;
            if (is_cyan) {
                tile.appendSlice(cyan[0..])?;
            } else {
                tile.appendSlice(green[0..])?;
            }
        }
    }
    const gen = ext.uploadRgba(tile.asSlice(), 64, 64, 64 * 4)?;
    expect(gen == 1, "external surface generation == 1")?;

    // 3. Render bright red/orange rounded quad (20, 20, 100, 80) with corner radius 24
    //    AND 64x64 external surface image at (180, 40, 64, 64) via real Vulkan SPIR-V pipelines
    const quads: [1]QuadInst = .{
        QuadInst{
            rect: .{ 20.0, 20.0, 100.0, 80.0 },
            clip: .{ 0.0, 0.0, 0.0, 0.0 },
            kind: UI_QUAD_RECT,
            flags: (0 as u32) << UI_DRAW_BAND_SHIFT,
            radii: .{ 24.0, 24.0, 24.0, 24.0 },
            border: .{ 0.0, 0.0, 0.0, 0.0 },
            fill: packSrgbRgbaF16(245, 90, 30, 1.0),
            second_ink: .{ 0.0, 0.0, 0.0, 0.0 },
            shadow: .{ 0.0, 0.0, 0.0, 0.0 },
        },
    };
    const images: [1]ImageInst = .{
        ext.makeImageInst(180.0, 40.0, 64.0, 64.0, 1, false, 1.0),
    };

    const fence = win.presentFrame(FrameSubmit{
        quads: quads[0..],
        images: images[0..],
        flags: UI_PRESENT_OFFSCREEN,
    })?;
    expect(fence >= 1, "Vulkan presentFrame returned valid fence")?;

    // 4. Read back real GPU-rendered RGBA8888 pixels
    let rb = win.readbackRgba(alloc)?;
    expect(rb.width == 320 && rb.height == 200, "readback dimensions 320x200")?;

    // (a) Background clear region at (5, 5) -> dark clear (20, 20, 24, 255)
    if (p_bg := rb.pixelAt(5, 5)) {
        expect(
            p_bg[0] == 20 && p_bg[1] == 20 && p_bg[2] == 24 && p_bg[3] == 255,
            "(a) background clear region matches (20,20,24,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // (b) Inside Vulkan-rendered bright red/orange rounded quad at (70, 60) -> ~(245, 90, 30, 255)
    if (p_quad := rb.pixelAt(70, 60)) {
        expect(
            absDiffU8(p_quad[0], 245) <= 2 && absDiffU8(p_quad[1], 90) <= 2 &&
            absDiffU8(p_quad[2], 30) <= 2 && p_quad[3] == 255,
            "(b) inside Vulkan rounded quad matches bright red/orange (245,90,30,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // (c1) Outside rounded corner at (21, 21) (inside rect bbox [20..120, 20..100], outside r=24 arc)
    if (p_corner := rb.pixelAt(21, 21)) {
        expect(
            p_corner[0] == 20 && p_corner[1] == 20 && p_corner[2] == 24 && p_corner[3] == 255,
            "(c1) outside rounded corner discarded by SDF shader (preserves clear background)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // (d) Inside Vulkan-rendered ImageId.external texture region:
    //     square (0,0) -> (184, 44) = exact cyan (16, 224, 210, 255)
    //     square (1,0) -> (200, 44) = exact green (32, 235, 96, 255)
    if (p_cyan := rb.pixelAt(184, 44)) {
        expect(
            p_cyan[0] == 16 && p_cyan[1] == 224 && p_cyan[2] == 210 && p_cyan[3] == 255,
            "(d1) ImageId.external cyan tile matches (16,224,210,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }
    if (p_green := rb.pixelAt(200, 44)) {
        expect(
            p_green[0] == 32 && p_green[1] == 235 && p_green[2] == 96 && p_green[3] == 255,
            "(d2) ImageId.external green tile matches (32,235,96,255)"
        )?;
    } else {
        return err.AssertionFailed;
    }

    // (c2) Verify transparent alpha == 0 outside rounded corner on transparent HUD surface
    let hud = NativeHostWindow.open(160, 120, "CapUI Vulkan Transparent Corner Test", UI_WINDOW_OVERLAY_HUD | UI_WINDOW_HEADLESS_DAEMON)?;
    expect(hud.isVulkanActive(), "HUD window has Vulkan active")?;
    * = hud.presentFrame(FrameSubmit{
        quads: quads[0..],
        flags: UI_PRESENT_OFFSCREEN,
    })?;
    let rb_hud = hud.readbackRgba(alloc)?;
    if (p_trans := rb_hud.pixelAt(21, 21)) {
        expect(p_trans[3] == 0, "(c2) transparent alpha == 0 outside rounded corner (proving SDF rounding)")?;
    } else {
        return err.AssertionFailed;
    }
    if (p_opaque := rb_hud.pixelAt(70, 60)) {
        expect(
            absDiffU8(p_opaque[0], 245) <= 2 && absDiffU8(p_opaque[1], 90) <= 2 &&
            absDiffU8(p_opaque[2], 30) <= 2 && p_opaque[3] == 255,
            "(c2) opaque interior inside HUD rounded quad"
        )?;
    } else {
        return err.AssertionFailed;
    }

    hud.close();
    ext.clear();
    win.close();
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    runVulkanSuite(alloc)?;
    expect(gpa.deinit() == .ok, "DebugAllocator 0-byte memory leaks")?;
    std.debug.print("PASS: testCapUiVulkan (Vulkan 1.3 + SPIR-V quad/image pipelines + SDF corner rounding + ExternalSurface GPU texture + 0 leaks)\n", .{});
}
