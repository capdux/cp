// HTTP/1.1 transport execution (Unix socket, TCP, and MockTransport) and response stream decoders.
// Complements `docker_client.cp` with end-to-end request dispatch and deterministic offline mock testing.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { standard } from "cap:encoding";
import { BollardError, BollardErrorKind } from "./errors.cp";
import { BollardRequest, BollardResponse, HttpHeader, TransportKind } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";
import { LogOutput, StreamFraming, NewlineLogOutputDecoder, JsonLineDecoder } from "./read.cp";
import { PathStatResponse } from "./container_opts.cp";
import { extractJsonStringFieldAlloc } from "./context.cp";
import { extractJsonIntField } from "./models.cp";

/// Result of dispatching a `BollardRequest` over a transport.
pub struct ExecuteResult {
    pub ok: bool,
    pub response: BollardResponse,
    pub err: BollardError,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.response.deinit(alloc);
    }
}

/// A mock HTTP route mapping `(method, path_prefix)` to a canned status code, headers, and body.
pub struct MockRoute {
    pub method: []const u8,
    pub path_prefix: []const u8,
    pub status_code: u16,
    pub content_type: []const u8 = "application/json",
    pub body: []const u8 = "",
}

/// Deterministic in-memory mock transport for unit testing Docker API calls without a live daemon.
pub struct MockTransport {
    pub routes: ManagedVec<MockRoute>,
    pub recorded_paths: ManagedVec<[]u8>,

    pub static fn init(): MockTransport {
        return MockTransport {
            routes: ManagedVec<MockRoute>.init(std.heap.page_allocator),
            recorded_paths: ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.routes.deinit();
        let i: usize = 0;
        while (i < _.recorded_paths.items.len) {
            unsafe { alloc.free(_.recorded_paths.items[i]); }
            i += 1;
        }
        _.recorded_paths.deinit();
    }

    pub fn addRoute(*_, alloc: std.mem.Allocator, route: MockRoute): !void {
        if (_.routes.buf.len == 0) _.routes.alloc = alloc;
        try _.routes.push(route);
    }

    /// Dispatch a `BollardRequest` against registered mock routes and record the requested path.
    pub fn execute(*_, alloc: std.mem.Allocator, req: *const BollardRequest): !ExecuteResult {
        if (_.recorded_paths.buf.len == 0) _.recorded_paths.alloc = alloc;
        try _.recorded_paths.push(try unsafe { alloc.dupe(u8, req.path_and_query) });
        const method_str = req.methodStr();

        let i: usize = 0;
        while (i < _.routes.items.len) {
            const rt = _.routes.items[i];
            if (std.mem.eql(u8, rt.method, method_str) &&
                std.mem.startsWith(u8, req.path_and_query, rt.path_prefix))
            {
                let resp = try BollardResponse.init(alloc, rt.status_code, rt.body);
                try resp.headers.push(HttpHeader {
                    name: try unsafe { alloc.dupe(u8, "Content-Type") },
                    value: try unsafe { alloc.dupe(u8, rt.content_type) },
                });
                const status_err = try Docker.processResponseStatus(alloc, &resp);
                if (status_err.isErr()) {
                    return ExecuteResult {
                        ok: false,
                        response: resp,
                        err: status_err,
                    };
                }
                return ExecuteResult {
                    ok: true,
                    response: resp,
                    err: BollardError.ok(),
                };
            }
            i += 1;
        }

        let not_found = try BollardResponse.init(alloc, 404, "{\"message\":\"no matching mock route\"}");
        return ExecuteResult {
            ok: false,
            response: not_found,
            err: BollardError.dockerResponseServer(404, "no matching mock route"),
        };
    }

    pub fn requestCount(): usize {
        return _.recorded_paths.items.len;
    }
}

/// Split a `host:port` authority into `(host, port)`, defaulting to port 2375 (HTTP) or 2376 (HTTPS).
pub struct HostPort {
    pub host: []const u8,
    pub port: u16,
}

pub fn splitHostPort(addr: []const u8, default_port: u16): HostPort {
    if (addr.len > 0 && addr[0] == '[') {
        if (close := std.mem.indexOfScalar(u8, addr, ']')) {
            const h = addr[1..close];
            if (close + 2 <= addr.len && addr[close + 1] == ':') {
                const p = std.fmt.parseInt(u16, addr[close + 2 ..], 10) catch default_port;
                return HostPort { host: h, port: p };
            }
            return HostPort { host: h, port: default_port };
        }
    }
    if (colon := std.mem.lastIndexOfScalar(u8, addr, ':')) {
        const p = std.fmt.parseInt(u16, addr[colon + 1 ..], 10) catch default_port;
        return HostPort { host: addr[0..colon], port: p };
    }
    return HostPort { host: addr, port: default_port };
}

/// Decode all JSON objects from a streaming Docker API response body (e.g. pull/build/events).
pub fn decodeJsonStreamAlloc(alloc: std.mem.Allocator, body: []const u8): !ManagedVec<[]u8> {
    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice(body);

    let decoder = JsonLineDecoder.init();
    let out = ManagedVec<[]u8>.init(alloc);
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            unsafe { alloc.free(out.items[i]); }
            i += 1;
        }
        out.deinit();
    }

    while (true) {
        const res = try decoder.decode(alloc, &buf);
        if (res.err.isErr()) return error.JsonStreamParseError;
        if (!res.has_item) break;
        try out.push(res.json_slice);
    }
    const eof_res = try decoder.decodeEof(alloc, &buf);
    if (eof_res.err.isErr()) return error.JsonStreamParseError;
    if (eof_res.has_item) {
        try out.push(eof_res.json_slice);
    }
    return out;
}

