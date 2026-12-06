// Tests for vscode-uri (npm vscode-uri@3.2.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    URI,
    Utils,
    UriChange,
    UriComponents,
    UriError,
    uriToFsPathPlatform,
    encodeURIComponentFast,
    percentDecode,
} from "../../packages/vscode-uri/src/index.cp";

test("1. vscode-uri — URI.parse, toString, and percent encoding/decoding", () => {
    let alloc = std.testing.allocator;

    let u = try URI.parse(alloc, "http://www.example.com:8080/some/path%20here?a=1&b=2#frag", false);
    defer u.deinit();

    expect(std.mem.eql(u8, u.scheme, "http")).toBe(true);
    expect(std.mem.eql(u8, u.authority, "www.example.com:8080")).toBe(true);
    expect(std.mem.eql(u8, u.path, "/some/path here")).toBe(true);
    expect(std.mem.eql(u8, u.query, "a=1&b=2")).toBe(true);
    expect(std.mem.eql(u8, u.fragment, "frag")).toBe(true);

    const ext = try u.toString(false);
    expect(std.mem.eql(u8, ext, "http://www.example.com:8080/some/path%20here?a%3D1%26b%3D2#frag")).toBe(true);

    const raw = try u.toStringOwned(alloc, true);
    defer alloc.free(raw);
    expect(std.mem.eql(u8, raw, "http://www.example.com:8080/some/path here?a=1&b=2#frag")).toBe(true);
});

test("2. vscode-uri — URI.file, Windows paths, UNC shares, and fsPath", () => {
    let alloc = std.testing.allocator;

    let posix_uri = try URI.filePlatform(alloc, "/coding/c#/project1", false);
    defer posix_uri.deinit();
    expect(std.mem.eql(u8, posix_uri.scheme, "file")).toBe(true);
    expect(std.mem.eql(u8, posix_uri.path, "/coding/c#/project1")).toBe(true);
    expect(std.mem.eql(u8, posix_uri.fragment, "")).toBe(true);

    let win_uri = try URI.filePlatform(alloc, "C:\\Users\\Dev\\file.ts", true);
    defer win_uri.deinit();
    expect(std.mem.eql(u8, win_uri.path, "/C:/Users/Dev/file.ts")).toBe(true);

    const win_fs = try uriToFsPathPlatform(alloc, win_uri, false, true);
    defer alloc.free(win_fs);
    expect(std.mem.eql(u8, win_fs, "c:\\Users\\Dev\\file.ts")).toBe(true);

    let unc_uri = try URI.filePlatform(alloc, "\\\\server\\share\\folder\\a.txt", true);
    defer unc_uri.deinit();
    expect(std.mem.eql(u8, unc_uri.authority, "server")).toBe(true);
    expect(std.mem.eql(u8, unc_uri.path, "/share/folder/a.txt")).toBe(true);
});

test("3. vscode-uri — URI.with, URI.from, toJSON/revive, and Utils", () => {
    let alloc = std.testing.allocator;

    let base = try URI.from(alloc, UriComponents{
        .scheme = "file",
        .path = "/a/b/c.txt",
    });
    defer base.deinit();

    let mod = try base.with(UriChange{ .query = "v=1", .fragment = "L10" });
    defer mod.deinit();
    expect(std.mem.eql(u8, mod.query, "v=1")).toBe(true);
    expect(std.mem.eql(u8, mod.fragment, "L10")).toBe(true);

    const json = mod.toJSON();
    let revived = try URI.revive(alloc, json);
    defer revived.deinit();
    expect(revived.eql(mod)).toBe(true);

    let dir = try Utils.dirname(base);
    defer dir.deinit();
    expect(std.mem.eql(u8, dir.path, "/a/b")).toBe(true);
    expect(std.mem.eql(u8, Utils.basename(base), "c.txt")).toBe(true);
    expect(std.mem.eql(u8, Utils.extname(base), ".txt")).toBe(true);

    const segs: [2][]const u8 = ["..", "d.ts"];
    let joined = try Utils.joinPath(dir, &segs);
    defer joined.deinit();
    expect(std.mem.eql(u8, joined.path, "/a/d.ts")).toBe(true);

    const res_segs: [1][]const u8 = ["../e.ts"];
    let resolved = try Utils.resolvePath(dir, &res_segs);
    defer resolved.deinit();
    expect(std.mem.eql(u8, resolved.path, "/a/e.ts")).toBe(true);
});
