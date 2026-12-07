// Tests for mlly (npm/mlly@1.8.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    isNodeBuiltin,
    fileURLToPath,
    pathToFileURL,
    sanitizeURIComponent,
    sanitizeFilePath,
    normalizeid,
    toDataURL,
    getProtocol,
    parseNodeModulePath,
    parsePackageName,
    patternKeyCompare,
    findStaticImports,
    findTypeImports,
    parseStaticImport,
    findDynamicImports,
    findExports,
    findTypeExports,
    findExportNames,
    freeExports,
    DetectSyntaxOptions,
    detectSyntax,
    ResolveOptions,
    resolvePathSync,
    resolveSync,
    resolveImportsSync,
    resolveModuleExportNamesSync,
    freeOwnedNames,
} from "mlly";

test("mlly: builtins, URL/path helpers, sanitize, node_modules parsing", () => {
    const alloc = std.testing.allocator;
    expect(isNodeBuiltin("fs")).toBe(true);
    expect(isNodeBuiltin("node:path/posix")).toBe(true);
    expect(isNodeBuiltin("node:test")).toBe(true);
    expect(isNodeBuiltin("test")).toBe(false);
    expect(isNodeBuiltin("lodash")).toBe(false);

    const url = try pathToFileURL(alloc, "/tmp/my file.mjs");
    defer alloc.free(url);
    expect(std.mem.eql(u8, url, "file:///tmp/my%20file.mjs")).toBe(true);

    const fp = try fileURLToPath(alloc, url);
    defer alloc.free(fp);
    expect(std.mem.eql(u8, fp, "/tmp/my file.mjs")).toBe(true);

    const clean = try sanitizeURIComponent(alloc, "foo:bar?baz", "_");
    defer alloc.free(clean);
    expect(std.mem.eql(u8, clean, "foo_bar_baz")).toBe(true);

    const clean_p = try sanitizeFilePath(alloc, "/a/b:c/d*e.js");
    defer alloc.free(clean_p);
    expect(std.mem.eql(u8, clean_p, "/a/b_c/d_e.js")).toBe(true);

    const nid = try normalizeid(alloc, "path");
    defer alloc.free(nid);
    expect(std.mem.eql(u8, nid, "node:path")).toBe(true);

    const durl = try toDataURL(alloc, "export const x = 1;");
    defer alloc.free(durl);
    expect(std.mem.startsWith(u8, durl, "data:text/javascript;base64,")).toBe(true);

    expect(std.mem.eql(u8, getProtocol("https://example.com").?, "https")).toBe(true);
    expect(getProtocol("/usr/bin/node") == null).toBe(true);

    const nm = parseNodeModulePath("/app/node_modules/@unjs/mlly/dist/index.mjs").?;
    expect(std.mem.eql(u8, nm.name, "@unjs/mlly")).toBe(true);
    expect(std.mem.eql(u8, nm.subpath, "/dist/index.mjs")).toBe(true);

    const pkg = try parsePackageName("@scope/pkg/sub/a");
    expect(pkg.is_scoped).toBe(true);
    expect(std.mem.eql(u8, pkg.package_name, "@scope/pkg")).toBe(true);
    expect(std.mem.eql(u8, pkg.package_subpath, "/sub/a")).toBe(true);
    expect(patternKeyCompare("./a/b/*", "./a/*") < 0).toBe(true);
});

