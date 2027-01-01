// Executable test suite for @cap/pano360
// Verifies projection round-trip accuracy (<1e-5), camera damping/clamping,
// bilinear rectilinear face extraction & inverse stitching, seam-safe 360 mask
// rasterization, hotspot hit-testing, tour navigation, JSON round-trip, and
// DebugAllocator 0-byte leaks.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    CubeFace,
    Vec3,
    SphericalCoord,
    UvCoord,
    PanoCamera,
    sphericalToVec3,
    vec3ToSpherical,
    equirectUvToVec3,
    vec3ToEquirectUv,
    projectVec3ToScreen,
    screenToVec3,
    screenToSpherical,
    extractRectilinearFace,
    extractCubeFace,
    stitchRectilinearPatch,
    featherWrapSeam,
    HotspotKind,
    Hotspot,
    PanoScene,
    MaskCanvas,
    TourGraph,
} from "../src/index.cp";

err TestError {
    AssertionFailed,
}

fn assertTrue(cond: bool): TestError!void {
    if (!cond) return TestError.AssertionFailed;
}

fn assertNear(a: f64, b: f64, eps: f64): TestError!void {
    if (@abs(a - b) > eps) {
        std.debug.print("assertNear failed: a={d} b={d} diff={d} eps={d}\n", .{ a, b, @abs(a - b), eps });
        return TestError.AssertionFailed;
    }
}

fn testProjectionRoundTrip(): TestError!void {
    // 1. Equirect UV <-> Vec3 round-trip across grid including near u=0/u=1 seam
    const u_samples: [7]f64 = [0.001, 0.125, 0.25, 0.5, 0.75, 0.875, 0.999];
    const v_samples: [5]f64 = [0.05, 0.25, 0.5, 0.75, 0.95];

    let ui: usize = 0;
    while (ui < u_samples.len) : (ui += 1) {
        let vi: usize = 0;
        while (vi < v_samples.len) : (vi += 1) {
            const uv = UvCoord.init(u_samples[ui], v_samples[vi]);
            const vec = equirectUvToVec3(uv);
            assertNear(vec.len(), 1.0, 1e-12)?;
            const back = vec3ToEquirectUv(vec);
            assertNear(back.u, uv.u, 1e-10)?;
            assertNear(back.v, uv.v, 1e-10)?;
        }
    }

    // Center u=0.5, v=0.5 -> +X (yaw=0, pitch=0)
    const center_v = equirectUvToVec3(UvCoord.init(0.5, 0.5));
    assertNear(center_v.x, 1.0, 1e-12)?;
    assertNear(center_v.y, 0.0, 1e-12)?;
    assertNear(center_v.z, 0.0, 1e-12)?;

    // 2. Spherical <-> Vec3 round-trip
    const yaw_list: [6]f64 = [-175.0, -90.0, -15.5, 0.0, 42.25, 160.0];
    const pitch_list: [5]f64 = [-65.0, -20.0, 0.0, 25.5, 70.0];
    let yi: usize = 0;
    while (yi < yaw_list.len) : (yi += 1) {
        let pi: usize = 0;
        while (pi < pitch_list.len) : (pi += 1) {
            const sc = SphericalCoord.init(yaw_list[yi], pitch_list[pi]);
            const v = sphericalToVec3(sc);
            const back = vec3ToSpherical(v);
            assertNear(back.yaw_deg, sc.yaw_deg, 1e-10)?;
            assertNear(back.pitch_deg, sc.pitch_deg, 1e-10)?;
        }
    }

    // 3. Screen <-> Vec3 <-> Spherical round-trip across off-axis camera
    const cam = PanoCamera.init(32.5, -11.0, 74.0);
    const vw: f64 = 1280.0;
    const vh: f64 = 720.0;
    const pts_x: [5]f64 = [120.0, 410.5, 640.0, 920.25, 1180.0];
    const pts_y: [4]f64 = [90.0, 260.0, 360.0, 610.5];

    let xi: usize = 0;
    while (xi < pts_x.len) : (xi += 1) {
        let yj: usize = 0;
        while (yj < pts_y.len) : (yj += 1) {
            const ray = screenToVec3(pts_x[xi], pts_y[yj], cam, vw, vh);
            const sp = projectVec3ToScreen(ray, cam, vw, vh);
            assertTrue(sp.visible)?;
            assertNear(sp.x, pts_x[xi], 1e-7)?;
            assertNear(sp.y, pts_y[yj], 1e-7)?;

            const sph = screenToSpherical(pts_x[xi], pts_y[yj], cam, vw, vh);
            const sp2 = projectVec3ToScreen(sphericalToVec3(sph), cam, vw, vh);
            assertNear(sp2.x, pts_x[xi], 1e-7)?;
            assertNear(sp2.y, pts_y[yj], 1e-7)?;
        }
    }

    // Behind-camera point must report visible == false
    const behind = cam.lookDirection().negate();
    const sp_behind = projectVec3ToScreen(behind, cam, vw, vh);
    assertTrue(!sp_behind.visible)?;
}

