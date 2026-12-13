// Docker Engine HTTP/1.1 wire request/response codec over Unix socket or TCP transport.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { TcErr, ClientErrorKind } from "./error.cp";
import { StringKV } from "./image.cp";
import { HttpProbeCodec, ParsedHttpResponse } from "./http_wait.cp";

pub enum DockerHttpMethod: u8 {
    Get,
    Post,
    Put,
    Delete,
    Head,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Get => "GET",
            .Post => "POST",
            .Put => "PUT",
            .Delete => "DELETE",
            .Head => "HEAD",
        };
    }
}

/// Outgoing Docker Engine REST API HTTP/1.1 request.
pub struct DockerHttpRequest {
    method: DockerHttpMethod = .Get,
    path: []u8 = [],
    host_header: []u8 = [],
    content_type: []u8 = [],
    headers: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    body: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, method: DockerHttpMethod, path: []const u8): DockerHttpRequest! {
        const p = alloc.dupe(u8, path)?;
        errdefer alloc.free(p);
        const h = alloc.dupe(u8, "localhost")?;
        errdefer alloc.free(h);
        return DockerHttpRequest{
            method: method,
            path: p,
            host_header: h,
            content_type: alloc.dupe(u8, "application/json")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) alloc.free(_.path);
        if (_.host_header.len > 0) alloc.free(_.host_header);
        if (_.content_type.len > 0) alloc.free(_.content_type);
        for (*kv of _.headers.items) kv.deinit(alloc);
        _.headers.deinit(alloc);
        if (_.body.len > 0) alloc.free(_.body);
    }

    pub fn setBody(*_, alloc: std.mem.Allocator, body: []const u8): !void {
        if (_.body.len > 0) alloc.free(_.body);
        _.body = alloc.dupe(u8, body)?;
    }

    pub fn setContentType(*_, alloc: std.mem.Allocator, ct: []const u8): !void {
        if (_.content_type.len > 0) alloc.free(_.content_type);
        _.content_type = alloc.dupe(u8, ct)?;
    }

    pub fn addHeader(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        _.headers.append(alloc, StringKV.init(alloc, key, val)?)?;
    }

    /// Serialize this request into an HTTP/1.1 wire buffer ready to write to the Docker socket.
    pub fn encodeWire(alloc: std.mem.Allocator): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);

        const head = std.fmt.allocPrint(
            alloc,
            "{s} {s} HTTP/1.1\r\nHost: {s}\r\nUser-Agent: testcontainers-cp/0.29.2\r\nConnection: close\r\n",
            .{ _.method.asStr(), _.path, _.host_header },
        )?;
        defer alloc.free(head);
        buf.appendSlice(alloc, head)?;

        if (_.body.len > 0) {
            const ct = std.fmt.allocPrint(alloc, "Content-Type: {s}\r\nContent-Length: {d}\r\n", .{
                _.content_type, _.body.len,
            })?;
            defer alloc.free(ct);
            buf.appendSlice(alloc, ct)?;
        }

        for (kv of _.headers.items) {
            const hl = std.fmt.allocPrint(alloc, "{s}: {s}\r\n", .{ kv.key, kv.value })?;
            defer alloc.free(hl);
            buf.appendSlice(alloc, hl)?;
        }
        buf.appendSlice(alloc, "\r\n")?;
        if (_.body.len > 0) {
            buf.appendSlice(alloc, _.body)?;
        }
        return buf.toOwnedSlice(alloc);
    }
}

/// Map a Docker Engine HTTP status code to a structured `ClientErrorKind` when non-2xx.
pub fn classifyDockerHttpStatus(status: u16, fallback: ClientErrorKind): ClientErrorKind? {
    if (status >= 200 && status < 300) return null;
    return switch (status) {
        304 => null, // Container already started/stopped (idempotent in Docker API)
        404 => fallback,
        409 => fallback,
        400 => .Configuration,
        500, 502, 503 => .Other,
        else => fallback,
    };
}

/// Decode a raw Docker Engine HTTP/1.1 response wire buffer.
pub fn decodeDockerHttpResponse(alloc: std.mem.Allocator, raw: []const u8): ParsedHttpResponse! {
    return HttpProbeCodec.decodeResponse(alloc, raw);
}
