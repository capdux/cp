// packages/unenv/src/fetch_polyfill.cp
// WHATWG Fetch primitives (Headers, FetchRequest, FetchResponse, AbortController,
// AbortSignal) and unenv `createCall` / `createFetch` in-process adapter.

import { HttpHeader, httpStatusText } from "./http.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct FetchHeaders {
    alloc: std.mem.Allocator,
    items: std.ArrayList(HttpHeader),

    pub static fn init(alloc: std.mem.Allocator): FetchHeaders {
        return .{ alloc: alloc, items: .empty };
    }

    pub fn deinit(*_) {
        for (*h of _.items.items) h.deinit(_.alloc);
        _.items.deinit(_.alloc);
    }

    pub fn set(*_, name: []const u8, value: []const u8): !void {
        for (*h of _.items.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) {
                unsafe { _.alloc.free(h.value); }
                h.value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
        }
        let lower = try unsafe { _.alloc.alloc(u8, name.len) };
        errdefer { unsafe { _.alloc.free(lower); } }
        for (i of 0..name.len) lower[i] = std.ascii.toLower(name[i]);
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.items.append(_.alloc, .{ name: lower, value: v });
    }

    pub fn append(*_, name: []const u8, value: []const u8): !void {
        for (*h of _.items.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) {
                let buf = OwnedBytes.init(_.alloc);
                try buf.appendSlice(h.value);
                try buf.appendSlice(", ");
                try buf.appendSlice(value);
                unsafe { _.alloc.free(h.value); }
                h.value = try buf.toOwnedSlice();
                return;
            }
        }
        try _.set(name, value);
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (h of _.items.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn delete(*_, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.ascii.eqlIgnoreCase(_.items.items[i].name, name)) {
                _.items.items[i].deinit(_.alloc);
                * = _.items.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn count(): usize {
        return _.items.items.len;
    }
}

pub struct AbortSignal {
    aborted: bool = false,
    reason: []const u8 = "",

    pub static fn init(): AbortSignal {
        return .{ aborted: false, reason: "" };
    }

    pub fn throwIfAborted(): !void {
        if (_.aborted) return error.AbortError;
    }
}

pub struct AbortController {
    signal: AbortSignal,

    pub static fn init(): AbortController {
        return .{ signal: AbortSignal.init() };
    }

    pub fn abort(*_, reason: []const u8) {
        if (_.signal.aborted) return;
        _.signal.aborted = true;
        _.signal.reason = if (reason.len > 0) reason else "AbortError";
    }
}

pub struct FetchRequest {
    alloc: std.mem.Allocator,
    url: []u8,
    method: []u8,
    headers: FetchHeaders,
    body: []u8,
    bodyUsed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, url: []const u8, method: []const u8, body: []const u8): !FetchRequest {
        const u = try unsafe { alloc.dupe(u8, url) };
        errdefer { unsafe { alloc.free(u); } }
        const m = try unsafe { alloc.dupe(u8, method) };
        errdefer { unsafe { alloc.free(m); } }
        const b = try unsafe { alloc.dupe(u8, body) };
        return .{
            alloc: alloc,
            url: u,
            method: m,
            headers: FetchHeaders.init(alloc),
            body: b,
            bodyUsed: false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.url); }
        unsafe { _.alloc.free(_.method); }
        _.headers.deinit();
        unsafe { _.alloc.free(_.body); }
    }

    pub fn text(*_): []const u8 {
        _.bodyUsed = true;
        return _.body;
    }
}

pub struct FetchResponse {
    alloc: std.mem.Allocator,
    status: u16 = 200,
    statusText: []const u8 = "OK",
    headers: FetchHeaders,
    body: []u8,
    bodyUsed: bool = false,
    redirected: bool = false,

    pub static fn init(alloc: std.mem.Allocator, status: u16, body: []const u8): !FetchResponse {
        return .{
            alloc: alloc,
            status: status,
            statusText: httpStatusText(status),
            headers: FetchHeaders.init(alloc),
            body: try unsafe { alloc.dupe(u8, body) },
            bodyUsed: false,
            redirected: false,
        };
    }

    pub static fn jsonResponse(alloc: std.mem.Allocator, status: u16, json_body: []const u8): !FetchResponse {
        let res = try FetchResponse.init(alloc, status, json_body);
        errdefer res.deinit();
        try res.headers.set("content-type", "application/json; charset=utf-8");
        return res;
    }

    pub static fn redirect(alloc: std.mem.Allocator, location: []const u8, status: u16): !FetchResponse {
        let res = try FetchResponse.init(alloc, status, "");
        errdefer res.deinit();
        res.redirected = true;
        try res.headers.set("location", location);
        return res;
    }

    pub fn deinit(*_) {
        _.headers.deinit();
        unsafe { _.alloc.free(_.body); }
    }

    pub fn ok(): bool {
        return _.status >= 200 and _.status < 300;
    }

    pub fn text(*_): []const u8 {
        _.bodyUsed = true;
        return _.body;
    }
}

pub const StaticRoute = struct {
    method: []u8,
    path: []u8,
    status: u16,
    body: []u8,
    content_type: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.method); }
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.body); }
        unsafe { alloc.free(_.content_type); }
    }
};

pub struct LocalFetchRouter {
    alloc: std.mem.Allocator,
    routes: std.ArrayList(StaticRoute),
    request_count: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): LocalFetchRouter {
        return .{ alloc: alloc, routes: .empty, request_count: 0 };
    }

    pub fn deinit(*_) {
        for (*r of _.routes.items) r.deinit(_.alloc);
        _.routes.deinit(_.alloc);
    }

    pub fn register(*_, method: []const u8, path: []const u8, status: u16, body: []const u8, ct: []const u8): !void {
        try _.routes.append(_.alloc, .{
            method: try unsafe { _.alloc.dupe(u8, method) },
            path: try unsafe { _.alloc.dupe(u8, path) },
            status: status,
            body: try unsafe { _.alloc.dupe(u8, body) },
            content_type: try unsafe { _.alloc.dupe(u8, ct) },
        });
    }

    pub fn fetch(*_, req: *const FetchRequest): !FetchResponse {
        _.request_count += 1;
        for (r of _.routes.items) {
            if (std.ascii.eqlIgnoreCase(r.method, req.method) and std.mem.eql(u8, r.path, req.url)) {
                let res = try FetchResponse.init(_.alloc, r.status, r.body);
                errdefer res.deinit();
                try res.headers.set("content-type", r.content_type);
                return res;
            }
        }
        return try FetchResponse.init(_.alloc, 404, "Not Found");
    }
}
