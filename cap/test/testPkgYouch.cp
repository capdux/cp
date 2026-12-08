import {
    Youch,
    YouchOptions,
    RequestInfo,
    HeaderEntry,
    ErrorInput,
    MetadataRow,
    htmlEscape,
    stripAnsi,
    wordWrap,
    WordWrapOptions,
    buildEditorHref,
    detectLanguage,
    parseCookieHeader,
    StackFrame,
    SourceContent,
} from "../../packages/youch/src/index.cp";
const std = @import("std");

fn mockSourceLoader(allocator: std.mem.Allocator, frame: StackFrame): SourceContent? {
    * = frame;
    const src = "fn main() {\n  const x = 1;\n  throwError();\n  return x;\n}\n";
    const dup = allocator.dupe(u8, src) catch return null;
    return SourceContent{ contents: dup, owned: true };
}

fn testHelpers(alloc: std.mem.Allocator): !void {
    const esc = try htmlEscape(alloc, "a < b & c > d");
    defer alloc.free(esc);
    try std.testing.expectEqualStrings("a &lt; b &amp; c &gt; d", esc);

    const stripped = try stripAnsi(alloc, "\x1b[31mhello\x1b[0m world");
    defer alloc.free(stripped);
    try std.testing.expectEqualStrings("hello world", stripped);

    const wrapped = try wordWrap(alloc, "hello world from youch", WordWrapOptions{ width: 12, indent: "  " });
    defer alloc.free(wrapped);
    try std.testing.expect(std.mem.indexOf(u8, wrapped, "\n  ") != null);

    const href = try buildEditorHref(alloc, "vscode", "/app/index.js", 42);
    defer alloc.free(href);
    try std.testing.expectEqualStrings("vscode://file//app/index.js:42", href);

    try std.testing.expectEqualStrings("ts", detectLanguage("/src/app.ts"));
    try std.testing.expectEqualStrings("plain", detectLanguage("/src/file.unknown"));

    const cookies = try parseCookieHeader(alloc, "sid=abc123; theme=\"dark\"");
    defer alloc.free(cookies);
    try std.testing.expectEqual(@as(usize, 2), cookies.len);
    try std.testing.expectEqualStrings("sid", cookies[0].name);
    try std.testing.expectEqualStrings("dark", cookies[1].value);
}

fn testYouchRendering(alloc: std.mem.Allocator): !void {
    let youch = try Youch.init(alloc);
    defer youch.deinit(alloc);
    youch.defineSourceLoader(mockSourceLoader);
    try youch.templates.injectStyles(alloc, ".custom { color: red; }");
    try youch.metadata.addRow(alloc, "App", "env", MetadataRow{ key: "NODE_ENV", value: "test" });

    const err_in = ErrorInput{
        name: "TypeError",
        message: "Cannot read property 'foo' of undefined",
        stack: "TypeError: Cannot read property 'foo' of undefined\n    at boom (/app/src/main.js:3:3)\n    at node:internal/main:1:1",
        hint: "Check <b>null</b> guard",
        cause: "upstream timeout",
    };

    const headers: [2]HeaderEntry = [
        HeaderEntry{ key: "host", value: "localhost:3000" },
        HeaderEntry{ key: "cookie", value: "session=xyz; mode=dev" },
    ];
    const html = try youch.toHTML(alloc, err_in, YouchOptions{
        title: "Oops",
        ide: "vscode",
        cwd: "/app",
        csp_nonce: "nonce123",
        request: RequestInfo{
            url: "/api/users",
            method: "GET",
            headers: &headers,
        },
    });
    defer alloc.free(html);
    try std.testing.expect(std.mem.indexOf(u8, html, "<!DOCTYPE html>") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, "TypeError") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, "nonce=\"nonce123\"") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, ".custom { color: red; }") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, "Error Cause") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, "upstream timeout") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, "/api/users") != null);
    try std.testing.expect(std.mem.indexOf(u8, html, "throwError()") != null);

    const ansi = try youch.toANSI(alloc, err_in, YouchOptions{ cwd: "/app" });
    defer alloc.free(ansi);
    try std.testing.expect(std.mem.indexOf(u8, ansi, "TypeError") != null);
    try std.testing.expect(std.mem.indexOf(u8, ansi, "[CAUSE]") != null);
    try std.testing.expect(std.mem.indexOf(u8, ansi, "throwError()") != null);

    let parsed = try youch.toJSON(alloc, err_in, YouchOptions{});
    defer parsed.deinit(alloc);
    try std.testing.expectEqualStrings("TypeError", parsed.name);
    try std.testing.expect(parsed.frames.len >= 1);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testHelpers(alloc);
    try testYouchRendering(alloc);
}
