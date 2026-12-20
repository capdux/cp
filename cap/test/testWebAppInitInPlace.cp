// Zero-RODATA in-place initialization verification for `RadixRouter.initInPlace()` & `cap:web.App.initInPlace()`
// Verifies functional parity with `.init()` on uninitialized heap storage with 0 bytes leaked.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { RadixRouter } from "cap:router";
import { App, Context, Request, Response, AppMethod } from "cap:web";

fn handleHealth(ctx: *Context): Response {
    * = ctx;
    return Response.text(200, "ok-inplace");
}

fn handleUser(ctx: *Context): Response {
    const uid = ctx.param("id") orelse "none";
    return Response.text(200, uid);
}

fn testRadixRouterInitInPlace(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    let rx = alloc.create(RadixRouter) catch unreachable;
    defer alloc.destroy(rx);
    rx.initInPlace();

    expect(rx.insert(0, "/ping", 10));
    expect(rx.insert(0, "/items/:id", 20));
    expect(rx.insert(1, "/items/:id", 21));
    expect(rx.insert(0, "/files/*path", 30));

    const m1 = rx.lookup(0, "/ping");
    expect(m1.matched);
    expect_eq(i32(10), m1.handler_id);

    const m2 = rx.lookup(0, "/items/42");
    expect(m2.matched);
    expect_eq(i32(20), m2.handler_id);
    expect_eq(usize(1), m2.param_len);
    expect(std.mem.eql(u8, m2.params[0].value, "42"));

    const m3 = rx.lookup(1, "/items/99");
    expect(m3.matched);
    expect_eq(i32(21), m3.handler_id);

    const m4 = rx.lookup(0, "/files/a/b/c.txt");
    expect(m4.matched);
    expect_eq(i32(30), m4.handler_id);

    const m_miss = rx.lookup(0, "/nonexistent");
    expect(!m_miss.matched);
}

fn testWebAppInitInPlace(): !void {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak = gpa.deinit();
        expect(leak == .ok);
    }
    const alloc = gpa.allocator();

    let app = alloc.create(App) catch unreachable;
    defer alloc.destroy(app);
    app.initInPlace();

    * = app.get("/health", handleHealth);
    * = app.get("/users/:id", handleUser);

    const res1 = app.dispatch(Request.init(AppMethod.GET, "/health"));
    expect_eq(u16(200), res1.status);
    expect(std.mem.eql(u8, res1.body, "ok-inplace"));

    const res2 = app.dispatch(Request.init(AppMethod.GET, "/users/alice-01"));
    expect_eq(u16(200), res2.status);
    expect(std.mem.eql(u8, res2.body, "alice-01"));

    const res3 = app.dispatch(Request.init(AppMethod.GET, "/missing"));
    expect_eq(u16(404), res3.status);
}

pub fn main() {
    test("1. cap:router — RadixRouter.initInPlace() static/param/wildcard parity (0B leak)", testRadixRouterInitInPlace);
    test("2. cap:web — App.initInPlace() routing & request dispatch parity (0B leak)", testWebAppInitInPlace);
}
