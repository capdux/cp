// Tests for linkify-it (npm/linkify-it@6.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LinkifyIt,
    LinkifyOptions,
    Match,
    linkifyit,
    scanIpv4,
} from "linkify-it";

test("linkify-it: http/https/ftp/mailto/relative URLs and fuzzy email", () => {
    const alloc = std.testing.allocator;
    let l = try linkifyit(alloc, LinkifyOptions {});
    defer l.deinit();

    expect(l.testText("Visit https://example.com/path(1) today!")).toBe(true);
    expect(l.testText("no links here at all")).toBe(false);

    const matches = (try l.matchText(alloc, "See https://example.com/a(b) and user@example.org.")).?;
    defer {
        for (i of 0..matches.len) {
            let m = matches[i];
            m.deinit(alloc);
        }
        alloc.free(matches);
    }

    expect(matches.len == 2).toBe(true);
    expect(std.mem.eql(u8, matches[0].schema, "https:")).toBe(true);
    expect(std.mem.eql(u8, matches[0].url, "https://example.com/a(b)")).toBe(true);
    expect(std.mem.eql(u8, matches[1].schema, "mailto:")).toBe(true);
    expect(std.mem.eql(u8, matches[1].raw, "user@example.org")).toBe(true);
    expect(std.mem.eql(u8, matches[1].url, "mailto:user@example.org")).toBe(true);
});

test("linkify-it: fuzzyLink, fuzzyIP, custom TLDs, disable schema, and matchAtStart", () => {
    const alloc = std.testing.allocator;
    let l = try linkifyit(alloc, LinkifyOptions { fuzzy_link: true, fuzzy_ip: true });
    defer l.deinit();

    const extra: [1][]const u8 = ["onion"];
    try l.tlds(extra[0..], true);
    l.disable("ftp:");

    expect(l.testText("ftp://example.com")).toBe(false);
    expect(l.testText("Site github.com/foo and 127.0.0.1")).toBe(true);
    expect(l.testText("Hidden site3.onion/home")).toBe(true);

    const matches = (try l.matchText(alloc, "Check github.com/foo and 192.168.1.1!")).?;
    defer {
        for (i of 0..matches.len) {
            let m = matches[i];
            m.deinit(alloc);
        }
        alloc.free(matches);
    }
    expect(matches.len == 2).toBe(true);
    expect(std.mem.eql(u8, matches[0].url, "http://github.com/foo")).toBe(true);
    expect(std.mem.eql(u8, matches[1].url, "http://192.168.1.1")).toBe(true);

    let start_m = (try l.matchAtStart(alloc, "https://cp-lang.org/docs rest")).?;
    defer start_m.deinit(alloc);
    expect(std.mem.eql(u8, start_m.url, "https://cp-lang.org/docs")).toBe(true);
    expect(scanIpv4("10.0.0.1", 0) == 8).toBe(true);
});
