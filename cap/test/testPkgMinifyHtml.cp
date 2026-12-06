// Integration tests for @cap/minify-html — native Rust minify-html C-ABI + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    minify,
    DEFAULT_MINIFY_OPTS,
    minifyHtmlPlugin,
} from "@cap/minify-html";
import { VinylPipeline } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/minify-html — version, HTML + inline JS/CSS minification", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "minify-html-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const html_src =
        "<!DOCTYPE html>\n" ++
        "<html>\n" ++
        "  <head>\n" ++
        "    <!-- remove this comment -->\n" ++
        "    <style>\n" ++
        "      body { color: #ffffff; margin: 0px 0px; }\n" ++
        "    </style>\n" ++
        "  </head>\n" ++
        "  <body>\n" ++
        "    <div class=\"app\">  Hello   World  </div>\n" ++
        "    <script>\n" ++
        "      function greet(name) {\n" ++
        "        const msg = 'hi ' + name;\n" ++
        "        return msg;\n" ++
        "      }\n" ++
        "    </script>\n" ++
        "  </body>\n" ++
        "</html>\n";

    const out = minify(alloc, html_src, DEFAULT_MINIFY_OPTS)?;
    defer alloc.free(out);

    expect(out.len > 0).toBe(true);
    expect(out.len < html_src.len).toBe(true);
    // Comment stripped
    expect(std.mem.indexOf(u8, out, "remove this comment") == null).toBe(true);
    // Inline CSS & JS preserved and minified
    expect(std.mem.indexOf(u8, out, "Hello World") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "greet") != null).toBe(true);
});

test("2. @cap/minify-html + cap:task — 4-thread parallel HTML minification", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_mhtml_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_mhtml_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const paths: [4][]const u8 = [
        "temp/test_pkg_mhtml_mt/src/a.html",
        "temp/test_pkg_mhtml_mt/src/b.html",
        "temp/test_pkg_mhtml_mt/src/c.htm",
        "temp/test_pkg_mhtml_mt/src/d.html",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(
            io,
            "<!DOCTYPE html><html><head><style>body { color: #ff0000; }</style></head>" ++
                "<body><!-- cmt --><p>  Page  </p><script>let x = 1 + 2; console.log(x);</script></body></html>\n",
        )?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_mhtml_mt/src", "*.htm*")?;
    defer pipe.deinit();

    pipe.usePlugin(minifyHtmlPlugin(), 4)?;
    const written = pipe.dest("temp/test_pkg_mhtml_mt/dist")?;
    expect(written).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_mhtml_mt/dist/a.html", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.indexOf(u8, out_a, "<!-- cmt -->") == null).toBe(true);
    expect(std.mem.indexOf(u8, out_a, "Page") != null).toBe(true);

    const out_c = cwd.readFileAlloc(io, "temp/test_pkg_mhtml_mt/dist/c.htm", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_c);
    expect(std.mem.indexOf(u8, out_c, "<!-- cmt -->") == null).toBe(true);
});
