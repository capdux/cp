// Tests for pretty-error (npm/pretty-error@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PrettyError,
    ParsedError,
    ErrorInput,
    TraceItem,
    PrettyErrorConfig,
    AliasRule,
    stripModuleExportsFilter,
    isNodePath,
    hasAnsi,
    stripAnsi,
    rectifyPath,
} from "pretty-error";

fn skipAnonymous(item: *const TraceItem, idx: usize): bool {
    * = idx;
    if (w := item.what) {
        return std.mem.indexOf(u8, w, "anonymous") != null;
    }
    return false;
}

fn addExtraNote(alloc: std.mem.Allocator, item: *TraceItem, idx: usize) {
    * = alloc;
    if (idx == 0) {
        item.extra = "frame #0 note";
    }
}

test("pretty-error: parses V8 stack trace, node_modules rectification, and node paths", () => {
    const alloc = std.testing.allocator;
    expect(isNodePath("fs.js")).toBe(true);
    expect(isNodePath("app.js")).toBe(false);

    const stack =
        "TypeError: Cannot read property 'x' of null\n" ++
        "    at Object.module.exports.run (/srv/myapp/src/server.js:42:15)\n" ++
        "    at Layer.handle (/srv/myapp/node_modules/express/lib/router/layer.js:95:5)\n" ++
        "    at Module._compile (module.js:456:26)\n" ++
        "    at Error (<anonymous>)";

    let pe = try ParsedError.initFromStack(alloc, stack);
    defer pe.deinit();

    expect(std.mem.eql(u8, pe.kind, "TypeError")).toBe(true);
    expect(std.mem.eql(u8, pe.message, "Cannot read property 'x' of null")).toBe(true);
    expect(pe.trace.items.len).toBe(3);

    expect(std.mem.eql(u8, pe.trace.items[0].file.?, "server.js")).toBe(true);
    expect(pe.trace.items[0].line).toBe(42);
    expect(pe.trace.items[0].col).toBe(15);

    expect(std.mem.eql(u8, pe.trace.items[1].package_name, "express")).toBe(true);
    expect(std.mem.eql(u8, pe.trace.items[1].shortened_path.?, "[myapp]/[express]/lib/router/layer.js")).toBe(true);

    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const r = try rectifyPath(arena.allocator(), "/a/b/node_modules/foo/node_modules/bar/index.js", "root");
    expect(std.mem.eql(u8, r.path, "[root]/[foo]/[bar]/index.js")).toBe(true);
    expect(r.packages.len).toBe(3);
});

test("pretty-error: renders ANSI-styled and plain output with skip, alias, and filter rules", () => {
    const alloc = std.testing.allocator;
    const stack =
        "RangeError: index out of bounds\n" ++
        "    at Object.module.exports.handler (/srv/myapp/src/index.js:12:4)\n" ++
        "    at anonymous (/srv/myapp/src/anon.js:3:1)\n" ++
        "    at Express.run (/srv/myapp/node_modules/express/index.js:10:2)\n" ++
        "    at FS.read (fs.js:88:12)";

    let pr = PrettyError.init(alloc);
    defer pr.deinit();

    const aliases: [1]AliasRule = [
        AliasRule { pattern: "/srv/myapp", replacement: "~app" },
    ];
    const skip_pkgs: [1][]const u8 = ["express"];
    * = try pr.config(PrettyErrorConfig {
        max_items: 10,
        use_colors: true,
        skip_node_files: true,
        skip_packages: skip_pkgs[0..1],
        aliases: aliases[0..1],
    });
    * = try pr.skip(&skipAnonymous);
    * = try pr.filter(&stripModuleExportsFilter);
    * = try pr.filter(&addExtraNote);

    const colored = try pr.renderStack(stack);
    defer alloc.free(colored);
    expect(hasAnsi(colored)).toBe(true);

    // Verify ANSI stripping via cap:ansi produces clean readable trace
    let stripped_buf = try alloc.alloc(u8, colored.len);
    defer alloc.free(stripped_buf);
    const plain = stripAnsi(colored, stripped_buf).?;
    expect(std.mem.indexOf(u8, plain, "RangeError: index out of bounds") != null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "index.js:12") != null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "Object - handler") != null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "~app/src/index.js:12:4") != null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "frame #0 note") != null).toBe(true);
    // Skipped frames must not appear
    expect(std.mem.indexOf(u8, plain, "anon.js") == null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "express") == null).toBe(true);
    expect(std.mem.indexOf(u8, plain, "fs.js") == null).toBe(true);

    // withoutColors() produces zero ANSI escapes
    * = pr.withoutColors();
    const no_color = try pr.render(ErrorInput {
        kind: "CustomError",
        wrapper: "Wrapped",
        message: "something failed",
        stack: stack,
    });
    defer alloc.free(no_color);
    expect(hasAnsi(no_color)).toBe(false);
    expect(std.mem.indexOf(u8, no_color, "Wrapped CustomError: something failed") != null).toBe(true);
});
