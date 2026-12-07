// Tests for upath (npm upath@3.0.8 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    VERSION,
    sep,
    delimiter,
    ParsedPath,
    FormatInputPathObject,
    toUnix,
    isAbsolute,
    normalize,
    join,
    resolve,
    relative,
    dirname,
    basename,
    extname,
    extnameSlice,
    format,
    parse,
    toNamespacedPath,
    matchesGlob,
    normalizeSafe,
    normalizeTrim,
    joinSafe,
    addExt,
    trimExt,
    removeExt,
    changeExt,
    defaultExt,
} from "../../packages/upath/src/index.cp";

test("upath constants and toUnix", () => {
    const alloc = std.testing.allocator;
    expect(std.mem.eql(u8, VERSION, "3.0.8"));
    expect(std.mem.eql(u8, sep, "/"));
    expect(std.mem.eql(u8, delimiter, ":"));

    const u1 = try toUnix(alloc, "c:\\windows\\system32\\\\cmd.exe");
    defer alloc.free(u1);
    expect(std.mem.eql(u8, u1, "c:/windows/system32/cmd.exe"));

    const u2 = try toUnix(alloc, "\\\\server\\share\\file.txt");
    defer alloc.free(u2);
    expect(std.mem.eql(u8, u2, "//server/share/file.txt"));
});

test("upath normalizeSafe, normalizeTrim, and joinSafe", () => {
    const alloc = std.testing.allocator;
    const ns1 = try normalizeSafe(alloc, "./a/b/../c/");
    defer alloc.free(ns1);
    expect(std.mem.eql(u8, ns1, "./a/c/"));

    const nt1 = try normalizeTrim(alloc, "./a/b/../c/");
    defer alloc.free(nt1);
    expect(std.mem.eql(u8, nt1, "./a/c"));

    const nt2 = try normalizeTrim(alloc, "/");
    defer alloc.free(nt2);
    expect(std.mem.eql(u8, nt2, "/"));

    const segs: [3][]const u8 = ["./foo", "bar", "../baz"];
    const js = try joinSafe(alloc, &segs);
    defer alloc.free(js);
    expect(std.mem.eql(u8, js, "./foo/baz"));
});

test("upath extension helpers: addExt, trimExt, removeExt, changeExt, defaultExt", () => {
    const alloc = std.testing.allocator;
    const a1 = try addExt(alloc, "myfile/add", "js");
    defer alloc.free(a1);
    expect(std.mem.eql(u8, a1, "myfile/add.js"));

    const a2 = try addExt(alloc, "myfile/add.js", ".js");
    defer alloc.free(a2);
    expect(std.mem.eql(u8, a2, "myfile/add.js"));

    const t1 = try trimExt(alloc, "my/trimedExt.txt", null, null);
    defer alloc.free(t1);
    expect(std.mem.eql(u8, t1, "my/trimedExt"));

    const ign: [1][]const u8 = ["min"];
    const t2 = try trimExt(alloc, "my/file.min", &ign, null);
    defer alloc.free(t2);
    expect(std.mem.eql(u8, t2, "my/file.min"));

    const r1 = try removeExt(alloc, "removed.js", ".js");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "removed"));

    const c1 = try changeExt(alloc, "module.coffee", "js", null, null);
    defer alloc.free(c1);
    expect(std.mem.eql(u8, c1, "module.js"));

    const d1 = try defaultExt(alloc, "file", "js", null, null);
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, "file.js"));

    const d2 = try defaultExt(alloc, "file.ts", "js", null, null);
    defer alloc.free(d2);
    expect(std.mem.eql(u8, d2, "file.ts"));
});

test("upath proxied POSIX functions: parse, format, relative, dirname, basename, matchesGlob", () => {
    const alloc = std.testing.allocator;
    expect(isAbsolute("/usr/local"));
    expect(!isAbsolute("local/bin"));

    let parsed = try parse(alloc, "/home/user/dir/file.txt");
    defer parsed.deinit(alloc);
    expect(std.mem.eql(u8, parsed.root, "/"));
    expect(std.mem.eql(u8, parsed.dir, "/home/user/dir"));
    expect(std.mem.eql(u8, parsed.base, "file.txt"));
    expect(std.mem.eql(u8, parsed.ext, ".txt"));
    expect(std.mem.eql(u8, parsed.name, "file"));

    const formatted = try format(alloc, FormatInputPathObject{
        .dir = "/home/user/dir",
        .root = null,
        .base = null,
        .name = "file",
        .ext = ".txt",
    });
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "/home/user/dir/file.txt"));

    const rel = try relative(alloc, "/data/orandea/test/aaa", "/data/orandea/impl/bbb");
    defer alloc.free(rel);
    expect(std.mem.eql(u8, rel, "../../impl/bbb"));

    const dn = try dirname(alloc, "/foo/bar/baz.txt");
    defer alloc.free(dn);
    expect(std.mem.eql(u8, dn, "/foo/bar"));

    const bn = try basename(alloc, "/foo/bar/baz.txt", ".txt");
    defer alloc.free(bn);
    expect(std.mem.eql(u8, bn, "baz"));

    expect(try matchesGlob(alloc, "src/foo/bar.cp", "src/**/*.cp"));
    expect(!(try matchesGlob(alloc, "src/foo/bar.js", "src/**/*.cp")));
});
