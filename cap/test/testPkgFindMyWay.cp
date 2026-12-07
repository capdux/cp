// Tests for find-my-way (npm/find-my-way@9.10.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Router,
    RouterOptions,
    RouteOptions,
    ConstraintPair,
    PrettyPrintOptions,
    isValidHttpMethod,
} from "find-my-way";

test("find-my-way: static, parametric, wildcard, and priority order", () => {
    const alloc = std.testing.allocator;
    expect(isValidHttpMethod("GET")).toBe(true);
    expect(isValidHttpMethod("BOGUS")).toBe(false);

    let router = try Router.init(alloc, RouterOptions {});
    defer router.deinit();

    try router.get("/", 1, null, RouteOptions {});
    try router.get("/users/me", 2, null, RouteOptions {});
    try router.get("/users/:id", 3, null, RouteOptions {});
    try router.get("/users/:id/posts/:postId", 4, null, RouteOptions {});
    try router.get("/files/*", 5, null, RouteOptions {});
    try router.post("/users", 6, null, RouteOptions {});

    // Static takes precedence over parametric
    let r1 = (try router.find("GET", "/users/me", [])).?;
    defer r1.deinit();
    expect(r1.handler_id == 2).toBe(true);

    // Parametric extraction + percent-decoding + querystring split
    let r2 = (try router.find("GET", "/users/alice%2F42?tab=profile", [])).?;
    defer r2.deinit();
    expect(r2.handler_id == 3).toBe(true);
    expect(std.mem.eql(u8, r2.getParam("id").?, "alice/42")).toBe(true);
    expect(std.mem.eql(u8, r2.querystring, "tab=profile")).toBe(true);

    // Nested parametric
    let r3 = (try router.find("GET", "/users/99/posts/hello", [])).?;
    defer r3.deinit();
    expect(r3.handler_id == 4).toBe(true);
    expect(std.mem.eql(u8, r3.getParam("id").?, "99")).toBe(true);
    expect(std.mem.eql(u8, r3.getParam("postId").?, "hello")).toBe(true);

    // Wildcard
    let r4 = (try router.find("GET", "/files/docs/a/b.pdf", [])).?;
    defer r4.deinit();
    expect(r4.handler_id == 5).toBe(true);
    expect(std.mem.eql(u8, r4.getParam("*").?, "docs/a/b.pdf")).toBe(true);

    // Method isolation
    let r5 = (try router.find("POST", "/users", [])).?;
    defer r5.deinit();
    expect(r5.handler_id == 6).toBe(true);
    expect((try router.find("DELETE", "/users", [])) == null).toBe(true);
});

test("find-my-way: multi-parametric, regex constraints, and optional params", () => {
    const alloc = std.testing.allocator;
    let router = try Router.init(alloc, RouterOptions {});
    defer router.deinit();

    try router.get("/geo/:lat-:lng", 10, null, RouteOptions {});
    try router.get("/img/:name.png", 11, null, RouteOptions {});
    try router.get("/items/:id(\\d+)", 12, null, RouteOptions {});
    try router.get("/items/:slug", 13, null, RouteOptions {});
    try router.get("/opt/:val?", 14, null, RouteOptions {});

    // Multi-parametric
    let g = (try router.find("GET", "/geo/37.77--122.41", [])).?;
    defer g.deinit();
    expect(g.handler_id == 10).toBe(true);
    expect(std.mem.eql(u8, g.getParam("lat").?, "37.77")).toBe(true);
    expect(std.mem.eql(u8, g.getParam("lng").?, "-122.41")).toBe(true);

    // Static suffix parametric
    let img = (try router.find("GET", "/img/logo.png", [])).?;
    defer img.deinit();
    expect(img.handler_id == 11).toBe(true);
    expect(std.mem.eql(u8, img.getParam("name").?, "logo")).toBe(true);
    expect((try router.find("GET", "/img/logo.jpg", [])) == null).toBe(true);

    // Regex parametric vs fallback parametric
    let num = (try router.find("GET", "/items/12345", [])).?;
    defer num.deinit();
    expect(num.handler_id == 12).toBe(true);
    let slug = (try router.find("GET", "/items/abc-def", [])).?;
    defer slug.deinit();
    expect(slug.handler_id == 13).toBe(true);

    // Optional param matches both /opt and /opt/hello
    let o1 = (try router.find("GET", "/opt", [])).?;
    defer o1.deinit();
    expect(o1.handler_id == 14).toBe(true);
    let o2 = (try router.find("GET", "/opt/hello", [])).?;
    defer o2.deinit();
    expect(o2.handler_id == 14).toBe(true);
    expect(std.mem.eql(u8, o2.getParam("val").?, "hello")).toBe(true);
});

test("find-my-way: version & host constraints, compile fast-path, off, prettyPrint", () => {
    const alloc = std.testing.allocator;
    let router = try Router.init(alloc, RouterOptions {
        ignore_trailing_slash: true,
        case_sensitive: false,
    });
    defer router.deinit();

    const c_v1: [1]ConstraintPair = [ConstraintPair { name: "version", value: "1.2.0" }];
    const c_v2: [1]ConstraintPair = [ConstraintPair { name: "version", value: "2.0.0" }];
    const c_host: [1]ConstraintPair = [ConstraintPair { name: "host", value: "*.example.com" }];

    try router.get("/api/data", 100, null, RouteOptions {});
    try router.get("/api/data", 101, null, RouteOptions { constraints: &c_v1 });
    try router.get("/api/data", 102, null, RouteOptions { constraints: &c_v2 });
    try router.get("/admin", 200, null, RouteOptions { constraints: &c_host });

    const stats = try router.compile();
    expect(stats.static_routes >= 2).toBe(true);

    // Unconstrained fallback (with trailing slash + uppercase)
    let f0 = (try router.find("GET", "/API/DATA/", [])).?;
    defer f0.deinit();
    expect(f0.handler_id == 100).toBe(true);

    // SemVer wildcard lookup `1.x` -> matches 1.2.0
    const q_v1x: [1]ConstraintPair = [ConstraintPair { name: "version", value: "1.x" }];
    let f1 = (try router.find("GET", "/api/data", &q_v1x)).?;
    defer f1.deinit();
    expect(f1.handler_id == 101).toBe(true);

    // SemVer `x` -> matches highest major 2.0.0
    const q_vx: [1]ConstraintPair = [ConstraintPair { name: "version", value: "x" }];
    let f2 = (try router.find("GET", "/api/data", &q_vx)).?;
    defer f2.deinit();
    expect(f2.handler_id == 102).toBe(true);

    // Host wildcard constraint
    const q_h: [1]ConstraintPair = [ConstraintPair { name: "host", value: "app.example.com" }];
    let fh = (try router.find("GET", "/admin", &q_h)).?;
    defer fh.deinit();
    expect(fh.handler_id == 200).toBe(true);

    const tree = try router.prettyPrint(alloc, PrettyPrintOptions { method: "GET" });
    defer alloc.free(tree);
    expect(std.mem.indexOf(u8, tree, "└── /") != null).toBe(true);

    expect(try router.off("GET", "/admin", &c_host)).toBe(true);
    expect((try router.find("GET", "/admin", &q_h)) == null).toBe(true);
});
