// RFC 3261 `sip:` / `sips:` URI parser and builder (user, host, port, `;param=val`, `?header=val`).
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { parsePort } from "./authority.cp";

pub error SipUriError {
    NotSipScheme,
    MissingHost,
    InvalidPort,
    InvalidParameter,
    OutOfMemory,
}

/// A `;name[=value]` parameter attached to a `SipUri` (e.g. `transport=tcp`, `lr`, `user=phone`).
pub struct SipParam {
    pub name: []u8,
    pub value: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (v := _.value) unsafe { alloc.free(v); }
    }
}

/// Parsed RFC 3261 `sip:` or `sips:` URI.
pub struct SipUri {
    pub alloc: std.mem.Allocator,
    pub is_secure: bool,
    pub user: ([]u8)?,
    pub password: ([]u8)?,
    pub host: []u8,
    pub port: u16?,
    pub params: std.ArrayListUnmanaged(SipParam),
    pub headers: std.ArrayListUnmanaged(SipParam),

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !SipUri {
        let is_sec = false;
        let rest: []const u8 = "";
        if (input.len >= 5 && std.ascii.eqlIgnoreCase(input[0..5], "sips:")) {
            is_sec = true;
            rest = input[5..];
        } else if (input.len >= 4 && std.ascii.eqlIgnoreCase(input[0..4], "sip:")) {
            is_sec = false;
            rest = input[4..];
        } else {
            return SipUriError.NotSipScheme;
        }

        // Split optional ?headers
        let headers_slice: ([]const u8)? = null;
        if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
            headers_slice = rest[q_idx + 1 ..];
            rest = rest[0..q_idx];
        }

        // Split optional ;params
        let params_slice: ([]const u8)? = null;
        if (semi_idx := std.mem.indexOfScalar(u8, rest, ';')) {
            params_slice = rest[semi_idx + 1 ..];
            rest = rest[0..semi_idx];
        }

        // Split optional user[:pass]@
        let user_opt: ([]u8)? = null;
        errdefer if (user_opt != null) unsafe { alloc.free(user_opt.?); }
        let pass_opt: ([]u8)? = null;
        errdefer if (pass_opt != null) unsafe { alloc.free(pass_opt.?); }
        if (at_idx := std.mem.indexOfScalar(u8, rest, '@')) {
            const ui = rest[0..at_idx];
            if (c_idx := std.mem.indexOfScalar(u8, ui, ':')) {
                user_opt = try unsafe { alloc.dupe(u8, ui[0..c_idx]) };
                pass_opt = try unsafe { alloc.dupe(u8, ui[c_idx + 1 ..]) };
            } else {
                user_opt = try unsafe { alloc.dupe(u8, ui) };
            }
            rest = rest[at_idx + 1 ..];
        }

        if (rest.len == 0) return SipUriError.MissingHost;

        // Split host[:port]
        let host_slice = rest;
        let port_val: u16? = null;
        if (rest[0] == '[') {
            const close = std.mem.indexOfScalar(u8, rest, ']') orelse return SipUriError.MissingHost;
            host_slice = rest[0 .. close + 1];
            const after = rest[close + 1 ..];
            if (after.len > 0) {
                if (after[0] != ':') return SipUriError.InvalidPort;
                port_val = parsePort(after[1..]) catch return SipUriError.InvalidPort;
            }
        } else if (c_idx := std.mem.lastIndexOfScalar(u8, rest, ':')) {
            host_slice = rest[0..c_idx];
            port_val = parsePort(rest[c_idx + 1 ..]) catch return SipUriError.InvalidPort;
        }
        if (host_slice.len == 0) return SipUriError.MissingHost;

        const host_owned = try unsafe { alloc.dupe(u8, host_slice) };
        errdefer { unsafe { alloc.free(host_owned); } }

