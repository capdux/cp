// Multi-host Database / Service DSN URI parser (PostgreSQL, MySQL, Redis, MongoDB, AMQP, SQLite).
// Supports comma-separated failover hosts (`postgres://user:pass@h1:5432,h2:5433/db?sslmode=require`).
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { percentDecode } from "./utility.cp";
import { parsePort } from "./authority.cp";
import { FormQuery } from "./form_query.cp";

pub error DsnError {
    MissingScheme,
    InvalidAuthority,
    InvalidHost,
    InvalidPort,
    InvalidPercentEncoding,
    OutOfMemory,
}

/// A single `(host, optional port)` endpoint inside a multi-host `ConnectionDsn`.
pub struct DsnEndpoint {
    pub host: []u8,
    pub port: u16?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.host); }
    }
}

/// Parsed database/service connection DSN URI with multi-host support and decoded query options.
pub struct ConnectionDsn {
    pub alloc: std.mem.Allocator,
    pub scheme: []u8,
    pub username: ([]u8)?,
    pub password: ([]u8)?,
    pub endpoints: std.ArrayListUnmanaged(DsnEndpoint),
    pub database: ([]u8)?,
    pub options: FormQuery,

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !ConnectionDsn {
        const sep = std.mem.indexOf(u8, input, "://") orelse return DsnError.MissingScheme;
        if (sep == 0) return DsnError.MissingScheme;

        let scheme_owned = try unsafe { alloc.alloc(u8, sep) };
        errdefer { unsafe { alloc.free(scheme_owned); } }
        for (i of 0..sep) {
            scheme_owned[i] = std.ascii.toLower(input[i]);
        }

        let rest = input[sep + 3 ..];

        // Extract optional ?query
        let opts = FormQuery.init(alloc);
        errdefer opts.deinit();
        if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
            opts.deinit();
            opts = try FormQuery.parse(alloc, rest[q_idx + 1 ..]);
            rest = rest[0..q_idx];
        }

        // Extract optional /database path
        let db_opt: ([]u8)? = null;
        errdefer if (db_opt != null) unsafe { alloc.free(db_opt.?); }
        if (slash_idx := std.mem.indexOfScalar(u8, rest, '/')) {
            const db_raw = rest[slash_idx + 1 ..];
            if (db_raw.len > 0) {
                db_opt = percentDecode(alloc, db_raw) catch return DsnError.InvalidPercentEncoding;
            }
            rest = rest[0..slash_idx];
        }

        // Extract optional user[:pass]@
        let user_opt: ([]u8)? = null;
        errdefer if (user_opt != null) unsafe { alloc.free(user_opt.?); }
        let pass_opt: ([]u8)? = null;
        errdefer if (pass_opt != null) unsafe { alloc.free(pass_opt.?); }
        if (at_idx := std.mem.lastIndexOfScalar(u8, rest, '@')) {
            const userinfo = rest[0..at_idx];
            if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
                user_opt = percentDecode(alloc, userinfo[0..colon]) catch return DsnError.InvalidPercentEncoding;
                pass_opt = percentDecode(alloc, userinfo[colon + 1 ..]) catch return DsnError.InvalidPercentEncoding;
            } else {
                user_opt = percentDecode(alloc, userinfo) catch return DsnError.InvalidPercentEncoding;
            }
            rest = rest[at_idx + 1 ..];
        }

        // Parse comma-separated host[:port] list
        let endpoints = ManagedVec<DsnEndpoint>.init(alloc);
        errdefer {
            for (i of 0..endpoints.items.len) endpoints.items[i].deinit(alloc);
            endpoints.deinit();
        }
        if (rest.len > 0) {
            let hit = std.mem.splitScalar(u8, rest, ',');
            while (ep := hit.next()) {
                if (ep.len == 0) continue;
                let host_slice = ep;
                let port_val: u16? = null;
                if (ep[0] == '[') {
                    const close = std.mem.indexOfScalar(u8, ep, ']') orelse return DsnError.InvalidHost;
                    host_slice = ep[1..close];
                    const after = ep[close + 1 ..];
                    if (after.len > 0) {
                        if (after[0] != ':') return DsnError.InvalidPort;
                        port_val = parsePort(after[1..]) catch return DsnError.InvalidPort;
                    }
                } else if (colon := std.mem.lastIndexOfScalar(u8, ep, ':')) {
                    host_slice = ep[0..colon];
                    port_val = parsePort(ep[colon + 1 ..]) catch return DsnError.InvalidPort;
                }
                const h_owned = try unsafe { alloc.dupe(u8, host_slice) };
                try endpoints.push(DsnEndpoint { host: h_owned, port: port_val });
            }
        }

        return ConnectionDsn {
            alloc: alloc,
            scheme: scheme_owned,
            username: user_opt,
            password: pass_opt,
            endpoints: endpoints,
            database: db_opt,
            options: opts,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.scheme); }
        if (u := _.username) unsafe { _.alloc.free(u); }
        if (p := _.password) unsafe { _.alloc.free(p); }
        for (i of 0.._.endpoints.items.len) _.endpoints.items[i].deinit(_.alloc);
        _.endpoints.deinit(_.alloc);
        if (d := _.database) unsafe { _.alloc.free(d); }
        _.options.deinit();
    }

    pub fn getOption(key: []const u8): ([]const u8)? {
        return _.options.get(key);
    }

    /// Returns true if TLS/SSL is requested via scheme (`rediss`, `amqps`) or query (`sslmode=require|verify-full`, `tls=true`).
    pub fn isTlsEnabled(): bool {
        if (std.mem.eql(u8, _.scheme, "rediss") || std.mem.eql(u8, _.scheme, "amqps") || std.mem.eql(u8, _.scheme, "mongodb+srv")) {
            return true;
        }
        if (sm := _.getOption("sslmode")) {
            return !std.ascii.eqlIgnoreCase(sm, "disable");
        }
        if (tls := _.getOption("tls")) {
            return std.ascii.eqlIgnoreCase(tls, "true") || std.mem.eql(u8, tls, "1");
        }
        return false;
    }

    /// Formats the DSN with any password replaced by `****` for safe diagnostic logging.
    pub fn toRedactedString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(_.scheme);
        try out.appendSlice("://");
        if (u := _.username) {
            try out.appendSlice(u);
            if (_.password != null) try out.appendSlice(":****");
            try out.appendByte('@');
        }
        for (i of 0.._.endpoints.items.len) {
            if (i > 0) try out.appendByte(',');
            try out.appendSlice(_.endpoints.items[i].host);
            if (p := _.endpoints.items[i].port) {
                let pbuf: [8]u8 = undefined;
                const ps = std.fmt.bufPrint(&pbuf, ":{d}", .{p}) catch unreachable;
                try out.appendSlice(ps);
            }
        }
        if (db := _.database) {
            try out.appendByte('/');
            try out.appendSlice(db);
        }
        return try out.toOwnedSlice();
    }
}
