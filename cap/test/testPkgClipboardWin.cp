// Unit tests for packages/clipboard-win (crates.io/clipboard-win@5.5.0)
const std = @import("std");
import {
    BITMAP_FILE_HEADER_SIZE,
    BITMAP_INFO_HEADER_MIN_SIZE,
    CF_DIB,
    CF_HDROP,
    CF_UNICODETEXT,
    Clipboard,
    ClipboardError,
    Monitor,
    RawClipboard,
    emptyClipboard,
    encodeCfHtml,
    getClipboardString,
    parseCfHtml,
    setClipboardString,
    setMultipleFormats,
} from "../../packages/clipboard-win/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    let raw = RawClipboard.init();
    defer raw.deinit(allocator);

    let mon = Monitor.init(&raw);
    defer mon.deinit(allocator);

    // 1. Unicode text round-trip (UTF-8 <-> UTF-16LE including emoji & CJK)
    try setClipboardString(allocator, &raw, "Hello CP 世界 🚀");
    const got = try getClipboardString(allocator, &raw);
    defer allocator.free(got);
    try std.testing.expectEqualStrings("Hello CP 世界 🚀", got);
    try std.testing.expect(raw.isFormatAvail(CF_UNICODETEXT));

    // Monitor observes sequence advance
    const ev1 = (try mon.pollChange(allocator, &raw)).?;
    try std.testing.expect(ev1.current_seq > ev1.previous_seq);
    try std.testing.expect((try mon.pollChange(allocator, &raw)) == null);

    // 2. CF_HTML encode + parse + clipboard round-trip
    const encoded_html = try encodeCfHtml(allocator, "<b>Bold</b>", "https://capdux.dev");
    defer allocator.free(encoded_html);
    let doc = try parseCfHtml(allocator, encoded_html);
    defer doc.deinit(allocator);
    try std.testing.expectEqualStrings("<b>Bold</b>", doc.fragmentSlice());
    try std.testing.expectEqualStrings("https://capdux.dev", doc.source_url.?);

    try setMultipleFormats(allocator, &raw, "Bold", "<b>Bold</b>", "https://capdux.dev");
    const plain = try getClipboardString(allocator, &raw);
    defer allocator.free(plain);
    try std.testing.expectEqualStrings("Bold", plain);

    {
        let clip = try Clipboard.new(&raw);
        defer clip.deinit();
        let hdoc = try clip.getHtml(allocator);
        defer hdoc.deinit(allocator);
        try std.testing.expectEqualStrings("<b>Bold</b>", hdoc.fragmentSlice());
    }

    // 3. CF_HDROP file list round-trip
    {
        let clip = try Clipboard.new(&raw);
        defer clip.deinit();
        const files: [2][]const u8 = .{ "C:\\Users\\demo\\a.txt", "C:\\Users\\demo\\b.cp" };
        try clip.setFileList(allocator, &files);
        try std.testing.expect(raw.isFormatAvail(CF_HDROP));
        const out_files = try clip.getFileList(allocator);
        defer {
            for (f of out_files) allocator.free(f);
            allocator.free(out_files);
        }
        try std.testing.expectEqual(@as(usize, 2), out_files.len);
        try std.testing.expectEqualStrings("C:\\Users\\demo\\a.txt", out_files[0]);
        try std.testing.expectEqualStrings("C:\\Users\\demo\\b.cp", out_files[1]);
    }

    // 4. CF_DIB / BMP round-trip
    {
        let clip = try Clipboard.new(&raw);
        defer clip.deinit();
        let bmp: [BITMAP_FILE_HEADER_SIZE + BITMAP_INFO_HEADER_MIN_SIZE + 4]u8 = std.mem.zeroes([BITMAP_FILE_HEADER_SIZE + BITMAP_INFO_HEADER_MIN_SIZE + 4]u8);
        bmp[0] = 'B';
        bmp[1] = 'M';
        std.mem.writeInt(u32, bmp[BITMAP_FILE_HEADER_SIZE .. BITMAP_FILE_HEADER_SIZE + 4], BITMAP_INFO_HEADER_MIN_SIZE, .little);
        try clip.setBitmap(allocator, &bmp);
        try std.testing.expect(raw.isFormatAvail(CF_DIB));
        const got_bmp = try clip.getBitmap(allocator);
        defer allocator.free(got_bmp);
        try std.testing.expectEqual(bmp.len, got_bmp.len);
        try std.testing.expectEqual(@as(u8, 'B'), got_bmp[0]);
        try std.testing.expectEqual(@as(u8, 'M'), got_bmp[1]);
    }

    // 5. Empty clipboard & monitor shutdown
    try emptyClipboard(allocator, &raw);
    try std.testing.expectEqual(@as(usize, 0), raw.countFormats());
    mon.shutdown();
    try std.testing.expectError(ClipboardError.MonitorShutdown, mon.pollChange(allocator, &raw));

    std.debug.print("testPkgClipboardWin: PASS\n", .{});
}