/// Decode all `LogOutput` frames from a Docker container/exec/service/task logs response body.
pub fn decodeLogStreamAlloc(
    alloc: std.mem.Allocator,
    body: []const u8,
    tty: bool,
): !ManagedVec<LogOutput> {
    return NewlineLogOutputDecoder.decodeAll(alloc, body, StreamFraming.fromTty(tty), false);
}

/// Decode the base64-encoded JSON `X-Docker-Container-Path-Stat` header returned by `HEAD /containers/{id}/archive`.
pub fn decodePathStatHeaderAlloc(alloc: std.mem.Allocator, b64_header: []const u8): !OwnedPathStat? {
    const max_len = (b64_header.len * 3) / 4 + 4;
    const raw = try unsafe { alloc.alloc(u8, max_len) };
    defer { unsafe { alloc.free(raw); } }
    const decoded_len = standard.Decoder.decode(raw, b64_header) catch return null;
    const json_slice = raw[0..decoded_len];

    const name = (try extractJsonStringFieldAlloc(alloc, json_slice, "name")) orelse try unsafe { alloc.dupe(u8, "") };
    const mtime = (try extractJsonStringFieldAlloc(alloc, json_slice, "mtime")) orelse try unsafe { alloc.dupe(u8, "") };
    const link_target = try extractJsonStringFieldAlloc(alloc, json_slice, "linkTarget");
    const size_i = extractJsonIntField(json_slice, "size") orelse 0;
    const mode_i = extractJsonIntField(json_slice, "mode") orelse 0;

    return OwnedPathStat {
        name: name,
        size: if (size_i < 0) 0 else u64(size_i),
        mode: if (mode_i < 0) 0 else u32(mode_i),
        mtime: mtime,
        link_target: link_target,
    };
}

/// Owned decoded `X-Docker-Container-Path-Stat` result.
pub struct OwnedPathStat {
    pub name: []u8,
    pub size: u64,
    pub mode: u32,
    pub mtime: []u8,
    pub link_target: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.mtime.len > 0) unsafe { alloc.free(_.mtime); }
        if (lt := _.link_target) unsafe { alloc.free(lt); }
        _.name = [];
        _.mtime = [];
        _.link_target = null;
    }
}

/// Free a list of decoded JSON line strings.
pub fn freeStringList(alloc: std.mem.Allocator, list: *ManagedVec<[]u8>) {
    let i: usize = 0;
    while (i < list.items.len) {
        unsafe { alloc.free(list.items[i]); }
        i += 1;
    }
    list.deinit();
}
