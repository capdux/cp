import {
    SANDBOX_FUNCTION_PREFIX,
    NameMatcher,
    checkName,
    degenerator,
    degeneratorStrings,
    CompileOptions,
    compile,
} from "../../packages/degenerator/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Direct async call injection
    {
        const src = "function foo() { return bar(); }";
        const names: [1]string = ["bar"];
        const out = try degeneratorStrings(alloc, src, &names);
        defer alloc.free(out);
        try std.testing.expectEqualStrings("async function foo() { return await bar(); }", out);
    }

    // 2. Transitive async propagation & variable alias propagation
    {
        const src = "const alias = fetchData; function inner() { return alias(); } function outer() { return inner(); }";
        const names: [1]string = ["fetchData"];
        const out = try degeneratorStrings(alloc, src, &names);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "async function inner()") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "await alias()") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "async function outer()") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "await inner()") != null);
    }

    // 3. Member expression matching & non-async functions untouched
    {
        const src = "function syncFn() { return 42; } function run() { return dns.resolve('a.com'); }";
        const matchers: [1]NameMatcher = [NameMatcher.prefix("dns.")];
        const out = try degenerator(alloc, src, &matchers);
        defer alloc.free(out);
        try std.testing.expect(std.mem.indexOf(u8, out, "async function syncFn") == null);
        try std.testing.expect(std.mem.indexOf(u8, out, "async function run()") != null);
        try std.testing.expect(std.mem.indexOf(u8, out, "await dns.resolve('a.com')") != null);
    }

    // 4. Strings and comments ignored
    {
        const src = "function f() { // bar()\n const s = \"bar()\"; return s; }";
        const names: [1]string = ["bar"];
        const out = try degeneratorStrings(alloc, src, &names);
        defer alloc.free(out);
        try std.testing.expectEqualStrings(src, out);
    }

    // 5. compile() wrapper & sandbox prefix keys
    {
        const matchers: [1]NameMatcher = [NameMatcher.exact("dnsResolve")];
        const sbox: [1]string = ["dnsResolve"];
        let compiled = try compile(alloc, "function FindProxyForURL(u, h) { return dnsResolve(h); }", "FindProxyForURL", CompileOptions{
            filename: "proxy.pac",
            names: &matchers,
            sandbox_names: &sbox,
        });
        defer compiled.deinit(alloc);
        try std.testing.expect(std.mem.indexOf(u8, compiled.toString(), "async function FindProxyForURL") != null);
        try std.testing.expect(std.mem.indexOf(u8, compiled.toString(), "await dnsResolve(h)") != null);
        try std.testing.expectEqual(@as(usize, 1), compiled.sandbox_keys.len);
        try std.testing.expect(std.mem.startsWith(u8, compiled.sandbox_keys[0], SANDBOX_FUNCTION_PREFIX));
        try std.testing.expect(checkName("dnsResolve", &matchers));
    }
}
