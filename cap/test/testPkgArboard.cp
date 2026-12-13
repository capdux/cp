// Unit tests for packages/arboard (crates.io/arboard@3.7.0)
const std = @import("std");
import {
    ArboardError,
    Clipboard,
    ClipboardPlatform,
    ImageData,
    LinuxBackendKind,
    LinuxClipboardKind,
    X11IncrTransfer,
    detectLinuxBackend,
    encodePngUncompressed,
    flipVertical,
    parsePngHeader,
} from "../../packages/arboard/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Linux backend detection
    try std.testing.expectEqual(LinuxBackendKind.Wayland, try detectLinuxBackend("wayland-0", ":0"));
    try std.testing.expectEqual(LinuxBackendKind.X11, try detectLinuxBackend(null, ":0"));
    try std.testing.expectError(ArboardError.ClipboardNotSupported, detectLinuxBackend(null, null));

    // 2. X11 Clipboard: text, primary selection, HTML, image, file list, clear
    let xclip = try Clipboard.withPlatform(allocator, ClipboardPlatform.LinuxX11);
    defer xclip.deinit(allocator);

    try xclip.setText(allocator, "Hello arboard X11!");
    const t1 = try xclip.getText(allocator);
    defer allocator.free(t1);
    try std.testing.expectEqualStrings("Hello arboard X11!", t1);

    try xclip.set().clipboard(LinuxClipboardKind.Primary).text(allocator, "primary sel");
    const tp = try xclip.get().clipboard(LinuxClipboardKind.Primary).text(allocator);
    defer allocator.free(tp);
    try std.testing.expectEqualStrings("primary sel", tp);

    try xclip.setHtml(allocator, "<em>Hello</em>", "Hello");
    const h1 = try xclip.getHtml(allocator);
    defer allocator.free(h1);
    try std.testing.expectEqualStrings("<em>Hello</em>", h1);

    let img = try ImageData.solid(allocator, 4, 3, 255, 128, 64, 255);
    defer img.deinit(allocator);
    try xclip.setImage(allocator, img);
    let got_img = try xclip.getImage(allocator);
    defer got_img.deinit(allocator);
    try std.testing.expect(img.eql(got_img));

    const png = try encodePngUncompressed(allocator, img);
    defer allocator.free(png);
    const hdr = try parsePngHeader(png);
    try std.testing.expectEqual(@as(u32, 4), hdr.width);
    try std.testing.expectEqual(@as(u32, 3), hdr.height);
    try std.testing.expect(hdr.isRgba8());

    let flipped = try flipVertical(allocator, img);
    defer flipped.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 4), flipped.width);

    const files: [2][]const u8 = .{ "/tmp/hello world.txt", "/tmp/report#1.pdf" };
    try xclip.set().fileList(allocator, &files);
    const got_files = try xclip.get().fileList(allocator);
    defer {
        for (f of got_files) allocator.free(f);
        allocator.free(got_files);
    }
    try std.testing.expectEqual(@as(usize, 2), got_files.len);
    try std.testing.expectEqualStrings("/tmp/hello world.txt", got_files[0]);
    try std.testing.expectEqualStrings("/tmp/report#1.pdf", got_files[1]);

    // 3. Wayland, macOS, and Windows backends + privacy exclusion
    let wclip = try Clipboard.withPlatform(allocator, ClipboardPlatform.LinuxWayland);
    defer wclip.deinit(allocator);
    try wclip.set().excludeFromHistory().text(allocator, "secret-token");
    const wt = try wclip.getText(allocator);
    defer allocator.free(wt);
    try std.testing.expectEqualStrings("secret-token", wt);

    let mclip = try Clipboard.withPlatform(allocator, ClipboardPlatform.MacOs);
    defer mclip.deinit(allocator);
    try mclip.set().excludeFromHistory().text(allocator, "osx-secret");
    const mt = try mclip.getText(allocator);
    defer allocator.free(mt);
    try std.testing.expectEqualStrings("osx-secret", mt);

    let win_clip = try Clipboard.withPlatform(allocator, ClipboardPlatform.Windows);
    defer win_clip.deinit(allocator);
    try win_clip.set().excludeFromHistory().text(allocator, "win-secret");
    const wint = try win_clip.getText(allocator);
    defer allocator.free(wint);
    try std.testing.expectEqualStrings("win-secret", wint);

    // 4. X11 INCR chunked transfer helper
    let incr = X11IncrTransfer.init(100, 40);
    const dummy: [100]u8 = std.mem.zeroes([100]u8);
    const c1 = incr.nextChunkSlice(&dummy).?;
    try std.testing.expectEqual(@as(usize, 40), c1.len);
    incr.advance(c1.len);
    try std.testing.expectEqual(@as(usize, 60), incr.remainingBytes());

    std.debug.print("testPkgArboard: PASS\n", .{});
}
