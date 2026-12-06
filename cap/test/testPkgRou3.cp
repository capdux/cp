// Tests for rou3 (npm rou3@1.0.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    RouterContext,
    FindOptions,
    RouteComparison,
    createRouter,
    addRoute,
    findRoute,
    findAllRoutes,
    removeRoute,
    freeMatchedRoutes,
    routesOverlap,
    compareRoutes,
    findOverlappingRoutes,
    routeNodeKeys,
    freeRouteNodeKeys,
    routeToRegExp,
    regExpToRoute,
    normalizePath,
    dotSegments,
} from "../../packages/rou3/src/index.cp";

test("1. rou3 — static routes, HTTP methods, method-agnostic routes, trailing slash", () => {
    const alloc = std.testing.allocator;
    let router = try createRouter(alloc);
    defer router.deinit();

    try addRoute(&router, "GET", "/health", "health-get");
    try addRoute(&router, "POST", "/health", "health-post");
    try addRoute(&router, "", "/any", "any-method");
    try addRoute(&router, "get", "/users/list", "users-list");

    let m1 = try findRoute(&router, "GET", "/health", FindOptions{});
    expect(m1 != null).toBe(true);
    expect(std.mem.eql(u8, m1.?.data, "health-get")).toBe(true);
    m1.?.deinit();

    let m2 = try findRoute(&router, "POST", "/health/", FindOptions{});
    expect(m2 != null).toBe(true);
    expect(std.mem.eql(u8, m2.?.data, "health-post")).toBe(true);
    m2.?.deinit();

    let m3 = try findRoute(&router, "DELETE", "/any", FindOptions{});
    expect(m3 != null).toBe(true);
    expect(std.mem.eql(u8, m3.?.data, "any-method")).toBe(true);
    m3.?.deinit();

    let m4 = try findRoute(&router, "GET", "/users/list", FindOptions{});
    expect(m4 != null).toBe(true);
    expect(std.mem.eql(u8, m4.?.data, "users-list")).toBe(true);
    m4.?.deinit();

    const miss = try findRoute(&router, "PUT", "/health", FindOptions{});
    expect(miss == null).toBe(true);
});

test("2. rou3 — :param, :param?, :param+, *, **, **:name, and suffix wildcards", () => {
    const alloc = std.testing.allocator;
    let router = try createRouter(alloc);
    defer router.deinit();

    try addRoute(&router, "GET", "/users/:id", "user-by-id");
    try addRoute(&router, "GET", "/users/me", "user-me");
    try addRoute(&router, "GET", "/files/**:path", "files-catchall");
    try addRoute(&router, "GET", "/docs/**", "docs-catchall");
    try addRoute(&router, "GET", "/**:slug/_payload.json", "nuxt-payload");
    try addRoute(&router, "GET", "/opt/:ver?", "opt-ver");

    // Static takes precedence over :param
    let r_me = try findRoute(&router, "GET", "/users/me", FindOptions{});
    expect(r_me != null).toBe(true);
    expect(std.mem.eql(u8, r_me.?.data, "user-me")).toBe(true);
    r_me.?.deinit();

    // :param capture
    let r_id = try findRoute(&router, "GET", "/users/42", FindOptions{});
    expect(r_id != null).toBe(true);
    expect(std.mem.eql(u8, r_id.?.data, "user-by-id")).toBe(true);
    expect(r_id.?.params != null).toBe(true);
    expect(std.mem.eql(u8, r_id.?.params.?.get("id") ?? "", "42")).toBe(true);
    r_id.?.deinit();

    // **:name capture
    let r_files = try findRoute(&router, "GET", "/files/a/b/c.txt", FindOptions{});
    expect(r_files != null).toBe(true);
    expect(std.mem.eql(u8, r_files.?.data, "files-catchall")).toBe(true);
    expect(std.mem.eql(u8, r_files.?.params.?.get("path") ?? "", "a/b/c.txt")).toBe(true);
    r_files.?.deinit();

    // Bare ** matches zero segments too
    let r_docs0 = try findRoute(&router, "GET", "/docs", FindOptions{});
    expect(r_docs0 != null).toBe(true);
    expect(std.mem.eql(u8, r_docs0.?.data, "docs-catchall")).toBe(true);
    r_docs0.?.deinit();

    // Suffix wildcard route
    let r_suf = try findRoute(&router, "GET", "/blog/2026/hello/_payload.json", FindOptions{});
    expect(r_suf != null).toBe(true);
    expect(std.mem.eql(u8, r_suf.?.data, "nuxt-payload")).toBe(true);
    expect(std.mem.eql(u8, r_suf.?.params.?.get("slug") ?? "", "blog/2026/hello")).toBe(true);
    r_suf.?.deinit();

    // Optional :ver?
    let r_opt0 = try findRoute(&router, "GET", "/opt", FindOptions{});
    expect(r_opt0 != null).toBe(true);
    expect(std.mem.eql(u8, r_opt0.?.data, "opt-ver")).toBe(true);
    r_opt0.?.deinit();

    let r_opt1 = try findRoute(&router, "GET", "/opt/v2", FindOptions{});
    expect(r_opt1 != null).toBe(true);
    expect(std.mem.eql(u8, r_opt1.?.params.?.get("ver") ?? "", "v2")).toBe(true);
    r_opt1.?.deinit();
});