        let params = ManagedVec<SipParam>.init(alloc);
        errdefer {
            for (i of 0..params.items.len) params.items[i].deinit(alloc);
            params.deinit();
        }
        if (ps := params_slice) {
            let pit = std.mem.splitScalar(u8, ps, ';');
            while (part := pit.next()) {
                if (part.len == 0) continue;
                if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                    const k = try unsafe { alloc.dupe(u8, part[0..eq]) };
                    errdefer { unsafe { alloc.free(k); } }
                    const v = try unsafe { alloc.dupe(u8, part[eq + 1 ..]) };
                    try params.push(SipParam { name: k, value: v });
                } else {
                    const k = try unsafe { alloc.dupe(u8, part) };
                    try params.push(SipParam { name: k, value: null });
                }
            }
        }

        let headers = ManagedVec<SipParam>.init(alloc);
        errdefer {
            for (i of 0..headers.items.len) headers.items[i].deinit(alloc);
            headers.deinit();
        }
        if (hs := headers_slice) {
            let hit = std.mem.splitScalar(u8, hs, '&');
            while (part := hit.next()) {
                if (part.len == 0) continue;
                if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                    const k = try unsafe { alloc.dupe(u8, part[0..eq]) };
                    errdefer { unsafe { alloc.free(k); } }
                    const v = try unsafe { alloc.dupe(u8, part[eq + 1 ..]) };
                    try headers.push(SipParam { name: k, value: v });
                } else {
                    const k = try unsafe { alloc.dupe(u8, part) };
                    try headers.push(SipParam { name: k, value: null });
                }
            }
        }

        return SipUri {
            alloc: alloc,
            is_secure: is_sec,
            user: user_opt,
            password: pass_opt,
            host: host_owned,
            port: port_val,
            params: params,
            headers: headers,
        };
    }

    pub fn deinit(*_) {
        if (u := _.user) unsafe { _.alloc.free(u); }
        if (p := _.password) unsafe { _.alloc.free(p); }
        unsafe { _.alloc.free(_.host); }
        for (i of 0.._.params.items.len) _.params.items[i].deinit(_.alloc);
        _.params.deinit(_.alloc);
        for (i of 0.._.headers.items.len) _.headers.items[i].deinit(_.alloc);
        _.headers.deinit(_.alloc);
    }

    pub fn getParam(name: []const u8): ([]const u8)? {
        for (i of 0.._.params.items.len) {
            if (std.ascii.eqlIgnoreCase(_.params.items[i].name, name)) {
                return _.params.items[i].value;
            }
        }
        return null;
    }

    pub fn hasParam(name: []const u8): bool {
        for (i of 0.._.params.items.len) {
            if (std.ascii.eqlIgnoreCase(_.params.items[i].name, name)) return true;
        }
        return false;
    }

    pub fn transport(): ([]const u8)? {
        return _.getParam("transport");
    }

    pub fn effectivePort(): u16 {
        if (p := _.port) return p;
        return if (_.is_secure) 5061 else 5060;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(if (_.is_secure) "sips:" else "sip:");
        if (u := _.user) {
            try out.appendSlice(u);
            if (p := _.password) {
                try out.appendByte(':');
                try out.appendSlice(p);
            }
            try out.appendByte('@');
        }
        try out.appendSlice(_.host);
        if (port_val := _.port) {
            let pbuf: [8]u8 = undefined;
            const ps = std.fmt.bufPrint(&pbuf, ":{d}", .{port_val}) catch unreachable;
            try out.appendSlice(ps);
        }
        for (i of 0.._.params.items.len) {
            try out.appendByte(';');
            try out.appendSlice(_.params.items[i].name);
            if (v := _.params.items[i].value) {
                try out.appendByte('=');
                try out.appendSlice(v);
            }
        }
        if (_.headers.items.len > 0) {
            try out.appendByte('?');
            for (i of 0.._.headers.items.len) {
                if (i > 0) try out.appendByte('&');
                try out.appendSlice(_.headers.items[i].name);
                if (v := _.headers.items[i].value) {
                    try out.appendByte('=');
                    try out.appendSlice(v);
                }
            }
        }
        return try out.toOwnedSlice();
    }
}
