import { eqIgnoreCase } from "cap:ascii";
import { H3Event, setResponseHeader, appendResponseHeader } from "./event.cp";
import { sendNoContent } from "./response.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum CorsOriginMode {
    Wildcard,
    Null,
    ExactList,
}

pub struct H3CorsOptions {
    pub origin_mode: CorsOriginMode = CorsOriginMode.Wildcard,
    pub allowed_origins: []const []const u8 = [],
    pub methods: []const []const u8 = [],
    pub allow_headers: []const []const u8 = [],
    pub expose_headers: []const []const u8 = [],
    pub credentials: bool = false,
    pub max_age: []const u8 = "",
    pub preflight_status: u16 = 204,
}

pub fn isPreflightRequest(event: *const H3Event): bool {
    if (!eqIgnoreCase(event.req.method, "OPTIONS")) return false;
    if (event.req.headers.get("origin") == null) return false;
    if (event.req.headers.get("access-control-request-method") == null) return false;
    return true;
}

pub fn isCorsOriginAllowed(origin: ([]const u8)?, opts: H3CorsOptions): bool {
    const o = origin orelse return false;
    switch (opts.origin_mode) {
        .Wildcard => { return true; }
        .Null => { return false; }
        .ExactList => {
            for (allowed of opts.allowed_origins) {
                if (std.mem.eql(u8, allowed, "*") || std.mem.eql(u8, allowed, o)) return true;
            }
            return false;
        }
    }
}

pub fn appendCorsOriginHeader(event: *H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !void {
    const origin = event.req.headers.get("origin");
    switch (opts.origin_mode) {
        .Wildcard => {
            if (opts.credentials) {
                if (o := origin) {
                    try setResponseHeader(event, allocator, "access-control-allow-origin", o);
                    try appendResponseHeader(event, allocator, "vary", "Origin");
                }
            } else {
                try setResponseHeader(event, allocator, "access-control-allow-origin", "*");
            }
        }
        .Null => {
            try setResponseHeader(event, allocator, "access-control-allow-origin", "null");
        }
        .ExactList => {
            if (o := origin) {
                if (isCorsOriginAllowed(o, opts)) {
                    try setResponseHeader(event, allocator, "access-control-allow-origin", o);
                    try appendResponseHeader(event, allocator, "vary", "Origin");
                }
            }
        }
    }
}

pub fn appendCorsPreflightHeaders(event: *H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !void {
    try appendCorsOriginHeader(event, allocator, opts);
    if (opts.credentials) {
        try setResponseHeader(event, allocator, "access-control-allow-credentials", "true");
    }
    if (opts.methods.len > 0) {
        const joined = try joinWithComma(allocator, opts.methods);
        defer { unsafe { allocator.free(joined); } }
        try setResponseHeader(event, allocator, "access-control-allow-methods", joined);
    } else if (req_method := event.req.headers.get("access-control-request-method")) {
        try setResponseHeader(event, allocator, "access-control-allow-methods", req_method);
    }
    if (opts.allow_headers.len > 0) {
        const joined = try joinWithComma(allocator, opts.allow_headers);
        defer { unsafe { allocator.free(joined); } }
        try setResponseHeader(event, allocator, "access-control-allow-headers", joined);
    } else if (req_hdrs := event.req.headers.get("access-control-request-headers")) {
        try setResponseHeader(event, allocator, "access-control-allow-headers", req_hdrs);
        try appendResponseHeader(event, allocator, "vary", "Access-Control-Request-Headers");
    }
    if (opts.max_age.len > 0) {
        try setResponseHeader(event, allocator, "access-control-max-age", opts.max_age);
    }
}

pub fn appendCorsActualHeaders(event: *H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !void {
    try appendCorsOriginHeader(event, allocator, opts);
    if (opts.credentials) {
        try setResponseHeader(event, allocator, "access-control-allow-credentials", "true");
    }
    if (opts.expose_headers.len > 0) {
        const joined = try joinWithComma(allocator, opts.expose_headers);
        defer { unsafe { allocator.free(joined); } }
        try setResponseHeader(event, allocator, "access-control-expose-headers", joined);
    }
}

/// Full CORS handler matching upstream h3 `handleCors`. Returns `true` if a preflight
/// OPTIONS request was handled and short-circuited with 204 No Content.
pub fn handleCors(event: *H3Event, allocator: std.mem.Allocator, opts: H3CorsOptions): !bool {
    if (isPreflightRequest(event)) {
        try appendCorsPreflightHeaders(event, allocator, opts);
        try sendNoContent(event, allocator, opts.preflight_status);
        return true;
    }
    try appendCorsActualHeaders(event, allocator, opts);
    return false;
}

fn joinWithComma(allocator: std.mem.Allocator, items: []const []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (i of 0..items.len) {
        const idx = @as(usize, @intCast(i));
        if (idx > 0) try out.appendSlice(", ");
        try out.appendSlice(items[idx]);
    }
    return try out.toOwnedSlice();
}
