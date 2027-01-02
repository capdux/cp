// Docker Engine HTTP/1.1 wire request/response codec over Unix socket or TCP transport.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr, ClientErrorKind } from "./error.cp";
import { StringKV } from "./image.cp";
import { HttpProbeCodec, ParsedHttpResponse } from "./http_wait.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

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
    headers: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    body: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, method: DockerHttpMethod, path: []const u8): DockerHttpRequest! {
        const p = dupeBytes(alloc, path)?;
        errdefer freeBytes(alloc, p);
        const h = dupeBytes(alloc, "localhost")?;
        errdefer freeBytes(alloc, h);
        return DockerHttpRequest{
            method: method,
            path: p,
            host_header: h,
            content_type: dupeBytes(alloc, "application/json")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.path);
        freeBytes(alloc, _.host_header);
        freeBytes(alloc, _.content_type);
        for (*kv of _.headers.items) kv.deinit(alloc);
        _.headers.deinit();
        freeBytes(alloc, _.body);
    }

    pub fn setBody(*_, alloc: std.mem.Allocator, body: []const u8): !void {
        freeBytes(alloc, _.body);
        _.body = dupeBytes(alloc, body)?;
    }

    pub fn setContentType(*_, alloc: std.mem.Allocator, ct: []const u8): !void {
        freeBytes(alloc, _.content_type);
        _.content_type = dupeBytes(alloc, ct)?;
    }

    pub fn addHeader(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.headers.buf.len == 0) _.headers.alloc = alloc;
        _.headers.push(StringKV.init(alloc, key, val)?)?;
    }

    /// Serialize this request into an HTTP/1.1 wire buffer ready to write to the Docker socket.
    pub fn encodeWire(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();

        buf.appendFmt(
            "{s} {s} HTTP/1.1\r\nHost: {s}\r\nUser-Agent: testcontainers-cp/0.29.2\r\nConnection: close\r\n",
            .{ _.method.asStr(), _.path, _.host_header },
        )?;

        if (_.body.len > 0) {
            buf.appendFmt("Content-Type: {s}\r\nContent-Length: {d}\r\n", .{
                _.content_type, _.body.len,
            })?;
        }

        for (kv of _.headers.items) {
            buf.appendFmt("{s}: {s}\r\n", .{ kv.key, kv.value })?;
        }
        buf.appendSlice("\r\n")?;
        if (_.body.len > 0) {
            buf.appendSlice(_.body)?;
        }
        return buf.toOwnedSlice();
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
