// Tests for urlpattern (crates.io/urlpattern@0.6.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    UrlPattern,
    URLPattern,
    UrlPatternInit,
    UrlPatternOptions,
    UrlPatternResult,
    parseConstructorString,
    tokenize,
    TokenizePolicy,
} from "urlpattern";

test("urlpattern: constructor string, named groups, wildcards, and test/exec", () => {
    const allocator = std.testing.allocator;
    let pat = try UrlPattern.fromString(
        allocator,
        "https://example.com/books/:id",
        null,
        UrlPatternOptions.defaultOpts(),
    );
    defer pat.deinit(allocator);

    expect(std.mem.eql(u8, pat.protocol(), "https"));
    expect(std.mem.eql(u8, pat.hostname(), "example.com"));
    expect(std.mem.eql(u8, pat.pathname(), "/books/:id"));
    expect(!pat.hasRegExpGroups());

    expect(try pat.testUrl(allocator, "https://example.com/books/42", null));
    expect(!(try pat.testUrl(allocator, "http://example.com/books/42", null)));
    expect(!(try pat.testUrl(allocator, "https://example.com/authors/42", null)));

    let res = (try pat.execUrl(allocator, "https://example.com/books/12345", null)).?;
    defer res.deinit(allocator);
    expect(std.mem.eql(u8, res.pathname.input, "/books/12345"));
    expect(std.mem.eql(u8, res.pathname.getGroup("id").?, "12345"));
    expect(std.mem.eql(u8, res.hostname.input, "example.com"));
});

test("urlpattern: regexp groups, optional modifiers, subdomains, and relative base_url", () => {
    const allocator = std.testing.allocator;

    // Regex group + optional trailing segment
    let pat = try UrlPattern.fromString(
        allocator,
        "/api/v:ver(\\d+)/users/:id(\\d+)?",
        "https://api.example.com",
        UrlPatternOptions.defaultOpts(),
    );
    defer pat.deinit(allocator);
    expect(pat.hasRegExpGroups());

    let r1 = (try pat.execUrl(allocator, "https://api.example.com/api/v2/users/99", null)).?;
    defer r1.deinit(allocator);
    expect(std.mem.eql(u8, r1.pathname.getGroup("ver").?, "2"));
    expect(std.mem.eql(u8, r1.pathname.getGroup("id").?, "99"));

    let r2 = (try pat.execUrl(allocator, "https://api.example.com/api/v3/users", null)).?;
    defer r2.deinit(allocator);
    expect(std.mem.eql(u8, r2.pathname.getGroup("ver").?, "3"));
    expect(r2.pathname.getGroup("id") == null);

    // Non-numeric version rejected by (\d+)
    expect(!(try pat.testUrl(allocator, "https://api.example.com/api/vabc/users/99", null)));

    // Relative URL without base_url fails constructor
    expect(std.meta.isError(UrlPattern.fromString(allocator, "/books/:id", null, UrlPatternOptions.defaultOpts())));
});

test("urlpattern: UrlPatternInit across all 8 components & ignore_case", () => {
    const allocator = std.testing.allocator;
    const init = UrlPatternInit {
        .protocol = "http{s}?",
        .username = ":user",
        .password = ":pass",
        .hostname = ":sub.example.com",
        .port = ":port(\\d+)",
        .pathname = "/files/*.png",
        .search = "tag=:tag",
        .hash = "sec-:sec",
    };
    let pat = try URLPattern.fromInit(allocator, init, UrlPatternOptions { .ignore_case = true });
    defer pat.deinit(allocator);

    let res = (try pat.execUrl(
        allocator,
        "https://alice:secret@cdn.example.com:8443/FILES/logo.PNG?tag=hero#sec-top",
        null,
    )).?;
    defer res.deinit(allocator);

    expect(std.mem.eql(u8, res.protocol.input, "https"));
    expect(std.mem.eql(u8, res.username.getGroup("user").?, "alice"));
    expect(std.mem.eql(u8, res.password.getGroup("pass").?, "secret"));
    expect(std.mem.eql(u8, res.hostname.getGroup("sub").?, "cdn"));
    expect(std.mem.eql(u8, res.port.getGroup("port").?, "8443"));
    expect(std.mem.eql(u8, res.pathname.getGroup("0").?, "logo"));
    expect(std.mem.eql(u8, res.search.getGroup("tag").?, "hero"));
    expect(std.mem.eql(u8, res.hash.getGroup("sec").?, "top"));

    // testInit matching dictionary input
    expect(try pat.testInit(allocator, UrlPatternInit {
        .protocol = "http",
        .username = "bob",
        .password = "pw",
        .hostname = "img.example.com",
        .port = "8080",
        .pathname = "/files/pic.png",
        .search = "?tag=avatar",
        .hash = "#sec-1",
    }));
});