test("3. rou3 — constrained params, optional groups, findAllRoutes, removeRoute", () => {
    const alloc = std.testing.allocator;
    let router = try createRouter(alloc);
    defer router.deinit();

    try addRoute(&router, "GET", "/items/:id(\\d+)", "item-num");
    try addRoute(&router, "GET", "/items/:slug([a-z-]+)", "item-slug");
    try addRoute(&router, "GET", "/api/**", "api-all");
    try addRoute(&router, "GET", "/api/:res", "api-res");
    try addRoute(&router, "GET", "/api/users", "api-users");
    try addRoute(&router, "GET", "/blog/:id(\\d+){-:title}?", "blog-post");

    let num_m = try findRoute(&router, "GET", "/items/123", FindOptions{});
    expect(num_m != null).toBe(true);
    expect(std.mem.eql(u8, num_m.?.data, "item-num")).toBe(true);
    expect(std.mem.eql(u8, num_m.?.params.?.get("id") ?? "", "123")).toBe(true);
    num_m.?.deinit();

    let slug_m = try findRoute(&router, "GET", "/items/hello-world", FindOptions{});
    expect(slug_m != null).toBe(true);
    expect(std.mem.eql(u8, slug_m.?.data, "item-slug")).toBe(true);
    expect(std.mem.eql(u8, slug_m.?.params.?.get("slug") ?? "", "hello-world")).toBe(true);
    slug_m.?.deinit();

    // Optional group `{...}?`
    let blog1 = try findRoute(&router, "GET", "/blog/99", FindOptions{});
    expect(blog1 != null).toBe(true);
    expect(std.mem.eql(u8, blog1.?.data, "blog-post")).toBe(true);
    blog1.?.deinit();

    let blog2 = try findRoute(&router, "GET", "/blog/99-intro", FindOptions{});
    expect(blog2 != null).toBe(true);
    expect(std.mem.eql(u8, blog2.?.params.?.get("id") ?? "", "99")).toBe(true);
    expect(std.mem.eql(u8, blog2.?.params.?.get("title") ?? "", "intro")).toBe(true);
    blog2.?.deinit();

    // findAllRoutes ordering: wildcard -> param -> static
    const all = try findAllRoutes(&router, "GET", "/api/users", FindOptions{});
    defer freeMatchedRoutes(alloc, all);
    expect(all.len).toBe(3);
    expect(std.mem.eql(u8, all[0].data, "api-all")).toBe(true);
    expect(std.mem.eql(u8, all[1].data, "api-res")).toBe(true);
    expect(std.mem.eql(u8, all[2].data, "api-users")).toBe(true);

    // removeRoute removes static route and falls back to :res
    try removeRoute(&router, "GET", "/api/users");
    let after_rm = try findRoute(&router, "GET", "/api/users", FindOptions{});
    expect(after_rm != null).toBe(true);
    expect(std.mem.eql(u8, after_rm.?.data, "api-res")).toBe(true);
    after_rm.?.deinit();
});

test("4. rou3 — routesOverlap, compareRoutes, findOverlappingRoutes, routeNodeKeys, RegExp round-trip", () => {
    const alloc = std.testing.allocator;

    expect(try routesOverlap(alloc, "/**", "/protected/feed/**")).toBe(true);
    expect(try routesOverlap(alloc, "/a/**", "/b/**")).toBe(false);
    expect(try routesOverlap(alloc, "/a/**", "/a")).toBe(true);

    expect(try compareRoutes(alloc, "/api/**", "/api/admin/**")).toBe(RouteComparison.superset);
    expect(try compareRoutes(alloc, "/api/admin/**", "/api/**")).toBe(RouteComparison.subset);
    expect(try compareRoutes(alloc, "/users/:id", "/users/:name")).toBe(RouteComparison.equal);
    expect(try compareRoutes(alloc, "/a/**", "/b/**")).toBe(RouteComparison.disjoint);
    expect(try compareRoutes(alloc, "/a/:x/c", "/a/b/*")).toBe(RouteComparison.partial);

    const keys = try routeNodeKeys(alloc, "/a/:x?");
    defer freeRouteNodeKeys(alloc, keys);
    expect(keys.len).toBe(2);

    const re = try routeToRegExp(alloc, "/users/:id(\\d+)");
    defer alloc.free(re);
    expect(std.mem.eql(u8, re, "^\\/users\\/(?<id>\\d+)\\/?$")).toBe(true);

    const back = try regExpToRoute(alloc, re);
    defer alloc.free(back);
    expect(std.mem.eql(u8, back, "/users/:id(\\d+)")).toBe(true);

    const norm = try normalizePath(alloc, "/a/b/../c/./d");
    defer alloc.free(norm);
    expect(std.mem.eql(u8, norm, "/a/c/d")).toBe(true);

    const resolved = try dotSegments(alloc, "/docs/../api");
    defer alloc.free(resolved);
    expect(std.mem.eql(u8, resolved, "/api")).toBe(true);

    let r = try createRouter(alloc);
    defer r.deinit();
    try addRoute(&r, "GET", "/api/**", "api-wc");
    try addRoute(&r, "GET", "/other/x", "other-x");
    const ov = try findOverlappingRoutes(&r, "GET", "/api/v1/:id");
    defer freeMatchedRoutes(alloc, ov);
    expect(ov.len).toBe(1);
    expect(std.mem.eql(u8, ov[0].data, "api-wc")).toBe(true);
});
