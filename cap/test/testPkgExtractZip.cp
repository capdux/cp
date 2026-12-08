// Tests for extract-zip (npm/extract-zip@2.0.1)
const std = @import("std");
import {
    ExtractError,
    ExtractOptions,
    Extractor,
    extract,
    extractFromBytes,
    parseCliArgs,
    isAbsoluteTarget,
    isMacOsxMetadata,
    extractUnixMode,
    isSymlinkMode,
    isDirectoryEntry,
    hasParentTraversal,
    DEFAULT_DIR_MODE,
    DEFAULT_FILE_MODE,
} from "extract-zip";
import { ZipWriter } from "cap:pack";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. CLI argument parsing & path helpers
    const cli = try parseCliArgs(&.{ "archive.zip", "/tmp/out" }, "/tmp");
    try std.testing.expectEqualStrings("archive.zip", cli.source);
    try std.testing.expectEqualStrings("/tmp/out", cli.dest);

    const cli_default = try parseCliArgs(&.{"archive.zip"}, "/tmp/cwd");
    try std.testing.expectEqualStrings("/tmp/cwd", cli_default.dest);

    try std.testing.expectError(ExtractError.MissingSourceArg, parseCliArgs(&.{}, "/tmp"));
    try std.testing.expect(isAbsoluteTarget("/tmp/foo"));
    try std.testing.expect(!isAbsoluteTarget("relative/dir"));
    try std.testing.expect(isMacOsxMetadata("__MACOSX/._foo"));
    try std.testing.expect(!isMacOsxMetadata("src/foo.txt"));
    try std.testing.expect(hasParentTraversal("a/../b"));
    try std.testing.expect(!hasParentTraversal("a/b/c.txt"));

    // 2. Mode & directory/symlink detection
    const dir_attr: u32 = (0o040755 as u32) << 16;
    const link_attr: u32 = (0o120777 as u32) << 16;
    try std.testing.expect(isDirectoryEntry("folder", 0x0300, dir_attr));
    try std.testing.expect(isDirectoryEntry("folder/", 0, 0));
    try std.testing.expect(isDirectoryEntry("win_dir", 0, 16));
    try std.testing.expect(isSymlinkMode(extractUnixMode(link_attr)));

    const ext_inst = Extractor.init(alloc, ExtractOptions{ dir: "/tmp" }, "/tmp");
    try std.testing.expectEqual(DEFAULT_DIR_MODE, ext_inst.getExtractedMode(0, true));
    try std.testing.expectEqual(DEFAULT_FILE_MODE, ext_inst.getExtractedMode(0, false));
    try std.testing.expectEqual(0o750 as u32, ext_inst.getExtractedMode(0o100750, false));

    // 3. Relative target directory rejected
    try std.testing.expectError(
        ExtractError.TargetNotAbsolute,
        extractFromBytes(alloc, "", ExtractOptions{ dir: "relative/out" }),
    );

    // 4. Real ZIP creation & extraction to /tmp
    const io = std.Io.Threaded.global_single_threaded.io();
    let zw = ZipWriter.init();
    try std.testing.expect(zw.addStored("hello.txt", "hello from extract-zip"));
    try std.testing.expect(zw.addDeflate("sub/nested.txt", "nested payload", 6));
    try std.testing.expect(zw.addStored("__MACOSX/._ignored", "meta"));
    const zip_bytes = zw.finish();

    const out_dir = "/tmp/cp_test_extract_zip_out";
    std.Io.Dir.cwd().deleteTree(io, out_dir) catch {};
    defer std.Io.Dir.cwd().deleteTree(io, out_dir) catch {};

    const res = try extractFromBytes(alloc, zip_bytes, ExtractOptions{ dir: out_dir });
    try std.testing.expectEqual(2 as usize, res.files_extracted);
    try std.testing.expectEqual(1 as usize, res.skipped_entries);

    const content1 = try std.Io.Dir.cwd().readFileAlloc(io, "/tmp/cp_test_extract_zip_out/hello.txt", alloc, @enumFromInt(4096));
    defer alloc.free(content1);
    try std.testing.expectEqualStrings("hello from extract-zip", content1);

    const content2 = try std.Io.Dir.cwd().readFileAlloc(io, "/tmp/cp_test_extract_zip_out/sub/nested.txt", alloc, @enumFromInt(4096));
    defer alloc.free(content2);
    try std.testing.expectEqualStrings("nested payload", content2);

    // 5. Extract from file path
    const zip_file_path = "/tmp/cp_test_extract_zip_sample.zip";
    defer std.Io.Dir.cwd().deleteFile(io, zip_file_path) catch {};
    {
        const f = try std.Io.Dir.createFile(.cwd(), io, zip_file_path, .{ .truncate = true });
        defer f.close(io);
        try f.writeStreamingAll(io, zip_bytes);
    }
    const out_dir2 = "/tmp/cp_test_extract_zip_out2";
    std.Io.Dir.cwd().deleteTree(io, out_dir2) catch {};
    defer std.Io.Dir.cwd().deleteTree(io, out_dir2) catch {};
    const res2 = try extract(alloc, zip_file_path, ExtractOptions{ dir: out_dir2 });
    try std.testing.expectEqual(2 as usize, res2.files_extracted);
}
