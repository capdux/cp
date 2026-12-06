// Integration tests for @cap/tailwind — native Rust Tailwind CSS v4 + tailwindcss-oxide + cap:task plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    compile,
    scanAndCompile,
    DEFAULT_MINIFY_OPTS,
    DEFAULT_DEV_OPTS,
    tailwindPlugin,
} from "@cap/tailwind";
import { VinylPipeline } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/tailwind — version & direct v4 @import + @theme + utility compilation", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "tailwindcss-4")).toBe(true);

    const alloc = std.heap.page_allocator;
    const input_css =
        "@import \"tailwindcss\";\n" ++
        "@theme { --color-brand: #3b82f6; }\n";
    const candidates = "flex items-center px-4 py-2 text-white bg-brand rounded-lg";

    const out = compile(alloc, input_css, candidates, DEFAULT_DEV_OPTS)?;
    defer alloc.free(out);

    expect(std.mem.indexOf(u8, out, ".flex") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "display: flex") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, ".items-center") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "--color-brand") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, ".bg-brand") != null).toBe(true);
});

test("2. @cap/tailwind — tailwindcss-oxide directory scan + LightningCSS minify", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_tw_scan";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, dir)?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_tw_scan/index.html", .{})?;
        f.writeStreamingAll(io, "<div class=\"grid grid-cols-2 gap-4 font-bold\">Hello</div>\n")?;
        f.close(io);
    }

    const out = scanAndCompile(alloc, "@import \"tailwindcss\";\n", dir, DEFAULT_MINIFY_OPTS)?;
    defer alloc.free(out);

    expect(std.mem.indexOf(u8, out, ".grid{display:grid}") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, ".font-bold") != null).toBe(true);
});

test("3. @cap/tailwind + cap:task — VinylPipeline.usePlugin(tailwindPlugin(), 2)", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_tw_task";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_tw_task/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_tw_task/src/app.tsx", .{})?;
        f.writeStreamingAll(io, "export const App = () => <main className=\"flex gap-2 p-4\">Hi</main>;\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_tw_task/src/app.css", .{})?;
        f.writeStreamingAll(io, "@import \"tailwindcss\";\n")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_tw_task/src", "*.css")?;
    defer pipe.deinit();

    pipe.usePlugin(tailwindPlugin(), 2)?;
    const written = pipe.dest("temp/test_pkg_tw_task/dist")?;
    expect(written).toEqual(1);

    const out_css = cwd.readFileAlloc(io, "temp/test_pkg_tw_task/dist/app.css", alloc, .limited(256 * 1024))?;
    defer alloc.free(out_css);
    expect(std.mem.indexOf(u8, out_css, ".flex{display:flex}") != null).toBe(true);
    expect(std.mem.indexOf(u8, out_css, ".p-4") != null).toBe(true);
});
