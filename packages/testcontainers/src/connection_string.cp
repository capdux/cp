// Connection URI builder for container services (HTTP, Postgres, Redis, AMQP, MongoDB, etc.).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { StringKV } from "./image.cp";
import { ContainerPort } from "./ports.cp";
import { Container } from "./container.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Builds RFC 3986 connection URIs (`scheme://[user[:pass]@]host:port[/path][?k=v&...]`)
/// from a running `Container` and its mapped port.
pub struct ConnectionUriBuilder {
    scheme: []u8 = [],
    username: ([]u8)? = null,
    password: ([]u8)? = null,
    host: []u8 = [],
    port: u16 = 0,
    path: ([]u8)? = null,
    query_params: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, scheme: []const u8, host: []const u8, port: u16): ConnectionUriBuilder! {
        const sc = dupeBytes(alloc, scheme)?;
        errdefer freeBytes(alloc, sc);
        return ConnectionUriBuilder{
            scheme: sc,
            host: dupeBytes(alloc, host)?,
            port: port,
            query_params: ManagedVec<StringKV>.init(alloc),
        };
    }

    pub static fn fromContainer(alloc: std.mem.Allocator, scheme: []const u8, container: *const Container, container_port: ContainerPort): ConnectionUriBuilder! {
        const host = container.getHost(alloc)?;
        defer freeBytes(alloc, host);
        const mapped = container.getHostPortIpv4(alloc, container_port)?;
        return ConnectionUriBuilder.init(alloc, scheme, host, mapped);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.scheme);
        if (u := _.username) freeBytes(alloc, u);
        if (p := _.password) freeBytes(alloc, p);
        freeBytes(alloc, _.host);
        if (pa := _.path) freeBytes(alloc, pa);
        for (*kv of _.query_params.items) kv.deinit(alloc);
        _.query_params.deinit();
    }

    pub fn setCredentials(*_, alloc: std.mem.Allocator, user: []const u8, pass: []const u8): !void {
        if (old := _.username) freeBytes(alloc, old);
        if (oldp := _.password) freeBytes(alloc, oldp);
        _.username = dupeBytes(alloc, user)?;
        _.password = dupeBytes(alloc, pass)?;
    }

    pub fn setPath(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        if (old := _.path) freeBytes(alloc, old);
        _.path = dupeBytes(alloc, path)?;
    }

    pub fn addQueryParam(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.query_params.buf.len == 0) _.query_params.alloc = alloc;
        _.query_params.push(StringKV.init(alloc, key, val)?)?;
    }

    pub fn build(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice(_.scheme)?;
        out.appendSlice("://")?;

        if (u := _.username) {
            out.appendSlice(u)?;
            if (p := _.password) {
                if (p.len > 0) {
                    out.appendByte(':')?;
                    out.appendSlice(p)?;
                }
            }
            out.appendByte('@')?;
        }

        const is_v6 = std.mem.indexOfScalar(u8, _.host, ':') != null;
        if (is_v6) {
            out.appendFmt("[{s}]:{d}", .{ _.host, _.port })?;
        } else {
            out.appendFmt("{s}:{d}", .{ _.host, _.port })?;
        }

        if (pa := _.path) {
            if (pa.len > 0) {
                if (pa[0] != '/') out.appendByte('/')?;
                out.appendSlice(pa)?;
            }
        }

        if (_.query_params.items.len > 0) {
            out.appendByte('?')?;
            for (i of 0.._.query_params.items.len) {
                if (i > 0) out.appendByte('&')?;
                const kv = _.query_params.items[i];
                out.appendSlice(kv.key)?;
                out.appendByte('=')?;
                out.appendSlice(kv.value)?;
            }
        }
        return out.toOwnedSlice();
    }
}
