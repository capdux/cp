// Source: @cap/html5ever integration tests (Servo html5ever + markup5ever_rcdom)
// Integration tests for @cap/html5ever — native Rust Servo HTML5 parser, RcDom rewriter & serializer

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    parseAndSerialize,
    rewriteIndexHtml,
    extractAssetLinks,
} from "@cap/html5ever";

fn main() {
    test("1. @cap/html5ever — version check", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "html5ever-")).toBe(true);
    });

    test("2. @cap/html5ever — spec-compliant HTML5 parse & serialize round-trip", () => {
        const alloc = std.heap.page_allocator;
        // Malformed/implicit HTML5 markup should be normalized per WHATWG HTML5 spec
        const raw = "<!DOCTYPE html><title>Hello</title><p>One<p>Two<div id=app><span>OK</span></div>";

        const out = parseAndSerialize(alloc, raw) catch unreachable;
        defer alloc.free(out);

        expect(std.mem.indexOf(u8, out, "<!DOCTYPE html>") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "<head><title>Hello</title></head>") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "<body><p>One</p><p>Two</p><div id=\"app\"><span>OK</span></div></body>") != null).toBe(true);
    });

    test("3. @cap/html5ever — rewriteIndexHtml injects base, importmap, css, and module entry", () => {
        const alloc = std.heap.page_allocator;
        const html = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>CapClaw</title></head><body><div id=\"root\"></div></body></html>";
        const importmap = "{\"imports\":{\"lit\":\"/vendor/lit.js\"}}";

        const out = rewriteIndexHtml(
            alloc,
            html,
            "/ui/",
            importmap,
            "/assets/app.css",
            "/assets/main.js",
        ) catch unreachable;
        defer alloc.free(out);

        expect(std.mem.indexOf(u8, out, "<base href=\"/ui/\">") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "<script type=\"importmap\">{\"imports\":{\"lit\":\"/vendor/lit.js\"}}</script>") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "<link rel=\"stylesheet\" href=\"/assets/app.css\">") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "<script type=\"module\" src=\"/assets/main.js\"></script>") != null).toBe(true);

        // Re-running with updated base and importmap updates existing elements without duplicating CSS/script
        const updated = rewriteIndexHtml(
            alloc,
            out,
            "/v2/",
            "{\"imports\":{\"lit\":\"/v2/lit.js\"}}",
            "/assets/app.css",
            "/assets/main.js",
        ) catch unreachable;
        defer alloc.free(updated);

        expect(std.mem.indexOf(u8, updated, "<base href=\"/v2/\">") != null).toBe(true);
        expect(std.mem.indexOf(u8, updated, "/ui/") == null).toBe(true);
        expect(std.mem.indexOf(u8, updated, "/v2/lit.js") != null).toBe(true);
    });

    test("4. @cap/html5ever — extractAssetLinks extracts script/link/img URLs as JSON", () => {
        const alloc = std.heap.page_allocator;
        const html = "<!DOCTYPE html><html><head><link rel=\"stylesheet\" href=\"/styles/main.css\"><link rel=\"icon\" href=\"/favicon.ico\"></head><body><img src=\"/img/logo.png\" alt=\"Logo\"><script type=\"module\" src=\"/js/app.js\"></script><script>console.log(1)</script></body></html>";

        const json = extractAssetLinks(alloc, html) catch unreachable;
        defer alloc.free(json);

        expect(std.mem.indexOf(u8, json, "{\"tag\":\"link\",\"attr\":\"href\",\"url\":\"/styles/main.css\"}") != null).toBe(true);
        expect(std.mem.indexOf(u8, json, "{\"tag\":\"link\",\"attr\":\"href\",\"url\":\"/favicon.ico\"}") != null).toBe(true);
        expect(std.mem.indexOf(u8, json, "{\"tag\":\"img\",\"attr\":\"src\",\"url\":\"/img/logo.png\"}") != null).toBe(true);
        expect(std.mem.indexOf(u8, json, "{\"tag\":\"script\",\"attr\":\"src\",\"url\":\"/js/app.js\"}") != null).toBe(true);
    });
}