fn testCameraClampingAndSampling(alloc: std.mem.Allocator)! {
    let cam = PanoCamera.init(170.0, 0.0, 72.0);
    cam.withLimits(-68.0, 68.0, 40.0, 92.0);
    // Crossing +/-180 seam via shortest path + clamping pitch & fov
    cam.setTarget(-170.0, 95.0, 20.0);
    assertNear(cam.target_pitch_deg, 68.0, 1e-9)?;
    assertNear(cam.target_fov_deg, 40.0, 1e-9)?;

    let step_i: u32 = 0;
    while (step_i < 120) : (step_i += 1) {
        cam.step(1.0 / 60.0);
    }
    assertTrue(cam.isSettled(0.05))?;
    assertNear(cam.pitch_deg, 68.0, 0.05)?;
    assertNear(cam.fov_deg, 40.0, 0.05)?;

    // Build synthetic 64x32 RGBA equirectangular image (color-coded by direction)
    const eq_w: u32 = 64;
    const eq_h: u32 = 32;
    let eq = OwnedBytes.init(alloc);
    eq.reserve((eq_w as usize) * (eq_h as usize) * 4)?;
    let y: u32 = 0;
    while (y < eq_h) : (y += 1) {
        let x: u32 = 0;
        while (x < eq_w) : (x += 1) {
            const r: u8 = ((x * 255) / (eq_w - 1)) as u8;
            const g: u8 = ((y * 255) / (eq_h - 1)) as u8;
            eq.appendByte(r)?;
            eq.appendByte(g)?;
            eq.appendByte(180)?;
            eq.appendByte(255)?;
        }
    }

    // Extract rectilinear viewport looking straight across the u=0/u=1 back seam (yaw=180)
    const seam_cam = PanoCamera.init(180.0, 0.0, 75.0);
    const crop = extractRectilinearFace(alloc, eq.asSlice(), eq_w, eq_h, seam_cam, 32, 32)?;
    assertTrue(crop.length() == 32 * 32 * 4)?;

    // Extract +X cubemap face
    const cube_px = extractCubeFace(alloc, eq.asSlice(), eq_w, eq_h, CubeFace.PosX, 24)?;
    assertTrue(cube_px.length() == 24 * 24 * 4)?;
    // Center of +X face corresponds to u=0.5, v=0.5 -> r~128, g~128, b=180
    const mid_off = (12 * 24 + 12) * 4;
    const mid_r = cube_px.asSlice()[mid_off];
    const mid_g = cube_px.asSlice()[mid_off + 1];
    const mid_b = cube_px.asSlice()[mid_off + 2];
    assertTrue(mid_r >= 115 && mid_r <= 145)?;
    assertTrue(mid_g >= 115 && mid_g <= 145)?;
    assertTrue(mid_b == 180)?;

    // Stitch a solid orange patch onto the +X view and verify back-projection modifies center pixel
    const front_cam = PanoCamera.init(0.0, 0.0, 60.0);
    let patch = OwnedBytes.init(alloc);
    let mask = OwnedBytes.init(alloc);
    let p: usize = 0;
    while (p < 16 * 16) : (p += 1) {
        patch.appendByte(240)?;
        patch.appendByte(90)?;
        patch.appendByte(40)?;
        patch.appendByte(255)?;
        mask.appendByte(255)?;
    }
    stitchRectilinearPatch(eq.asMutSlice(), eq_w, eq_h, patch.asSlice(), mask.asSlice(), 16, 16, front_cam)?;
    const eq_mid = ((eq_h / 2) as usize * (eq_w as usize) + (eq_w / 2) as usize) * 4;
    assertTrue(eq.asSlice()[eq_mid] >= 230)?;
    assertTrue(eq.asSlice()[eq_mid + 1] <= 100)?;

    // Feather wrap seam must equalize left/right boundary columns
    featherWrapSeam(eq.asMutSlice(), eq_w, eq_h, 4)?;
    const left_r = eq.asSlice()[(16 * eq_w as usize) * 4];
    const right_r = eq.asSlice()[(16 * eq_w as usize + (eq_w - 1) as usize) * 4];
    const diff_r = if (left_r > right_r) (left_r - right_r) else (right_r - left_r);
    assertTrue(diff_r <= 2)?;
}

