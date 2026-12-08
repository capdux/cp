import * as include_dir from "../../packages/include-dir/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    const meta = include_dir.Metadata.new(
        include_dir.Duration.fromSecs(100),
        include_dir.Duration.fromSecs(200),
        include_dir.Duration.fromSecs(300),
    );
    const sub_entries: [2]include_dir.DirEntry = .{
        include_dir.DirEntry.fromFile(include_dir.File.new("sub/hello.txt", "hello world").withMetadata(meta)),
        include_dir.DirEntry.fromFile(include_dir.File.new("sub/bin.dat", "\x00\xFF\xFE")),
    };
    const root_entries: [2]include_dir.DirEntry = .{
        include_dir.DirEntry.fromFile(include_dir.File.new("README.md", "# Demo")),
        include_dir.DirEntry.fromDir(include_dir.Dir.new("sub", &sub_entries)),
    };
    const root = include_dir.Dir.new("", &root_entries);

    // 1. Lookup & contains
    if (!root.contains("README.md")) return error.MissingReadme;
    if (!root.contains("sub/hello.txt")) return error.MissingNestedFile;
    if (root.contains("nope.txt")) return error.UnexpectedFile;

    const readme = root.getFile("README.md") orelse return error.ReadmeNotFound;
    if (!std.mem.eql(u8, readme.contentsUtf8().?, "# Demo")) return error.ReadmeMismatch;

    const bin_file = root.getFile("sub/bin.dat") orelse return error.BinNotFound;
    if (bin_file.contentsUtf8() != null) return error.ExpectedInvalidUtf8;

    const hello = root.getFile("sub/hello.txt") orelse return error.HelloNotFound;
    if (hello.metadata().?.modified().asSecs() != 300) return error.MetadataMismatch;

    // 2. Iterators
    let f_it = root.files();
    let f_count: usize = 0;
    while (f := f_it.next()) {
        * = f;
        f_count += 1;
    }
    if (f_count != 1) return error.FileCountMismatch;

    let d_it = root.dirs();
    let d_count: usize = 0;
    while (d := d_it.next()) {
        * = d;
        d_count += 1;
    }
    if (d_count != 1) return error.DirCountMismatch;

    // 3. Glob search
    let globs = try root.find(alloc, "**/*.txt");
    defer globs.deinit();
    let match_count: usize = 0;
    while (hit := try globs.next()) {
        if (!std.mem.eql(u8, hit.path(), "sub/hello.txt")) return error.GlobPathMismatch;
        match_count += 1;
    }
    if (match_count != 1) return error.GlobCountMismatch;

    // 4. Collect all files recursively
    let all_files = std.ArrayListUnmanaged(*const include_dir.File).empty;
    defer all_files.deinit(alloc);
    try root.collectFiles(alloc, &all_files);
    if (all_files.items.len != 3) return error.CollectCountMismatch;

    print("testPkgIncludeDir: ALL PASSED\n");
}
