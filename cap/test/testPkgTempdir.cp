// Tests for tempdir (crates.io/tempdir@0.3.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { TempDir, TempDirError, NUM_RAND_CHARS, removeDirAll } from "tempdir";

fn dirExistsOnDisk(path: []const u8) -> bool {
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return false;
    return st.kind == .directory;
}

test("tempdir: new, write file inside, close removes tree", () => {
    const alloc = std.testing.allocator;
    let tmp = try TempDir.new(alloc, "cp-tempdir-test");
    const saved_path = try alloc.dupe(u8, tmp.path());
    defer alloc.free(saved_path);

    expect(tmp.exists()).toBe(true);
    expect(dirExistsOnDisk(saved_path)).toBe(true);
    expect(std.mem.indexOf(u8, saved_path, "cp-tempdir-test.") != null).toBe(true);

    // Create a file inside the temp directory
    const file_path = try tmp.join("note.txt");
    defer alloc.free(file_path);
    const io = std.Io.Threaded.global_single_threaded.io();
    let f = try std.Io.Dir.createFile(.cwd(), io, file_path, .{ .truncate = true });
    f.close(io);

    // Explicit close removes directory and its contents
    try tmp.close();
    expect(tmp.tryPath() == null).toBe(true);
    expect(dirExistsOnDisk(saved_path)).toBe(false);
});

test("tempdir: empty prefix does not start leaf with dot", () => {
    const alloc = std.testing.allocator;
    let tmp = try TempDir.new(alloc, "");
    defer tmp.deinit();

    const base = std.fs.path.basename(tmp.path());
    expect(base.len == NUM_RAND_CHARS).toBe(true);
    expect(base[0] != '.').toBe(true);
});

test("tempdir: intoPath preserves directory on disk", () => {
    const alloc = std.testing.allocator;
    let tmp = try TempDir.new(alloc, "keep");
    const kept = tmp.intoPath();
    defer alloc.free(kept);

    // Calling deinit after intoPath must NOT delete the directory
    tmp.deinit();
    expect(dirExistsOnDisk(kept)).toBe(true);

    // Clean up manually
    try removeDirAll(kept);
    expect(dirExistsOnDisk(kept)).toBe(false);
});

test("tempdir: newIn creates nested temp dir and debugString formats", () => {
    const alloc = std.testing.allocator;
    let parent = try TempDir.new(alloc, "parent");
    defer parent.deinit();

    let child = try TempDir.newIn(alloc, parent.path(), "child");
    const child_path = try alloc.dupe(u8, child.path());
    defer alloc.free(child_path);

    expect(std.mem.startsWith(u8, child_path, parent.path())).toBe(true);
    expect(dirExistsOnDisk(child_path)).toBe(true);

    const dbg = try child.debugString(alloc);
    defer alloc.free(dbg);
    expect(std.mem.startsWith(u8, dbg, "TempDir { path: \"")).toBe(true);

    child.deinit();
    expect(dirExistsOnDisk(child_path)).toBe(false);
});
