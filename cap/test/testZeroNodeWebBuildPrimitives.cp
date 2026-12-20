// Origin: Track B Verification Test for Zero-Node Web Build Primitives (Brotli q=10..11, Gzip L12, WebModuleManifest)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import { exists, remove, rmdir } from "cap:fs";

import {
    Brotli,
    BrotliError,
    brotliCompressWithQuality,
    brotliDecompress,
} from "cap:pack";

import {
    ZlibLevel,
    ZlibOptions,
    ZlibError,
    gzipCompressLevel,
    gunzipSync,
} from "cap:zlib";

import {
    WEB_MODULES_DIR,
    WebModuleError,
    WebEsmSpec,
    WebModuleManifest,
    buildEsmCdnUrl,
    localWebModulePath,
} from "cap:pkg";

fn buildRealisticWebAsset(alloc: std.mem.Allocator): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    const header =
        "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">" ++
        "<title>CapClaw Zero-Node Console</title>" ++
        "<script type=\"importmap\">{\"imports\":{\"solid-js\":\"/_web_modules/solid-js@2.0.5.mjs\"}}</script>" ++
        "</head><body><div id=\"app\"></div><script type=\"module\">\n" ++
        "import { createSignal, createEffect, For } from \"solid-js\";\n" ++
        "import { render } from \"solid-js/web\";\n";
    out.appendSlice(alloc, header)?;

    // Realistic repeated component & reactive handler blocks typical of JS/HTML bundles
    let i: usize = 0;
    while (i < 48) : (i += 1) {
        const block =
            "export function AgentCardPanel(props) {\n" ++
            "  const [status, setStatus] = createSignal(props.initialStatus ?? \"idle\");\n" ++
            "  const [latencyMs, setLatencyMs] = createSignal(0);\n" ++
            "  createEffect(() => {\n" ++
            "    if (props.stream && props.stream.connected) {\n" ++
            "      setStatus(\"streaming\");\n" ++
            "      setLatencyMs(props.stream.lastRttMs || 12);\n" ++
            "    }\n" ++
            "  });\n" ++
            "  return { tag: \"section\", className: \"agent-card\", status: status(), latency: latencyMs() };\n" ++
            "}\n";
        out.appendSlice(alloc, block)?;
    }

    out.appendSlice(alloc, "</script></body></html>\n")?;
    return out.toOwnedSlice(alloc);
}

fn mockEsmFetcher(
    alloc: std.mem.Allocator,
    url: []const u8,
    ctx: usize,
): ([]u8) ! WebModuleError {
    if (ctx != 42) {
        return WebModuleError.FetchFailed;
    }
    if (std.mem.indexOf(u8, url, "solid-js@2.0.5/web") != null) {
        return alloc.dupe(
            u8,
            "export function render(code, el) { el.textContent = String(code()); }\n",
        ) catch return WebModuleError.OutOfMemory;
    }
    if (std.mem.indexOf(u8, url, "solid-js@2.0.5") != null) {
        return alloc.dupe(
            u8,
            "export function createSignal(v) { let s = v; return [() => s, (n) => { s = n; }]; }\n",
        ) catch return WebModuleError.OutOfMemory;
    }
    return WebModuleError.FetchFailed;
}

fn isBrotliErr(res: ([]u8) ! BrotliError, expected: BrotliError, alloc: std.mem.Allocator): bool {
    const buf = res catch |e| return e == expected;
    alloc.free(buf);
    return false;
}

fn isZlibErr(res: ([]u8) ! ZlibError, expected: ZlibError, alloc: std.mem.Allocator): bool {
    const buf = res catch |e| return e == expected;
    alloc.free(buf);
    return false;
}

fn isWebModErr(res: ([]u8) ! WebModuleError, expected: WebModuleError, alloc: std.mem.Allocator): bool {
    const buf = res catch |e| return e == expected;
    alloc.free(buf);
    return false;
}