test("mlly: static/dynamic/type imports, exports, and syntax detection", () => {
    const alloc = std.testing.allocator;
    const src =
        "import def, { a, b as c } from 'pkg-a';\n" ++
        "import * as ns from './ns.mjs';\n" ++
        "import type { Foo } from './types';\n" ++
        "const mod = await import('./dyn.mjs');\n" ++
        "export const x = 1;\n" ++
        "export async function run() {}\n" ++
        "export { a as alpha, beta } from './re.mjs';\n" ++
        "export type Bar = string;\n" ++
        "export default class App {}\n";

    const simps = try findStaticImports(alloc, src);
    defer alloc.free(simps);
    expect(simps.len == 2).toBe(true);
    expect(std.mem.eql(u8, simps[0].specifier, "pkg-a")).toBe(true);
    expect(std.mem.eql(u8, simps[1].specifier, "./ns.mjs")).toBe(true);

    let p0 = try parseStaticImport(alloc, simps[0]);
    defer p0.deinit(alloc);
    expect(std.mem.eql(u8, p0.default_import.?, "def")).toBe(true);
    expect(p0.named_imports.items.len == 2).toBe(true);
    expect(std.mem.eql(u8, p0.named_imports.items[1].local, "c")).toBe(true);

    let p1 = try parseStaticImport(alloc, simps[1]);
    defer p1.deinit(alloc);
    expect(std.mem.eql(u8, p1.namespaced_import.?, "ns")).toBe(true);

    const timps = try findTypeImports(alloc, src);
    defer alloc.free(timps);
    expect(timps.len == 1).toBe(true);
    expect(std.mem.eql(u8, timps[0].specifier, "./types")).toBe(true);

    const dimps = try findDynamicImports(alloc, src);
    defer alloc.free(dimps);
    expect(dimps.len == 1).toBe(true);
    expect(std.mem.eql(u8, dimps[0].expression, "'./dyn.mjs'")).toBe(true);

    let exps = try findExports(alloc, src);
    defer freeExports(alloc, &exps);
    expect(exps.len == 4).toBe(true);

    let texps = try findTypeExports(alloc, src);
    defer freeExports(alloc, &texps);
    expect(texps.len == 1).toBe(true);

    const names = try findExportNames(alloc, src);
    defer alloc.free(names);
    expect(names.len == 5).toBe(true);

    const syn = try detectSyntax(alloc, src, DetectSyntaxOptions {});
    expect(syn.has_esm).toBe(true);
    expect(syn.has_cjs).toBe(false);

    const cjs_syn = try detectSyntax(alloc, "const x = require('fs'); module.exports = x;", DetectSyntaxOptions {});
    expect(cjs_syn.has_cjs).toBe(true);
    expect(cjs_syn.has_esm).toBe(false);
});

test("mlly: filesystem resolution, resolveImportsSync, and recursive export names", () => {
    const alloc = std.testing.allocator;
    * = std.c.mkdir("/tmp/test_mlly_cp", 0o755);
    const flags = std.c.O{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true };

    const fd1 = std.c.open("/tmp/test_mlly_cp/leaf.mjs", flags, @as(std.c.mode_t, 0o644));
    expect(fd1 >= 0).toBe(true);
    const leaf_src = "export const leafVal = 42;\n";
    * = std.c.write(fd1, leaf_src.ptr, leaf_src.len);
    * = std.c.close(fd1);

    const fd2 = std.c.open("/tmp/test_mlly_cp/entry.mjs", flags, @as(std.c.mode_t, 0o644));
    expect(fd2 >= 0).toBe(true);
    const entry_src = "export * from './leaf.mjs';\nexport const entryVal = 1;\n";
    * = std.c.write(fd2, entry_src.ptr, entry_src.len);
    * = std.c.close(fd2);

    const resolved = (try resolvePathSync(alloc, "./leaf", ResolveOptions { url: "/tmp/test_mlly_cp" })).?;
    defer alloc.free(resolved);
    expect(std.mem.eql(u8, resolved, "/tmp/test_mlly_cp/leaf.mjs")).toBe(true);

    const resolved_url = (try resolveSync(alloc, "./leaf.mjs", ResolveOptions { url: "/tmp/test_mlly_cp" })).?;
    defer alloc.free(resolved_url);
    expect(std.mem.eql(u8, resolved_url, "file:///tmp/test_mlly_cp/leaf.mjs")).toBe(true);

    const rewritten = try resolveImportsSync(alloc, "import { leafVal } from './leaf.mjs';", ResolveOptions { url: "/tmp/test_mlly_cp" });
    defer alloc.free(rewritten);
    expect(std.mem.indexOf(u8, rewritten, "file:///tmp/test_mlly_cp/leaf.mjs") != null).toBe(true);

    const all_names = try resolveModuleExportNamesSync(alloc, "./entry.mjs", ResolveOptions { url: "/tmp/test_mlly_cp" });
    defer freeOwnedNames(alloc, all_names);
    expect(all_names.len == 2).toBe(true);
});
