// Docker Unix Domain Socket HTTP/1.1 protocol client & response parser.
// Ported from systeminformation/lib/dockerSocket.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    pathExists,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
    toU32,
    parseHexU64,
} from "./util.cp";

pub const DEFAULT_DOCKER_SOCKET: []const u8 = "/var/run/docker.sock";

/// Parsed HTTP/1.1 response from the Docker Engine Unix socket.
pub struct DockerHttpResponse {
    pub status_code: u16 = 0,
    pub content_type: SmallStr = SmallStr.empty(),
    pub is_chunked: bool = false,
    pub content_length: usize = 0,
    pub body: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.body.len > 0) {
            allocator.free(_.body);
            _.body = &.{};
        }
    }
}

/// Configuration for connecting to the Docker Engine API socket.
pub struct DockerSocket {
    pub socket_path: MedStr = MedStr.empty(),

    pub static fn init(custom_path: []const u8): DockerSocket {
        let ds = DockerSocket{};
        if (custom_path.len > 0) {
            ds.socket_path.set(custom_path);
        } else {
            ds.socket_path.set(DEFAULT_DOCKER_SOCKET);
        }
        return ds;
    }

    pub fn isAvailable(): bool {
        if (comptime builtin.os.tag != .linux) return false;
        return pathExists(_.socket_path.slice());
    }
}

/// Builds a raw HTTP/1.1 GET request for a Docker Engine API endpoint (e.g. `/info`, `/containers/json`).
pub fn buildDockerHttpGet(endpoint: []const u8, out: []u8): []const u8 {
    return std.fmt.bufPrint(
        out,
        "GET {s} HTTP/1.1\r\nHost: localhost\r\nUser-Agent: systeminformation-cp/5.33.32\r\nAccept: application/json\r\nConnection: close\r\n\r\n",
        .{endpoint},
    ) catch "";
}

/// Decodes HTTP/1.1 `Transfer-Encoding: chunked` body into an allocated contiguous buffer.
pub fn decodeChunkedBody(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw.len) {
        const crlf = std.mem.indexOf(u8, raw[pos..], "\r\n") orelse break;
        const size_line = trimSpaces(raw[pos .. pos + crlf]);
        // Strip optional chunk extensions (;ext=val)
        const semi = std.mem.indexOfScalar(u8, size_line, ';') orelse size_line.len;
        const chunk_size: usize = @intCast(parseHexU64(size_line[0..semi], 0));
        pos += crlf + 2;
        if (chunk_size == 0) break;
        if (pos + chunk_size > raw.len) {
            out.appendSlice(allocator, raw[pos..])?;
            break;
        }
        out.appendSlice(allocator, raw[pos .. pos + chunk_size])?;
        pos += chunk_size;
        if (pos + 2 <= raw.len and raw[pos] == '\r' and raw[pos + 1] == '\n') {
            pos += 2;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Parses a raw HTTP/1.1 response buffer into `DockerHttpResponse` (handling chunked encoding).
pub fn parseDockerHttpResponse(allocator: std.mem.Allocator, raw: []const u8): !DockerHttpResponse {
    let resp = DockerHttpResponse{};
    const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return resp;
    const headers = raw[0..hdr_end];
    const body_raw = raw[hdr_end + 4 ..];

    let it = std.mem.splitSequence(u8, headers, "\r\n");
    if (status_line := it.next()) {
        // HTTP/1.1 200 OK
        if (sp1 := std.mem.indexOfScalar(u8, status_line, ' ')) {
            const after = trimSpaces(status_line[sp1 + 1 ..]);
            resp.status_code = @intCast(@min(toU32(after, 0), 999));
        }
    }
    while (hline := it.next()) {
        if (colon := std.mem.indexOfScalar(u8, hline, ':')) {
            const k = trimSpaces(hline[0..colon]);
            const v = trimSpaces(hline[colon + 1 ..]);
            if (eqlIgnoreCase(k, "Content-Type")) {
                resp.content_type.set(v);
            } else if (eqlIgnoreCase(k, "Transfer-Encoding") and containsIgnoreCase(v, "chunked")) {
                resp.is_chunked = true;
            } else if (eqlIgnoreCase(k, "Content-Length")) {
                resp.content_length = @intCast(toU32(v, 0));
            }
        }
    }

    if (resp.is_chunked) {
        resp.body = decodeChunkedBody(allocator, body_raw)?;
    } else if (resp.content_length > 0 and resp.content_length <= body_raw.len) {
        resp.body = allocator.dupe(u8, body_raw[0..resp.content_length])?;
    } else {
        resp.body = allocator.dupe(u8, body_raw)?;
    }
    return resp;
}

/// Endpoint path builders matching upstream `dockerSocket.js`.
pub fn endpointInfo(): []const u8 {
    return "/info";
}

pub fn endpointImages(all: bool): []const u8 {
    return if (all) "/images/json?all=1" else "/images/json";
}

pub fn endpointContainers(all: bool): []const u8 {
    return if (all) "/containers/json?all=1" else "/containers/json";
}

pub fn endpointVolumes(): []const u8 {
    return "/volumes";
}

pub fn endpointContainerStats(container_id: []const u8, out: []u8): []const u8 {
    return std.fmt.bufPrint(out, "/containers/{s}/stats?stream=0", .{container_id}) catch "";
}

pub fn endpointContainerTop(container_id: []const u8, out: []u8): []const u8 {
    return std.fmt.bufPrint(out, "/containers/{s}/top", .{container_id}) catch "";
}
