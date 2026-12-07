// Tests for bare-url (npm/bare-url@2.7.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    URL,
    URLSearchParams,
    SearchParamInput,
    parse,
    canParse,
    fileURLToPath,
    fileURLToPathWithPlatform,
    pathToFileURL,
    pathToFileURLWithPlatform,
    domainToASCII,
    format,
    UrlFormatParts,
} from "bare-url";

test("bare-url: parse, components, origin, and mutable setters", () => {
    const alloc = std.testing.allocator;
    let u = try URL.parse(alloc, "https://user:pass@Example.COM:443/a/b?x=1&y=2#frag", null);
    defer u.deinit();

    expect(std.mem.eql(u8, u.protocol(), "https:")).toBe(true);
    expect(std.mem.eql(u8, u.hostname(), "example.com")).toBe(true);
    expect(std.mem.eql(u8, u.port(), "")).toBe(true);
    expect(std.mem.eql(u8, u.pathname(), "/a/b")).toBe(true);
    expect(std.mem.eql(u8, u.origin(), "https://example.com")).toBe(true);
    expect(std.mem.eql(u8, u.params.get("x").?, "1")).toBe(true);

    try u.setPort("8443");
    try u.setPathname("/v2/items");
    try u.setHash("top");
    expect(std.mem.eql(u8, u.origin(), "https://example.com:8443")).toBe(true);
    expect(std.mem.eql(u8, u.hash(), "#top")).toBe(true);

    let rel = try URL.parse(alloc, "../other?k=v", "https://example.com/dir/page");
    defer rel.deinit();
    expect(std.mem.eql(u8, rel.pathname(), "/other")).toBe(true);
    expect(canParse(alloc, "https://example.com", null)).toBe(true);
    expect(parse(alloc, "not a url", null) == null).toBe(true);
});

test("bare-url: URLSearchParams append, set, delete, sort, toString", () => {
    const alloc = std.testing.allocator;
    let sp = try URLSearchParams.parse(alloc, "?b=2&a=hello+world&b=3");
    defer sp.deinit();

    expect(sp.size()).toBe(3);
    expect(std.mem.eql(u8, sp.get("a").?, "hello world")).toBe(true);
    expect(sp.hasValue("b", "3")).toBe(true);

    try sp.set("b", "99");
    expect(sp.size()).toBe(2);
    sp.sort();

    const s = try sp.toString(alloc);
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "a=hello+world&b=99")).toBe(true);

    sp.delete("a");
    expect(sp.has("a")).toBe(false);
    expect(sp.size()).toBe(1);
});

test("bare-url: fileURLToPath, pathToFileURL, domainToASCII, format", () => {
    const alloc = std.testing.allocator;
    let fu = try pathToFileURL(alloc, "/tmp/my file#1.txt");
    defer fu.deinit();
    expect(std.mem.startsWith(u8, fu.href(), "file:///tmp/my%20file%231.txt")).toBe(true);

    const p = try fileURLToPath(alloc, fu.href());
    defer alloc.free(p);
    expect(std.mem.eql(u8, p, "/tmp/my file#1.txt")).toBe(true);

    // Reject encoded '/' on POSIX
    let bad = false;
    * = fileURLToPathWithPlatform(alloc, "file:///tmp/a%2Fb", false) catch { bad = true; };
    expect(bad).toBe(true);

    // Windows drive path
    const win_p = try fileURLToPathWithPlatform(alloc, "file:///C:/Users/alice/doc.txt", true);
    defer alloc.free(win_p);
    expect(std.mem.eql(u8, win_p, "C:\\Users\\alice\\doc.txt")).toBe(true);

    const ascii = try domainToASCII(alloc, "Example.ORG");
    defer alloc.free(ascii);
    expect(std.mem.eql(u8, ascii, "example.org")).toBe(true);

    const q: [1]SearchParamInput = [SearchParamInput { name: "q", value: "bare url" }];
    const formatted = try format(alloc, UrlFormatParts {
        protocol: "https",
        hostname: "holepunch.to",
        port: "8080",
        pathname: "docs",
        query: &q,
        hash: "intro",
    });
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "https://holepunch.to:8080/docs?q=bare+url#intro")).toBe(true);
});