fn testBrotliQuality(): !void {
    let dbg = std.heap.DebugAllocator(.{}){};
    defer if (dbg.deinit() != .ok) { @panic("memory leak detected"); }
    const alloc = dbg.allocator();

    const payload = buildRealisticWebAsset(alloc)?;
    defer alloc.free(payload);

    // Invalid quality rejection
    expect_eq(isBrotliErr(brotliCompressWithQuality(alloc, payload, -1), BrotliError.InvalidQuality, alloc), true);
    expect_eq(isBrotliErr(brotliCompressWithQuality(alloc, payload, 12), BrotliError.InvalidQuality, alloc), true);

    const c1 = brotliCompressWithQuality(alloc, payload, 1)?;
    defer alloc.free(c1);
    const c6 = brotliCompressWithQuality(alloc, payload, 6)?;
    defer alloc.free(c6);
    const c10 = brotliCompressWithQuality(alloc, payload, 10)?;
    defer alloc.free(c10);
    const c11 = Brotli.compressWithQuality(alloc, payload, 11)?;
    defer alloc.free(c11);

    // Verify lossless round-trip for every quality level
    const d1 = brotliDecompress(alloc, c1)?;
    defer alloc.free(d1);
    expect_eq(std.mem.eql(u8, payload, d1), true);

    const d6 = brotliDecompress(alloc, c6)?;
    defer alloc.free(d6);
    expect_eq(std.mem.eql(u8, payload, d6), true);

    const d10 = brotliDecompress(alloc, c10)?;
    defer alloc.free(d10);
    expect_eq(std.mem.eql(u8, payload, d10), true);

    const d11 = brotliDecompress(alloc, c11)?;
    defer alloc.free(d11);
    expect_eq(std.mem.eql(u8, payload, d11), true);

    // Verify real compression and q=10..11 <= q=6 <= q=1 (and well below raw payload)
    expect_eq(c1.len < payload.len / 2, true);
    expect_eq(c10.len <= c6.len, true);
    expect_eq(c11.len <= c10.len, true);

    std.debug.print(
        "[Brotli] raw={d}B q1={d}B q6={d}B q10={d}B q11={d}B\n",
        .{ payload.len, c1.len, c6.len, c10.len, c11.len },
    );
}

fn testGzipLevel12(): !void {
    let dbg = std.heap.DebugAllocator(.{}){};
    defer if (dbg.deinit() != .ok) { @panic("memory leak detected"); }
    const alloc = dbg.allocator();

    const payload = buildRealisticWebAsset(alloc)?;
    defer alloc.free(payload);

    // Verify enum value preservation & Ultra=12
    expect_eq(@intFromEnum(ZlibLevel.Ultra), 12 as u8);

    // Invalid level rejection
    expect_eq(isZlibErr(gzipCompressLevel(alloc, payload, 13), ZlibError.InvalidLevel, alloc), true);

    const g0 = gzipCompressLevel(alloc, payload, 0)?;
    defer alloc.free(g0);
    const g6 = gzipCompressLevel(alloc, payload, 6)?;
    defer alloc.free(g6);
    const g12 = gzipCompressLevel(alloc, payload, 12)?;
    defer alloc.free(g12);

    // Verify RFC 1952 magic + XFL=2 on level 12
    expect_eq(g12.len >= 18, true);
    expect_eq(g12[0], 0x1f as u8);
    expect_eq(g12[1], 0x8b as u8);
    expect_eq(g12[2], 0x08 as u8);
    expect_eq(g12[8], 2 as u8);

    // Verify lossless round-trip via gunzipSync
    const u0 = gunzipSync(alloc, g0, ZlibOptions{})?;
    defer alloc.free(u0);
    expect_eq(std.mem.eql(u8, payload, u0), true);

    const u6 = gunzipSync(alloc, g6, ZlibOptions{})?;
    defer alloc.free(u6);
    expect_eq(std.mem.eql(u8, payload, u6), true);

    const u12 = gunzipSync(alloc, g12, ZlibOptions{})?;
    defer alloc.free(u12);
    expect_eq(std.mem.eql(u8, payload, u12), true);

    // Verify compression ratio (level 12 <= level 6 < level 0)
    expect_eq(g12.len <= g6.len, true);
    expect_eq(g12.len < g0.len / 2, true);

    std.debug.print(
        "[Gzip] raw={d}B L0={d}B L6={d}B L12={d}B (XFL={d})\n",
        .{ payload.len, g0.len, g6.len, g12.len, g12[8] },
    );
}

