// Connection URI builder for container services (HTTP, Postgres, Redis, AMQP, MongoDB, etc.).

const std = @import("std");
import { StringKV } from "./image.cp";
import { ContainerPort } from "./ports.cp";
import { Container } from "./container.cp";

/// Builds RFC 3986 connection URIs (`scheme://[user[:pass]@]host:port[/path][?k=v&...]`)
/// from a running `Container` and its mapped port.
pub struct ConnectionUriBuilder {
    scheme: []u8 = [],
    username: ([]u8)? = null,
    password: ([]u8)? = null,
    host: []u8 = [],
    port: u16 = 0,
    path: ([]u8)? = null,
    query_params: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,

    pub static fn init(alloc: std.mem.Allocator, scheme: []const u8, host: []const u8, port: u16): ConnectionUriBuilder! {
        const sc = alloc.dupe(u8, scheme)?;
        errdefer alloc.free(sc);
        return ConnectionUriBuilder{
            scheme: sc,
            host: alloc.dupe(u8, host)?,
            port: port,
        };
    }

    pub static fn fromContainer(alloc: std.mem.Allocator, scheme: []const u8, container: *const Container, container_port: ContainerPort): ConnectionUriBuilder! {
        const host = container.getHost(alloc)?;
        defer alloc.free(host);
        const mapped = container.getHostPortIpv4(alloc, container_port)?;
        return ConnectionUriBuilder.init(alloc, scheme, host, mapped);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.scheme.len > 0) alloc.free(_.scheme);
        if (u := _.username) alloc.free(u);
        if (p := _.password) alloc.free(p);
        if (_.host.len > 0) alloc.free(_.host);
        if (pa := _.path) alloc.free(pa);
        for (*kv of _.query_params.items) kv.deinit(alloc);
        _.query_params.deinit(alloc);
    }

    pub fn setCredentials(*_, alloc: std.mem.Allocator, user: []const u8, pass: []const u8): !void {
        if (old := _.username) alloc.free(old);
        if (oldp := _.password) alloc.free(oldp);
        _.username = alloc.dupe(u8, user)?;
        _.password = alloc.dupe(u8, pass)?;
    }

    pub fn setPath(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        if (old := _.path) alloc.free(old);
        _.path = alloc.dupe(u8, path)?;
    }

    pub fn addQueryParam(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        _.query_params.append(alloc, StringKV.init(alloc, key, val)?)?;
    }

    pub fn build(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        out.appendSlice(alloc, _.scheme)?;
        out.appendSlice(alloc, "://")?;

        if (u := _.username) {
            out.appendSlice(alloc, u)?;
            if (p := _.password) {
                if (p.len > 0) {
                    out.append(alloc, ':')?;
                    out.appendSlice(alloc, p)?;
                }
            }
            out.append(alloc, '@')?;
        }

        const is_v6 = std.mem.indexOfScalar(u8, _.host, ':') != null;
        if (is_v6) {
            const hp = std.fmt.allocPrint(alloc, "[{s}]:{d}", .{ _.host, _.port })?;
            defer alloc.free(hp);
            out.appendSlice(alloc, hp)?;
        } else {
            const hp = std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.host, _.port })?;
            defer alloc.free(hp);
            out.appendSlice(alloc, hp)?;
        }

        if (pa := _.path) {
            if (pa.len > 0) {
                if (pa[0] != '/') out.append(alloc, '/')?;
                out.appendSlice(alloc, pa)?;
            }
        }

        if (_.query_params.items.len > 0) {
            out.append(alloc, '?')?;
            for (i of 0.._.query_params.items.len) {
                if (i > 0) out.append(alloc, '&')?;
                const kv = _.query_params.items[i];
                out.appendSlice(alloc, kv.key)?;
                out.append(alloc, '=')?;
                out.appendSlice(alloc, kv.value)?;
            }
        }
        return out.toOwnedSlice(alloc);
    }
}
