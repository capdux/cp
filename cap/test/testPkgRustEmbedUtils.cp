// Tests for rust-embed-utils (crates.io/rust-embed-utils@8.14.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FileEntry,
    CompressionMethod,
    Metadata,
    EmbeddedFile,
    EmbeddedCompressedFile,
    PathMatcher,
    normalizeRelPath,
    parseSourceDateEpoch,
    readFileFromFs,
    getFiles,
    freeFileEntries,
} from "rust-embed-utils";

test("rust-embed-utils: EmbeddedFile.fromBytes computes SHA-256 and MIME type", () => {
    const f = EmbeddedFile.fromBytes("hello world", "assets/style.css", 1700000000, 1699999000);
    expect(std.mem.eql(u8, f.data, "hello world")).toBe(true);
    expect(std.mem.eql(u8, f.metadata.mimeType(), "text/css")).toBe(true);
    expect(f.metadata.lastModified().?).toBe(1700000000);
    expect(f.metadata.createdTime().?).toBe(1699999000);

    // SHA-256("hello world") = b94d27b9934d3e08a52e52d7da7dabfac484efe37a5380ee9088f7ace2efcde9
    const hex = f.metadata.sha256Hex();
    expect(std.mem.eql(u8, &hex, "b94d27b9934d3e08a52e52d7da7dabfac484efe37a5380ee9088f7ace2efcde9")).toBe(true);
});

test("rust-embed-utils: EmbeddedCompressedFile contentEncoding", () => {
    const f = EmbeddedFile.fromBytes("abc", "data.bin", null, null);
    const cf_def = EmbeddedCompressedFile{
        .data = f.data,
        .algo = CompressionMethod.deflate,
        .metadata = f.metadata,
    };
    const cf_zstd = EmbeddedCompressedFile{
        .data = f.data,
        .algo = CompressionMethod.zstd,
        .metadata = f.metadata,
    };
    expect(std.mem.eql(u8, cf_def.contentEncoding(), "deflate")).toBe(true);
    expect(std.mem.eql(u8, cf_zstd.contentEncoding(), "zstd")).toBe(true);
});

test("rust-embed-utils: PathMatcher include/exclude globs", () => {
    const inc: [2][]const u8 = ["*.html", "assets/**"];
    const exc: [2][]const u8 = ["**/*.map", "assets/secret/*"];
    const matcher = PathMatcher.init(&inc, &exc);

    expect(matcher.isPathIncluded("index.html")).toBe(true);
    expect(matcher.isPathIncluded("assets/app.js")).toBe(true);
    expect(matcher.isPathIncluded("assets/app.js.map")).toBe(false);
    expect(matcher.isPathIncluded("assets/secret/key.txt")).toBe(false);
    expect(matcher.isPathIncluded("README.md")).toBe(false);

    // Empty includes matches everything not excluded
    const empty_inc: [0][]const u8 = [];
    const open_matcher = PathMatcher.init(&empty_inc, &exc);
    expect(open_matcher.isPathIncluded("README.md")).toBe(true);
    expect(open_matcher.isPathIncluded("foo/bar.map")).toBe(false);
});

test("rust-embed-utils: normalizeRelPath and parseSourceDateEpoch", () => {
    const alloc = std.testing.allocator;
    const norm = try normalizeRelPath(alloc, "a\\b\\c.txt");
    defer alloc.free(norm);
    expect(std.mem.eql(u8, norm, "a/b/c.txt")).toBe(true);

    expect(parseSourceDateEpoch("1700000123").?).toBe(1700000123);
    expect(parseSourceDateEpoch("not-a-num") == null).toBe(true);
    expect(parseSourceDateEpoch(null) == null).toBe(true);
});

test("rust-embed-utils: readFileFromFs and getFiles on temp directory", () => {
    const alloc = std.testing.allocator;
    const io = std.Io.Threaded.global_single_threaded.io();
    const tmp_root = "/tmp/cp_test_rust_embed_utils";
    {
        let root_d = std.Io.Dir.openDirAbsolute(io, "/", .{}) catch unreachable;
        defer root_d.close(io);
        root_d.deleteTree(io, tmp_root[1..]) catch {};
        try root_d.createDirPath(io, (tmp_root ++ "/sub")[1..]);
    }
    defer {
        if (root_d2 := std.Io.Dir.openDirAbsolute(io, "/", .{}) catch null) {
            let rd = root_d2;
            defer rd.close(io);
            rd.deleteTree(io, tmp_root[1..]) catch {};
        }
    }

    {
        let f1 = try std.Io.Dir.createFileAbsolute(io, tmp_root ++ "/index.html", .{});
        defer f1.close(io);
        try f1.writeStreamingAll(io, "<h1>hi</h1>");
    }
    {
        let f2 = try std.Io.Dir.createFileAbsolute(io, tmp_root ++ "/sub/app.js", .{});
        defer f2.close(io);
        try f2.writeStreamingAll(io, "console.log(1);");
    }
    {
        let f3 = try std.Io.Dir.createFileAbsolute(io, tmp_root ++ "/sub/app.js.map", .{});
        defer f3.close(io);
        try f3.writeStreamingAll(io, "{}");
    }

    let ef = try readFileFromFs(alloc, tmp_root ++ "/index.html", 1712345678);
    defer ef.deinit();
    expect(std.mem.eql(u8, ef.data, "<h1>hi</h1>")).toBe(true);
    expect(std.mem.eql(u8, ef.metadata.mimeType(), "text/html")).toBe(true);
    expect(ef.metadata.lastModified().?).toBe(1712345678);

    const inc: [0][]const u8 = [];
    const exc: [1][]const u8 = ["**/*.map"];
    const matcher = PathMatcher.init(&inc, &exc);
    const entries = try getFiles(alloc, tmp_root, matcher);
    defer freeFileEntries(alloc, entries);
    expect(entries.len).toBe(2);
    expect(std.mem.eql(u8, entries[0].rel_path, "index.html")).toBe(true);
    expect(std.mem.eql(u8, entries[1].rel_path, "sub/app.js")).toBe(true);
});