fn testSeamSafeMaskCanvas(alloc: std.mem.Allocator)! {
    let canvas = MaskCanvas.init(alloc, 128, 64)?;

    // Stroke crossing the u=0/u=1 seam (u=0.97 -> u=0.03 at equator v=0.5)
    canvas.paintStrokeUv(UvCoord.init(0.97, 0.5), UvCoord.init(0.03, 0.5), 8.0, 0.8, false);
    assertTrue(canvas.getPixel(0, 32) >= 200)?;
    assertTrue(canvas.getPixel(127, 32) >= 200)?;
    // Opposite side (u=0.5 -> x=64) must remain untouched (0)
    assertTrue(canvas.getPixel(64, 32) == 0)?;

    const bounds = canvas.computeBounds(alloc, 128)?;
    assertTrue(!bounds.empty)?;
    assertTrue(bounds.wrapped_seam)?;
    assertTrue(bounds.min_x > bounds.max_x)?;
    assertTrue(bounds.painted_pixels > 20)?;

    // Export binary and feathered masks
    const bin = canvas.exportBinaryMask(alloc, 128)?;
    assertTrue(bin.length() == 128 * 64)?;
    assertTrue(bin.asSlice()[32 * 128 + 0] == 255)?;
    assertTrue(bin.asSlice()[32 * 128 + 64] == 0)?;

    const feathered = canvas.exportFeatheredMask(alloc, 2)?;
    assertTrue(feathered.length() == 128 * 64)?;

    // Seam-crossing polygon rasterization
    canvas.clear();
    const poly: [4]UvCoord = [
        UvCoord.init(0.95, 0.35),
        UvCoord.init(0.05, 0.35),
        UvCoord.init(0.05, 0.65),
        UvCoord.init(0.95, 0.65),
    ];
    canvas.paintPolygonUv(alloc, poly[0..4], false)?;
    assertTrue(canvas.getPixel(0, 32) == 255)?;
    assertTrue(canvas.getPixel(127, 32) == 255)?;
    assertTrue(canvas.getPixel(64, 32) == 0)?;
    const poly_bounds = canvas.computeBounds(alloc, 128)?;
    assertTrue(poly_bounds.wrapped_seam)?;
    assertTrue(!poly_bounds.empty)?;
}