fn testWebModuleManifest(): !void {
    let dbg = std.heap.DebugAllocator(.{}){};
    defer if (dbg.deinit() != .ok) { @panic("memory leak detected"); }
    const alloc = dbg.allocator();

    expect_eq(std.mem.eql(u8, "cap_modules", WEB_MODULES_DIR), true);

    const spec_core = WebEsmSpec{
        name: "solid-js",
        version: "2.0.5",
    };
    const spec_web = WebEsmSpec{
        name: "solid-js",
        version: "2.0.5",
        subpath: "web",
    };

    const url_core = buildEsmCdnUrl(alloc, spec_core)?;
    defer alloc.free(url_core);
    expect_eq(std.mem.eql(u8, "https://esm.sh/solid-js@2.0.5?bundle&target=es2022", url_core), true);

    const url_web = buildEsmCdnUrl(alloc, spec_web)?;
    defer alloc.free(url_web);
    expect_eq(std.mem.eql(u8, "https://esm.sh/solid-js@2.0.5/web?bundle&target=es2022", url_web), true);

    // Path traversal rejection
    const bad_name = WebEsmSpec{ name: "../etc/passwd", version: "1.0.0" };
    expect_eq(isWebModErr(localWebModulePath(alloc, "/tmp/proj", bad_name), WebModuleError.PathTraversal, alloc), true);

    const bad_sub = WebEsmSpec{ name: "solid-js", version: "2.0.5", subpath: "../../escape" };
    expect_eq(isWebModErr(localWebModulePath(alloc, "/tmp/proj", bad_sub), WebModuleError.PathTraversal, alloc), true);

    // Clean unified cap_modules/ local path formatting
    const local_core = localWebModulePath(alloc, "/tmp/proj", spec_core)?;
    defer alloc.free(local_core);
    expect_eq(std.mem.eql(u8, "/tmp/proj/cap_modules/solid-js/index.mjs", local_core), true);

    const local_web = localWebModulePath(alloc, "/tmp/proj", spec_web)?;
    defer alloc.free(local_web);
    expect_eq(std.mem.eql(u8, "/tmp/proj/cap_modules/solid-js/web.mjs", local_web), true);

    // Offline deterministic sync into unified cap_modules/ + cap.json ("type":"web") + SHA-256 disk caching
    const tmp_root = "/tmp/cp_zero_node_web_modules_test";
    const tmp_core = "/tmp/cp_zero_node_web_modules_test/cap_modules/solid-js/index.mjs";
    const tmp_web = "/tmp/cp_zero_node_web_modules_test/cap_modules/solid-js/web.mjs";
    const tmp_cap_json = "/tmp/cp_zero_node_web_modules_test/cap_modules/solid-js/cap.json";
    const tmp_pkg_dir = "/tmp/cp_zero_node_web_modules_test/cap_modules/solid-js";
    const tmp_cm_dir = "/tmp/cp_zero_node_web_modules_test/cap_modules";
    if (exists(tmp_core)) { remove(tmp_core); }
    if (exists(tmp_web)) { remove(tmp_web); }
    if (exists(tmp_cap_json)) { remove(tmp_cap_json); }
    if (exists(tmp_pkg_dir)) { rmdir(tmp_pkg_dir); }
    if (exists(tmp_cm_dir)) { rmdir(tmp_cm_dir); }
    if (exists(tmp_root)) { rmdir(tmp_root); }
    defer {
        if (exists(tmp_core)) { remove(tmp_core); }
        if (exists(tmp_web)) { remove(tmp_web); }
        if (exists(tmp_cap_json)) { remove(tmp_cap_json); }
        if (exists(tmp_pkg_dir)) { rmdir(tmp_pkg_dir); }
        if (exists(tmp_cm_dir)) { rmdir(tmp_cm_dir); }
        if (exists(tmp_root)) { rmdir(tmp_root); }
    }

    const specs: [2]WebEsmSpec = [spec_core, spec_web];

    let manifest = WebModuleManifest.init();
    defer manifest.deinit(alloc);

    // Cold sync: fetches both modules and emits cap_modules/solid-js/cap.json with "type":"web"
    const fetched_cold = manifest.syncWithFetcher(alloc, tmp_root, &specs, mockEsmFetcher, 42)?;
    expect_eq(fetched_cold, 2 as usize);
    expect_eq(manifest.count(), 2 as usize);
    expect_eq(exists(tmp_cap_json), true);

    // Warm sync: reuses cached files on disk via SHA-256 without invoking fetcher (even with failing ctx=0)
    const fetched_warm = manifest.syncWithFetcher(alloc, tmp_root, &specs, mockEsmFetcher, 0)?;
    expect_eq(fetched_warm, 0 as usize);

    if (entry_core := manifest.findBySpecifier("solid-js")) {
        expect_eq(entry_core.sha256_hex.len, 64 as usize);
        expect_eq(entry_core.size_bytes > 0, true);
    } else {
        expect_eq(false, true);
    }

    const import_map = manifest.emitImportMapJson(alloc, "/cap_modules")?;
    defer alloc.free(import_map);
    expect_eq(
        std.mem.eql(
            u8,
            "{\"imports\":{\"solid-js\":\"/cap_modules/solid-js/index.mjs\",\"solid-js/web\":\"/cap_modules/solid-js/web.mjs\"}}",
            import_map,
        ),
        true,
    );
}

test("Deliverable 1: Brotli quality 1/6/10/11 lossless round-trip, ratio, invalid quality & 0B leak", () => {
    testBrotliQuality() catch unreachable;
});

test("Deliverable 2: Gzip level 0/6/12 RFC 1952 XFL=2, lossless gunzipSync, invalid level & 0B leak", () => {
    testGzipLevel12() catch unreachable;
});

test("Deliverable 3: WebModuleManifest CDN URL, traversal guard, SHA-256 cache & importmap JSON (0B leak)", () => {
    testWebModuleManifest() catch unreachable;
});
