// cap/test/testPkgGixUrl.cp — Comprehensive tests for gix-url package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Scheme,
    SchemeKind,
    Url,
    ArgumentSafetyKind,
    ForUser,
    ForUserKind,
    expandPathParse,
    expandPathForShell,
    expandPathWith,
    parse,
    fromParts,
    isValidIpv6,
} from "gix-url";

test("gix-url: SSH URL parsing, mutation, argument safety, and serialization", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    let url = parse(alloc, "ssh://git@example.com/gitoxide") catch unreachable;
    expect(url.scheme.kind == SchemeKind.Ssh).toBe(true);
    expect(std.mem.eql(u8, url.getUser() ?? "", "git")).toBe(true);
    expect(std.mem.eql(u8, url.getHost() ?? "", "example.com")).toBe(true);
    expect(url.portOrDefault() == 22).toBe(true);

    const s1 = url.toBString(alloc) catch unreachable;
    expect(std.mem.eql(u8, s1, "ssh://git@example.com/gitoxide")).toBe(true);

    const prev = url.setUser("byron");
    expect(std.mem.eql(u8, prev ?? "", "git")).toBe(true);
    expect(std.mem.eql(u8, url.userArgumentSafe() ?? "", "byron")).toBe(true);

    const s2 = url.toBString(alloc) catch unreachable;
    expect(std.mem.eql(u8, s2, "ssh://byron@example.com/gitoxide")).toBe(true);

    const suspicious = parse(alloc, "ssh://-Fconfig@host/repo") catch unreachable;
    expect(suspicious.userAsArgument().kind == ArgumentSafetyKind.Dangerous).toBe(true);
    expect(suspicious.userArgumentSafe() == null).toBe(true);
});

test("gix-url: HTTPS query/fragment decoding, percent-escapes, and password redaction", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const url = parse(alloc, "https://user:secret@Example.COM/repo%23one?x=a%26b&y=hello+world#frag%23one") catch unreachable;
    expect(url.scheme.kind == SchemeKind.Https).toBe(true);
    expect(std.mem.eql(u8, url.getHost() ?? "", "example.com")).toBe(true);
    expect(std.mem.eql(u8, url.getPassword() ?? "", "secret")).toBe(true);
    expect(url.portOrDefault() == 443).toBe(true);

    const disp = url.toDisplayString(alloc) catch unreachable;
    expect(std.mem.indexOf(u8, disp, "redacted") != null).toBe(true);
    expect(std.mem.indexOf(u8, disp, "secret") == null).toBe(true);

    const parts = url.pathQueryFragment(alloc) catch unreachable;
    expect(std.mem.eql(u8, parts.path, "/repo#one")).toBe(true);
    expect(parts.hasQuery).toBe(true);
    expect(parts.query.len == 2).toBe(true);
    expect(std.mem.eql(u8, parts.query[0].name, "x")).toBe(true);
    expect(std.mem.eql(u8, parts.query[0].value, "a&b")).toBe(true);
    expect(std.mem.eql(u8, parts.query[1].name, "y")).toBe(true);
    expect(std.mem.eql(u8, parts.query[1].value, "hello world")).toBe(true);
    expect(std.mem.eql(u8, parts.fragment ?? "", "frag#one")).toBe(true);
});

test("gix-url: SCP-like, remote-helper, IPv6, file URL, and local paths", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const scpUrl = parse(alloc, "git@github.com:GitoxideLabs/gitoxide.git") catch unreachable;
    expect(scpUrl.scheme.kind == SchemeKind.Ssh).toBe(true);
    expect(scpUrl.serializeAlternativeForm).toBe(true);
    const scpOut = scpUrl.toBString(alloc) catch unreachable;
    expect(std.mem.eql(u8, scpOut, "git@github.com:GitoxideLabs/gitoxide.git")).toBe(true);

    const helperUrl = parse(alloc, "codecommit::eu-central-1://repository") catch unreachable;
    expect(helperUrl.scheme.kind == SchemeKind.Helper).toBe(true);
    expect(std.mem.eql(u8, helperUrl.scheme.asStr(), "codecommit")).toBe(true);
    expect(std.mem.eql(u8, helperUrl.path, "eu-central-1://repository")).toBe(true);

    const ipv6Url = parse(alloc, "git://[::1]:9418/repo") catch unreachable;
    expect(std.mem.eql(u8, ipv6Url.hostUnbracketed() ?? "", "::1")).toBe(true);
    expect(std.mem.eql(u8, ipv6Url.getHost() ?? "", "[::1]")).toBe(true);
    expect(isValidIpv6("2001:db8::1")).toBe(true);

    const localUrl = parse(alloc, "/tmp/my-repo") catch unreachable;
    expect(localUrl.scheme.kind == SchemeKind.File).toBe(true);
    expect(std.mem.eql(u8, localUrl.path, "/tmp/my-repo")).toBe(true);

    const built = fromParts(alloc, Scheme.https(), null, null, "example.com", null, "/org/repo", false) catch unreachable;
    const builtStr = built.toBString(alloc) catch unreachable;
    expect(std.mem.eql(u8, builtStr, "https://example.com/org/repo")).toBe(true);
});

test("gix-url: expand_path parsing, shell formatting, and expansion", () => {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const p1 = expandPathParse(alloc, "/~/repo.git") catch unreachable;
    expect(p1.user != null).toBe(true);
    expect(std.mem.eql(u8, p1.path, "/repo.git")).toBe(true);

    const sh1 = expandPathForShell(alloc, "/~alice/repo.git") catch unreachable;
    expect(std.mem.eql(u8, sh1, "~alice/repo.git")).toBe(true);

    const exp1 = expandPathWith(alloc, ForUser.current(), "/repo.git", "/home/dev") catch unreachable;
    expect(std.mem.eql(u8, exp1, "/home/dev/repo.git")).toBe(true);
});