fn testHotspotsAndTourGraph(alloc: std.mem.Allocator)! {
    let living = PanoScene.init(
        alloc,
        "living_1f",
        "1F 客厅",
        "1F Living Lounge",
        "assets/living_1f_pano360.jpg",
        12.0,
        -3.0,
        72.0,
    )?;
    * = living.addHotspot(Hotspot{
        id: "hs_to_kitchen",
        kind: HotspotKind.Navigation,
        yaw_deg: 145.0,
        pitch_deg: -4.0,
        radius_deg: 10.0,
        target_scene_id: "kitchen_dining_1f",
        label_zh: "前往 1F 开放餐厨",
        label_en: "Enter Kitchen & Dining",
    })?;
    * = living.addHotspot(Hotspot{
        id: "hs_sofa",
        kind: HotspotKind.Product,
        yaw_deg: 14.0,
        pitch_deg: -6.0,
        radius_deg: 9.0,
        label_zh: "米白羊羔绒弧形沙发",
        label_en: "Ivory Boucle Sofa",
        product_sku: "FF-01",
    })?;

    // Angular hit-test
    const sph_hit = living.hitTestSpherical(SphericalCoord.init(15.0, -5.0), 10.0);
    assertTrue(sph_hit != null)?;
    if (h := sph_hit) {
        const hs = living.getHotspot(h.hotspot_index);
        assertTrue(hs != null)?;
        if (found := hs) {
            assertTrue(std.mem.eql(u8, found.id, "hs_sofa"))?;
        }
    }

    // Screen hit-test looking toward sofa
    const cam = living.defaultCamera();
    const sofa_sp = projectVec3ToScreen(sphericalToVec3(SphericalCoord.init(14.0, -6.0)), cam, 1280.0, 720.0);
    assertTrue(sofa_sp.visible)?;
    const scr_hit = living.hitTestScreen(sofa_sp.x + 4.0, sofa_sp.y - 3.0, cam, 1280.0, 720.0, 24.0);
    assertTrue(scr_hit != null)?;

    // Scene JSON round-trip
    const scene_json = living.exportJson(alloc)?;
    let living_rt = PanoScene.importJson(alloc, scene_json.asSlice())?;
    assertTrue(std.mem.eql(u8, living_rt.id(), "living_1f"))?;
    assertTrue(living_rt.hotspotCount() == 2)?;
    assertTrue(living_rt.findHotspot("hs_sofa") != null)?;

    // Build 3-room TourGraph: living -> kitchen -> master
    let kitchen = PanoScene.init(
        alloc,
        "kitchen_dining_1f",
        "1F 开放餐厨",
        "1F Kitchen & Dining",
        "assets/kitchen_pano360.jpg",
        -10.0,
        -4.0,
        72.0,
    )?;
    * = kitchen.addHotspot(Hotspot{
        id: "hs_to_master",
        kind: HotspotKind.Navigation,
        yaw_deg: 175.0,
        pitch_deg: 10.0,
        target_scene_id: "master_suite_2f",
        label_zh: "上楼 · 2F 主卧",
        label_en: "Upstairs Master Suite",
    })?;

    let master = PanoScene.init(
        alloc,
        "master_suite_2f",
        "2F 主卧套间",
        "2F Master Suite",
        "assets/master_pano360.jpg",
        -8.0,
        -3.0,
        72.0,
    )?;

    let graph = TourGraph.init(alloc);
    * = graph.addScene(&living)?;
    * = graph.addScene(&kitchen)?;
    * = graph.addScene(&master)?;
    assertTrue(graph.sceneCount() == 3)?;
    assertTrue(graph.edgeCount() == 2)?;

    // Shortest path living -> master = [0, 1, 2]
    const path = graph.shortestPath(alloc, "living_1f", "master_suite_2f")?;
    assertTrue(path.length() == 3)?;
    assertTrue(path.asSlice()[0] == 0 && path.asSlice()[1] == 1 && path.asSlice()[2] == 2)?;

    // Navigation & back history
    const next_room = graph.navigateViaHotspot("hs_to_kitchen")?;
    assertTrue(std.mem.eql(u8, next_room, "kitchen_dining_1f"))?;
    const next_room2 = graph.navigateViaHotspot("hs_to_master")?;
    assertTrue(std.mem.eql(u8, next_room2, "master_suite_2f"))?;
    const back1 = graph.goBack();
    assertTrue(back1 != null)?;
    if (b := back1) {
        assertTrue(std.mem.eql(u8, b, "kitchen_dining_1f"))?;
    }

    // TourGraph JSON round-trip
    const g_json = graph.exportJson(alloc)?;
    let g_rt = TourGraph.importJson(alloc, g_json.asSlice())?;
    assertTrue(g_rt.sceneCount() == 3)?;
    assertTrue(g_rt.edgeCount() == 2)?;
    if (cid := g_rt.currentSceneId()) {
        assertTrue(std.mem.eql(u8, cid, "kitchen_dining_1f"))?;
    } else {
        return TestError.AssertionFailed;
    }
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        testProjectionRoundTrip()?;
        testCameraClampingAndSampling(alloc)?;
        testSeamSafeMaskCanvas(alloc)?;
        testHotspotsAndTourGraph(alloc)?;
    }
    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok)?;
    std.debug.print("PASS @cap/pano360: all projection, seam-mask, hotspot, tour-graph & 0-leak tests passed!\n", .{});
}
