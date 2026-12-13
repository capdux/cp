// Unit tests for packages/khronos-egl (crates.io/khronos-egl@6.0.0)
const std = @import("std");
import {
    ALPHA_SIZE,
    AttribListBuilder,
    BLUE_SIZE,
    CONTEXT_CLIENT_VERSION,
    ClientApi,
    CONDITION_SATISFIED,
    DEFAULT_DISPLAY,
    DEPTH_SIZE,
    DRAW,
    DynamicInstance,
    EXTENSIONS,
    ExtensionSet,
    FOREVER,
    GREEN_SIZE,
    HEIGHT,
    NONE,
    OPENGL_ES2_BIT,
    PLATFORM_WAYLAND_KHR,
    RED_SIZE,
    RENDERABLE_TYPE,
    SAMPLES,
    SUCCESS,
    SURFACE_TYPE,
    SYNC_FENCE,
    VENDOR,
    Version,
    WIDTH,
    WINDOW_BIT,
} from "../../packages/khronos-egl/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. DynamicInstance load + eglGetProcAddress
    let dyn_egl = try DynamicInstance.loadDefault(allocator);
    defer dyn_egl.deinit(allocator);
    try std.testing.expect(dyn_egl.supportsVersion(Version.V1_5));
    try std.testing.expect(dyn_egl.getProcAddress("eglCreateSync") != null);
    try std.testing.expect(dyn_egl.getProcAddress("eglNonExistent") == null);

    // 2. Display initialize + queryString + ExtensionSet
    const dpy = try dyn_egl.instance.getDisplay(allocator, DEFAULT_DISPLAY);
    const ver = try dyn_egl.instance.initialize(dpy);
    try std.testing.expectEqual(Version.V1_5, ver);
    try std.testing.expectEqualStrings("CP Khronos EGL", try dyn_egl.instance.queryString(dpy, VENDOR));

    const ext_str = try dyn_egl.instance.queryString(dpy, EXTENSIONS);
    let exts = try ExtensionSet.parse(allocator, ext_str);
    defer exts.deinit(allocator);
    try std.testing.expect(exts.supportsSurfaceless());
    try std.testing.expect(exts.supportsFenceSync());

    // 3. AttribListBuilder + chooseConfig + getConfigAttrib
    let ab = AttribListBuilder.init();
    try ab.push(allocator, RED_SIZE, 8);
    try ab.push(allocator, GREEN_SIZE, 8);
    try ab.push(allocator, BLUE_SIZE, 8);
    try ab.push(allocator, ALPHA_SIZE, 8);
    try ab.push(allocator, DEPTH_SIZE, 24);
    try ab.push(allocator, SURFACE_TYPE, WINDOW_BIT);
    try ab.push(allocator, RENDERABLE_TYPE, OPENGL_ES2_BIT);
    const attribs = try ab.finish(allocator);
    defer allocator.free(attribs);

    const configs = try dyn_egl.instance.chooseConfig(allocator, dpy, attribs);
    defer allocator.free(configs);
    try std.testing.expect(configs.len >= 2);
    const cfg0 = configs[0];
    try std.testing.expectEqual(@as(i32, 0), try dyn_egl.instance.getConfigAttrib(dpy, cfg0, SAMPLES));

    // 4. Surface, Context, makeCurrent, swapBuffers, sync, image
    try dyn_egl.instance.bindApi(ClientApi.OpenGLES);
    try std.testing.expectEqual(ClientApi.OpenGLES, dyn_egl.instance.queryApi());

    const win_surf = try dyn_egl.instance.createWindowSurface(allocator, dpy, cfg0, 1280, 720);
    try std.testing.expectEqual(@as(i32, 1280), try dyn_egl.instance.querySurface(dpy, win_surf, WIDTH));
    try std.testing.expectEqual(@as(i32, 720), try dyn_egl.instance.querySurface(dpy, win_surf, HEIGHT));

    let cab = AttribListBuilder.init();
    try cab.push(allocator, CONTEXT_CLIENT_VERSION, 3);
    const ctx_attribs = try cab.finish(allocator);
    defer allocator.free(ctx_attribs);
    const egl_ctx = try dyn_egl.instance.createContext(allocator, dpy, cfg0, null, ctx_attribs);
    try dyn_egl.instance.makeCurrent(dpy, win_surf, win_surf, egl_ctx);
    try std.testing.expect(dyn_egl.instance.getCurrentContext().?.eql(egl_ctx));
    try std.testing.expect(dyn_egl.instance.getCurrentSurface(DRAW).?.eql(win_surf));

    try dyn_egl.instance.swapInterval(dpy, 1);
    const swaps = try dyn_egl.instance.swapBuffers(dpy, win_surf);
    try std.testing.expectEqual(@as(u64, 1), swaps);

    const sync = try dyn_egl.instance.createSync(allocator, dpy, SYNC_FENCE);
    try std.testing.expectEqual(CONDITION_SATISFIED, try dyn_egl.instance.clientWaitSync(dpy, sync, 0, FOREVER));
    try dyn_egl.instance.destroySync(dpy, sync);

    const plat_dpy = try dyn_egl.instance.getPlatformDisplay(allocator, PLATFORM_WAYLAND_KHR, 0x42);
    * = try dyn_egl.instance.initialize(plat_dpy);
    try dyn_egl.instance.terminate(plat_dpy);

    try dyn_egl.instance.destroyContext(dpy, egl_ctx);
    try dyn_egl.instance.destroySurface(dpy, win_surf);
    try dyn_egl.instance.terminate(dpy);
    try std.testing.expectEqual(SUCCESS, dyn_egl.instance.getError());

    std.debug.print("testPkgKhronosEgl: PASS\n", .{});
}
