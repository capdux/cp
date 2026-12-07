// Tests for xcursor (crates.io/xcursor@0.3.12)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdirAll, rmdirRecursive } from "cap:sys";
import {
    CHUNK_TYPE_COMMENT,
    CHUNK_TYPE_IMAGE,
    COMMENT_SUBTYPE_COPYRIGHT,
    CursorReader,
    CursorTheme,
    SearchPathsEnvironment,
    parseHeader,
    parseToc,
    parseXcursor,
    parseXcursorComments,
    rgbaToArgb,
    freeImages,
    freeComments,
    themeSearchPaths,
    freeSearchPaths,
    expandHomeDir,
    parseTheme,
} from "xcursor";

// Upstream sample 4x4 XCursor file (128 bytes)
const SAMPLE_XCURSOR: [128]u8 = [
    0x58, 0x63, 0x75, 0x72, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x02, 0x00, 0xFD, 0xFF, 0x04, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x00,
    0x02, 0x00, 0xFD, 0xFF, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00,
    0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80,
    0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80,
    0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80,
    0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x80,
];

test("xcursor: parseHeader, parseToc, and parseXcursor image", () => {
    const alloc = std.testing.allocator;

    let reader = CursorReader.init(&SAMPLE_XCURSOR);
    const hdr = try parseHeader(&reader);
    expect(hdr.header_size == 16).toBe(true);
    expect(hdr.ntoc == 1).toBe(true);
    expect(reader.position() == 16).toBe(true);

    const toc = try parseToc(&reader);
    expect(toc.toctype == CHUNK_TYPE_IMAGE).toBe(true);
    expect(toc.subtype == 4).toBe(true);
    expect(toc.pos == 0x1c).toBe(true);

    const imgs = parseXcursor(alloc, &SAMPLE_XCURSOR).?;
    defer freeImages(alloc, imgs);
    expect(imgs.len == 1).toBe(true);
    expect(imgs[0].size == 4).toBe(true);
    expect(imgs[0].width == 4).toBe(true);
    expect(imgs[0].height == 4).toBe(true);
    expect(imgs[0].xhot == 1).toBe(true);
    expect(imgs[0].yhot == 1).toBe(true);
    expect(imgs[0].delay == 1).toBe(true);
    expect(imgs[0].pixels_rgba.len == 64).toBe(true);
    expect(imgs[0].pixels_argb.len == 64).toBe(true);
    expect(imgs[0].pixels_rgba[3] == 0x80).toBe(true);
    expect(imgs[0].pixels_argb[0] == 0x80).toBe(true);
});

test("xcursor: parseXcursorComments decodes comment chunk", () => {
    const alloc = std.testing.allocator;
    // Header (16) + 1 TOC (12) + Comment header (20) + "MIT" (3) = 51 bytes
    const comment_file: [51]u8 = [
        // "Xcur", header=16, version=0x10000, ntoc=1
        0x58, 0x63, 0x75, 0x72, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00,
        // TOC: type=0xfffd0001, subtype=1 (copyright), pos=28
        0x01, 0x00, 0xFD, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00,
        // Comment chunk: hdr=20, type=0xfffd0001, subtype=1, version=1, len=3
        0x14, 0x00, 0x00, 0x00, 0x01, 0x00, 0xFD, 0xFF, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
        0x03, 0x00, 0x00, 0x00,
        'M', 'I', 'T',
    ];
    const comments = try parseXcursorComments(alloc, &comment_file);
    defer freeComments(alloc, comments);
    expect(comments.len == 1).toBe(true);
    expect(comments[0].subtype == COMMENT_SUBTYPE_COPYRIGHT).toBe(true);
    expect(std.mem.eql(u8, comments[0].text, "MIT")).toBe(true);
});

test("xcursor: rgbaToArgb ignores trailing bytes", () => {
    const alloc = std.testing.allocator;
    const raw: [6]u8 = [1, 2, 3, 4, 9, 9];
    const argb = try rgbaToArgb(alloc, &raw);
    defer alloc.free(argb);
    expect(argb.len == 4).toBe(true);
    expect(argb[0] == 4 and argb[1] == 1 and argb[2] == 2 and argb[3] == 3).toBe(true);
});

test("xcursor: parseTheme, expandHomeDir, themeSearchPaths, and CursorTheme", () => {
    const alloc = std.testing.allocator;

    const t1 = (try parseTheme(alloc, "[Icon Theme]\nInherits = ,;\tAdwaita;;;\n")).?;
    defer alloc.free(t1);
    expect(std.mem.eql(u8, t1, "Adwaita")).toBe(true);

    const t2 = try parseTheme(alloc, " Inherits=LeadingSpace\n");
    expect(t2 == null).toBe(true);

    const exp = (try expandHomeDir(alloc, "~/.icons", "/home/alice")).?;
    defer alloc.free(exp);
    expect(std.mem.eql(u8, exp, "/home/alice/.icons")).toBe(true);

    const exp_none = try expandHomeDir(alloc, "~/.icons", null);
    expect(exp_none == null).toBe(true);

    const env = SearchPathsEnvironment {
        home: "/home/alice",
        xcursor_path: "~/.cursors:/opt/cursors",
    };
    const paths = try themeSearchPaths(alloc, env);
    defer freeSearchPaths(alloc, paths);
    expect(paths.len == 2).toBe(true);
    expect(std.mem.eql(u8, paths[0], "/home/alice/.cursors")).toBe(true);
    expect(std.mem.eql(u8, paths[1], "/opt/cursors")).toBe(true);

    // Real filesystem CursorTheme resolution with inheritance
    const base = "/tmp/cp_test_xcursor_themes";
    rmdirRecursive(base) catch {};
    try mkdirAll("/tmp/cp_test_xcursor_themes/child/cursors", 0o755);
    try mkdirAll("/tmp/cp_test_xcursor_themes/parent/cursors", 0o755);
    defer rmdirRecursive(base) catch {};

    // Write child/index.theme -> Inherits=parent
    const idx_fd = std.c.open(
        "/tmp/cp_test_xcursor_themes/child/index.theme",
        .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true },
        @as(std.c.mode_t, 0o644),
    );
    expect(idx_fd >= 0).toBe(true);
    const idx_content = "[Icon Theme]\nInherits=parent\n";
    * = std.c.write(idx_fd, idx_content.ptr, idx_content.len);
    * = std.c.close(idx_fd);

    // Write parent/cursors/left_ptr
    const cur_fd = std.c.open(
        "/tmp/cp_test_xcursor_themes/parent/cursors/left_ptr",
        .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true },
        @as(std.c.mode_t, 0o644),
    );
    expect(cur_fd >= 0).toBe(true);
    * = std.c.write(cur_fd, &SAMPLE_XCURSOR, SAMPLE_XCURSOR.len);
    * = std.c.close(cur_fd);

    let sp_slice = try alloc.alloc([]u8, 1);
    sp_slice[0] = try alloc.dupe(u8, base);
    let theme = try CursorTheme.loadWithSearchPaths(alloc, "child", sp_slice);
    defer theme.deinit(alloc);

    const found = (try theme.loadIconWithDepth(alloc, "left_ptr")).?;
    defer {
        let mut_found = found;
        mut_found.deinit(alloc);
    }
    expect(found.depth == 1).toBe(true);
    expect(std.mem.endsWith(u8, found.path, "/parent/cursors/left_ptr")).toBe(true);
});
