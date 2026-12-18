// Tests for symlink (crates.io/symlink@0.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdir, rmdirRecursive, unlink } from "cap:sys";
import {
    SymlinkType,
    symlinkAuto,
    symlinkFile,
    symlinkDir,
    removeSymlinkAuto,
    removeSymlinkFile,
    removeSymlinkDir,
    symlinkType,
    isSymlink,
    readSymlinkTarget,
    classifyWindowsReparsePoint,
    decodeReparseDataHeader,
    toWindowsUtf16Z,
    windowsSymlinkFlags,
    FILE_ATTRIBUTE_DIRECTORY,
    FILE_ATTRIBUTE_REPARSE_POINT,
    IO_REPARSE_TAG_SYMLINK,
    IO_REPARSE_TAG_MOUNT_POINT,
    SYMBOLIC_LINK_FLAG_DIRECTORY,
    SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE,
} from "symlink";

test("symlink: create, inspect, read, and remove file symlink", () => {
    const base = "/tmp/cp_test_symlink_file";
    rmdirRecursive(base) catch {};
    try mkdir(base, 0o755);
    defer rmdirRecursive(base) catch {};

    const target_path: [:0]const u8 = "/tmp/cp_test_symlink_file/target.txt";
    const link_path = "/tmp/cp_test_symlink_file/link.txt";

    // Create target file via std.Io/libc-free POSIX open/write or std.fs
    const fd = std.c.open(target_path.ptr, .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true }, @as(std.c.mode_t, 0o644));
    expect(fd >= 0).toBe(true);
    * = std.c.close(fd);

    try symlinkFile(target_path, link_path);
    expect(isSymlink(link_path)).toBe(true);
    expect(isSymlink(target_path)).toBe(false);

    const kind = try symlinkType(link_path);
    expect(kind == .file).toBe(true);
    const target_kind = try symlinkType(target_path);
    expect(target_kind == .not).toBe(true);

    let buf: [256]u8 = undefined;
    const resolved = try readSymlinkTarget(link_path, &buf);
    expect(std.mem.eql(u8, resolved, target_path)).toBe(true);

    try removeSymlinkFile(link_path);
    expect(isSymlink(link_path)).toBe(false);
    unlink(target_path) catch {};
});

test("symlink: create, inspect, and remove directory symlink and symlinkAuto", () => {
    const base = "/tmp/cp_test_symlink_dir";
    rmdirRecursive(base) catch {};
    try mkdir(base, 0o755);
    defer rmdirRecursive(base) catch {};

    const target_dir = "/tmp/cp_test_symlink_dir/real_dir";
    const link_dir = "/tmp/cp_test_symlink_dir/link_dir";
    const auto_link = "/tmp/cp_test_symlink_dir/auto_link";

    try mkdir(target_dir, 0o755);
    try symlinkDir(target_dir, link_dir);
    expect(isSymlink(link_dir)).toBe(true);
    expect((try symlinkType(link_dir)) == .dir).toBe(true);

    try symlinkAuto(target_dir, auto_link);
    expect(isSymlink(auto_link)).toBe(true);
    expect((try symlinkType(auto_link)) == .dir).toBe(true);

    try removeSymlinkDir(link_dir);
    expect(isSymlink(link_dir)).toBe(false);

    try removeSymlinkAuto(auto_link);
    expect(isSymlink(auto_link)).toBe(false);
});

test("symlink: Windows reparse point classification, header decode, UTF-16LE", () => {
    // Non-reparse point
    expect(classifyWindowsReparsePoint(0, IO_REPARSE_TAG_SYMLINK) == .not).toBe(true);
    // File symlink
    expect(classifyWindowsReparsePoint(FILE_ATTRIBUTE_REPARSE_POINT, IO_REPARSE_TAG_SYMLINK) == .file).toBe(true);
    // Dir symlink
    expect(
        classifyWindowsReparsePoint(
            FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY,
            IO_REPARSE_TAG_SYMLINK,
        ) == .dir,
    ).toBe(true);
    // Mount point
    expect(
        classifyWindowsReparsePoint(
            FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY,
            IO_REPARSE_TAG_MOUNT_POINT,
        ) == .dir,
    ).toBe(true);

    // Reparse header decode
    const raw: [8]u8 = [0x0c, 0x00, 0x00, 0xa0, 0x20, 0x00, 0x00, 0x00];
    const hdr = try decodeReparseDataHeader(&raw);
    expect(hdr.reparse_tag == IO_REPARSE_TAG_SYMLINK).toBe(true);
    expect(hdr.reparse_data_length == 32).toBe(true);

    // UTF-16LE encoding
    const alloc = std.testing.allocator;
    const wide = try toWindowsUtf16Z(alloc, "C:\\tmp");
    defer alloc.free(wide);
    expect(wide.len == 7).toBe(true);
    expect(wide[0] == 'C').toBe(true);
    expect(wide[6] == 0).toBe(true);

    // Reject embedded NUL
    const nul_res = toWindowsUtf16Z(alloc, "a\x00b");
    expect(std.meta.isError(nul_res)).toBe(true);

    // Flags
    const flags = windowsSymlinkFlags(true, true);
    expect(flags == (SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)).toBe(true);
});
