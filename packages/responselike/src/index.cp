// Source: npm/responselike@4.0.2 (https://github.com/sindresorhus/responselike, MIT) | Upstream LOC: 49 -> CP LOC: 55 (112.2%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { toLowerByte, eqIgnoreCase } from "cap:ascii";

pub struct HeaderInput {
    pub name: []const u8,
    pub value: []const u8,
}
pub struct HeaderEntry {
    pub name: []u8,
    pub value: []u8,
}
pub struct ResponseOptions {
    pub status_code: u16,
    pub headers: []const HeaderInput = &.{},
    pub body: []const u8 = "",
    pub url: []const u8 = "",
}
pub struct Response {
    pub allocator: std.mem.Allocator,
    pub status_code: u16,
    pub headers: std.ArrayListUnmanaged(HeaderEntry) = .empty,
    pub body: []u8,
    pub url: []u8,
    pub complete: bool = true,
    body_pushed: bool = false,

    pub static fn init(allocator: std.mem.Allocator, opts: ResponseOptions): !Response {
        if (opts.status_code == 0) return error.InvalidStatusCode;
        let headers = ManagedVec<HeaderEntry>.init(allocator);
        errdefer { for (h of headers.items) { unsafe { allocator.free(h.name); } unsafe { allocator.free(h.value); } } headers.deinit(); }
        for (h of opts.headers) {
            let low = try unsafe { allocator.alloc(u8, h.name.len) };
            for (i of 0..h.name.len) { low[i] = toLowerByte(h.name[i]); }
            const val = try unsafe { allocator.dupe(u8, h.value) };
            try headers.push(HeaderEntry { name: low, value: val });
        }
        const body_copy = try unsafe { allocator.dupe(u8, opts.body) };
        errdefer { unsafe { allocator.free(body_copy); } }
        const url_copy = try unsafe { allocator.dupe(u8, opts.url) };
        return Response { allocator: allocator, status_code: opts.status_code, headers: headers, body: body_copy, url: url_copy, complete: true, body_pushed: false };
    }
    pub fn read(*_): ([]const u8)? {
        if (!_.body_pushed) { _.body_pushed = true; return _.body; }
        return null;
    }
    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) { if (eqIgnoreCase(h.name, name)) return h.value; }
        return null;
    }
    pub fn deinit(*_) {
        for (h of _.headers.items) { unsafe { _.allocator.free(h.name); } unsafe { _.allocator.free(h.value); } }
        _.headers.deinit(_.allocator); unsafe { _.allocator.free(_.body); } unsafe { _.allocator.free(_.url); }
    }
}
