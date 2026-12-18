// Integration tests for @cap/purgecss + cap:task replaceLiteral & serveStatic

const std = @import("std");
import { test, expect } from "cap:test";
import { purge, PurgeOptions, purgeCssPlugin } from "@cap/purgecss";
import {
    VinylPipeline,
    ServeOptions,
    buildStaticHttpResponse,
    mimeTypeForPath,
} from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/purgecss — strips unused .class/#id rules while keeping used, element, @media, @keyframes & safelist", () => {
    const alloc = std.heap.page_allocator;
    const css =
        "body { margin: 0; }\n" ++
        ".btn { color: white; }\n" ++
        ".unused-card { display: none; }\n" ++
        "#app-root { padding: 8px; }\n" ++
        "#dead-modal { opacity: 0; }\n" ++
        ".safe-keep { z-index: 99; }\n" ++
        "@media (min-width: 768px) { .btn { padding: 12px; } .dead-lg { width: 100%; } }\n" ++
        "@keyframes spin { from { opacity: 0; } to { opacity: 1; } }\n";

    const docs: [1][]const u8 = ["<div id=\"app-root\"><button class=\"btn\">OK</button></div>"];
    const safe: [1][]const u8 = ["safe-keep"];

    const out = purge(alloc, css, docs[0..], PurgeOptions{ .safelist = safe[0..] })?;
    defer alloc.free(out);

    expect(std.mem.indexOf(u8, out, "body {") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, ".btn {") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "#app-root {") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, ".safe-keep {") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "@media (min-width: 768px)") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "@keyframes spin") != null).toBe(true);

    expect(std.mem.indexOf(u8, out, ".unused-card") == null).toBe(true);
    expect(std.mem.indexOf(u8, out, "#dead-modal") == null).toBe(true);
    expect(std.mem.indexOf(u8, out, ".dead-lg") == null).toBe(true);
});

test("2. cap:task replaceLiteral + @cap/purgecss purgeCssPlugin + serveStatic SPA fallback", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_purge_serve";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_purge_serve/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_purge_serve/src/app.html", .{})?;
        f.writeStreamingAll(io, "<a href=\"\" class=\"nav-link\">Home</a>\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_purge_serve/src/style.css", .{})?;
        f.writeStreamingAll(io, ".nav-link { color: blue; }\n.ghost-rule { color: red; }\n")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, &.{ "temp/test_pkg_purge_serve/src/*" })?;
    defer pipe.deinit();

    // 1. gulp-replace equivalent: replace empty href="" -> href="javascript:;"
    * = pipe.replaceLiteral("href=\"\"", "href=\"javascript:;\"")?;
    // 2. purgecss bundle hook
    pipe.usePlugin(purgeCssPlugin(), 1)?;
    const written = pipe.dest("temp/test_pkg_purge_serve/dist")?;
    expect(written.written_count).toEqual(2);

    const out_html = cwd.readFileAlloc(io, "temp/test_pkg_purge_serve/dist/app.html", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_html);
    expect(std.mem.indexOf(u8, out_html, "href=\"javascript:;\"") != null).toBe(true);

    const out_css = cwd.readFileAlloc(io, "temp/test_pkg_purge_serve/dist/style.css", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_css);
    expect(std.mem.indexOf(u8, out_css, ".nav-link") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_css, ".ghost-rule") == null).toBe(true);

    // 3. serveStatic HTTP response (direct asset + SPA fallback to app.html + CORS + no-cache)
    const opts = ServeOptions{
        .root = "temp/test_pkg_purge_serve/dist",
        .spa_index = "app.html",
        .cors = true,
        .no_cache = true,
    };
    expect(std.mem.eql(u8, mimeTypeForPath("style.css"), "text/css; charset=utf-8")).toBe(true);

    const resp_css = buildStaticHttpResponse(alloc, opts, "/style.css")?;
    defer alloc.free(resp_css);
    expect(std.mem.indexOf(u8, resp_css, "200 OK") != null).toBe(true);
    expect(std.mem.indexOf(u8, resp_css, "Access-Control-Allow-Origin: *") != null).toBe(true);
    expect(std.mem.indexOf(u8, resp_css, "Cache-Control: no-cache") != null).toBe(true);
    expect(std.mem.indexOf(u8, resp_css, ".nav-link") != null).toBe(true);

    const resp_spa = buildStaticHttpResponse(alloc, opts, "/dashboard/users?tab=1")?;
    defer alloc.free(resp_spa);
    expect(std.mem.indexOf(u8, resp_spa, "200 OK") != null).toBe(true);
    expect(std.mem.indexOf(u8, resp_spa, "href=\"javascript:;\"") != null).toBe(true);
});
