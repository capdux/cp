// Integration tests for @cap/biome — native Rust Biome formatter + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    formatJs,
    formatJson,
    biomeFormatPlugin,
} from "@cap/biome";
import { VinylPipeline } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

test("1. @cap/biome — version & TypeScript/JS formatting", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "biome-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const messy_ts = "export   function  add(a:number,b:number):number{return a+b;}\n";

    const formatted = formatJs(alloc, messy_ts, "math.ts")?;
    defer alloc.free(formatted);

    expect(formatted.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "export function add(a: number, b: number): number") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "return a + b;") != null).toBe(true);
});

test("2. @cap/biome — JSON formatting", () => {
    const alloc = std.heap.page_allocator;
    const messy_json = "{\"name\":\"cp\",\"version\":1,\"features\":[\"fast\",\"safe\"]}";

    const formatted = formatJson(alloc, messy_json)?;
    defer alloc.free(formatted);

    expect(formatted.len > messy_json.len).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "\"name\": \"cp\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "\"version\": 1") != null).toBe(true);
});

test("3. @cap/biome + cap:task — 4-thread parallel JS/TS/JSON formatting", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_biome_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_biome_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    {
        let f = cwd.createFile(io, "temp/test_pkg_biome_mt/src/a.ts", .{})?;
        f.writeStreamingAll(io, "const   x:number=1+2;\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_biome_mt/src/b.tsx", .{})?;
        f.writeStreamingAll(io, "export const App=()=>(<div>hi</div>);\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_biome_mt/src/c.js", .{})?;
        f.writeStreamingAll(io, "function   greet(name){return   'hi '+name;}\n")?;
        f.close(io);
    }
    {
        let f = cwd.createFile(io, "temp/test_pkg_biome_mt/src/d.json", .{})?;
        f.writeStreamingAll(io, "{\"ok\":true,\"count\":42}")?;
        f.close(io);
    }

    let pipe = VinylPipeline.src(alloc, "temp/test_pkg_biome_mt/src", "*")?;
    defer pipe.deinit();

    pipe.usePlugin(biomeFormatPlugin(), 4)?;
    const written = pipe.dest("temp/test_pkg_biome_mt/dist")?;
    expect(written).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_biome_mt/dist/a.ts", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(std.mem.indexOf(u8, out_a, "const x: number = 1 + 2;") != null).toBe(true);

    const out_d = cwd.readFileAlloc(io, "temp/test_pkg_biome_mt/dist/d.json", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_d);
    expect(std.mem.indexOf(u8, out_d, "\"ok\": true") != null).toBe(true);
});
