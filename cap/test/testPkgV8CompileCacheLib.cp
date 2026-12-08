import {
    FileSystemBlobStore,
    NativeCompileCache,
    slashEscape,
    stripShebang,
    supportsCachedData,
    install,
    InstallOptions
} from "v8-compile-cache-lib";
import { exists, remove, rmdir } from "cap:fs";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const esc = try slashEscape(allocator, "/a/b\\c:z");
    defer allocator.free(esc);
    if (!std.mem.eql(u8, esc, "zSazSbzBczCzZ")) return error.BadSlashEscape;

    const stripped = stripShebang("#!/usr/bin/env node\nconsole.log(1);");
    if (!std.mem.eql(u8, stripped, "\nconsole.log(1);")) return error.BadShebang;
    if (!supportsCachedData()) return error.ExpectedCachedData;

    const testDir = "/tmp/cp_test_v8_compile_cache_lib";
    if (exists("/tmp/cp_test_v8_compile_cache_lib/app.BLOB")) remove("/tmp/cp_test_v8_compile_cache_lib/app.BLOB");
    if (exists("/tmp/cp_test_v8_compile_cache_lib/app.MAP")) remove("/tmp/cp_test_v8_compile_cache_lib/app.MAP");
    if (exists("/tmp/cp_test_v8_compile_cache_lib/app.LOCK")) remove("/tmp/cp_test_v8_compile_cache_lib/app.LOCK");
    if (exists("/tmp/cp_test_v8_compile_cache_lib/mod.BLOB")) remove("/tmp/cp_test_v8_compile_cache_lib/mod.BLOB");
    if (exists("/tmp/cp_test_v8_compile_cache_lib/mod.MAP")) remove("/tmp/cp_test_v8_compile_cache_lib/mod.MAP");
    if (exists("/tmp/cp_test_v8_compile_cache_lib/mod.LOCK")) remove("/tmp/cp_test_v8_compile_cache_lib/mod.LOCK");
    if (exists(testDir)) rmdir(testDir);

    {
        let store = try FileSystemBlobStore.init(allocator, testDir, "app");
        defer store.deinit();
        if (store.isDirty()) return error.ExpectedClean;
        try store.set("a.js", "hash1", "bytecode-aaa");
        try store.set("b.js", "hash2", "bytecode-bbb");
        if (!store.isDirty()) return error.ExpectedDirty;
        if (!store.has("a.js", "hash1")) return error.ExpectedHas;
        if (store.has("a.js", "wrong")) return error.ExpectedMismatch;
        const got = store.get("a.js", "hash1") orelse return error.ExpectedGet;
        if (!std.mem.eql(u8, got, "bytecode-aaa")) return error.BadGet;
        const saved = try store.save();
        if (!saved) return error.ExpectedSaved;
        if (store.isDirty()) return error.ExpectedCleanAfterSave;
    }

    {
        let store2 = try FileSystemBlobStore.init(allocator, testDir, "app");
        defer store2.deinit();
        if (!store2.has("a.js", "hash1")) return error.ExpectedReloadedA;
        if (!store2.has("b.js", "hash2")) return error.ExpectedReloadedB;
        const got2 = store2.get("b.js", "hash2") orelse return error.ExpectedReloadedVal;
        if (!std.mem.eql(u8, got2, "bytecode-bbb")) return error.BadReloadedVal;
        store2.delete("b.js");
        if (store2.has("b.js", "hash2")) return error.ExpectedDeleted;
    }

    let maybeHandle = try install(allocator, InstallOptions { cacheDir: testDir, prefix: "mod" });
    if (maybeHandle == null) return error.ExpectedHandle;
    let handle = maybeHandle.?;
    defer handle.deinit();
    handle.cache.setCacheStore(&handle.store);

    const r1 = try handle.cache.moduleCompile(allocator, "index.js", "#!/usr/bin/env node\nmodule.exports = 42;");
    defer allocator.free(r1.wrapper);
    if (r1.cacheHit) return error.ExpectedMissFirst;
    const r2 = try handle.cache.moduleCompile(allocator, "index.js", "#!/usr/bin/env node\nmodule.exports = 42;");
    defer allocator.free(r2.wrapper);
    if (!r2.cacheHit) return error.ExpectedHitSecond;
}
