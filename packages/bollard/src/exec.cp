// Exec API: run commands inside running containers.
// Mirrors `crates.io/bollard@0.22.0/src/exec.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Method } from "cap:http";
import { appendJsonEscaped, DockerCredentialsHeader } from "./auth.cp";
import { escapeSegmentAlloc, QueryBuilder } from "./uri.cp";
import { BuildRequestResult, BodyType, serializeStringArrayJsonAlloc } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";

/// Configuration for `POST /containers/{id}/exec`.
pub struct CreateExecOptions {
    pub attach_stdin: bool? = null,
    pub attach_stdout: bool? = null,
    pub attach_stderr: bool? = null,
    pub console_size: ([2]usize)? = null,
    pub detach_keys: ([]const u8)? = null,
    pub tty: bool? = null,
    pub env: []const []const u8 = [],
    pub cmd: []const []const u8 = [],
    pub privileged: bool? = null,
    pub user: ([]const u8)? = null,
    pub working_dir: ([]const u8)? = null,

    pub static fn withCmd(cmd: []const []const u8): CreateExecOptions {
        return CreateExecOptions {
            attach_stdout: true,
            attach_stderr: true,
            cmd: cmd,
        };
    }

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let first = true;

        if (v := _.attach_stdin) try appendBool(alloc, &out, &first, "AttachStdin", v);
        if (v := _.attach_stdout) try appendBool(alloc, &out, &first, "AttachStdout", v);
        if (v := _.attach_stderr) try appendBool(alloc, &out, &first, "AttachStderr", v);
        if (cs := _.console_size) {
            try appendSep(alloc, &out, &first);
            const s = try std.fmt.allocPrint(alloc, "\"ConsoleSize\":[{d},{d}]", .{ cs[0], cs[1] });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        }
        if (v := _.detach_keys) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"DetachKeys\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.tty) try appendBool(alloc, &out, &first, "Tty", v);
        if (_.env.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Env\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.env);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (_.cmd.len > 0) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"Cmd\":");
            const j = try serializeStringArrayJsonAlloc(alloc, _.cmd);
            defer { unsafe { alloc.free(j); } }
            try out.appendSlice(alloc, j);
        }
        if (v := _.privileged) try appendBool(alloc, &out, &first, "Privileged", v);
        if (v := _.user) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"User\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        if (v := _.working_dir) {
            try appendSep(alloc, &out, &first);
            try out.appendSlice(alloc, "\"WorkingDir\":");
            try appendJsonEscaped(alloc, &out, v);
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Result returned by `create_exec`.
pub struct CreateExecResults {
    pub id: []const u8 = "",
}

/// Configuration for `POST /exec/{id}/start`.
pub struct StartExecOptions {
    pub detach: bool = false,
    pub tty: bool = false,
    pub output_capacity: usize? = null,

    pub static fn defaultOptions(): StartExecOptions {
        return StartExecOptions {};
    }

    pub fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("{\"Detach\":");
        try out.appendSlice(if (_.detach) "true" else "false");
        try out.appendSlice(",\"Tty\":");
        try out.appendSlice(if (_.tty) "true" else "false");
        try out.appendByte('}');
        return out.toOwnedSlice(alloc);
    }
}

/// Mode returned by `start_exec` (detached vs attached upgraded stream).
pub enum StartExecResultKind: u8 {
    Attached,
    Detached,
}

/// Query options for `POST /exec/{id}/resize`.
pub struct ResizeExecOptions {
    pub height: u16 = 24,
    pub width: u16 = 80,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.addInt(alloc, "h", i64(_.height));
        try qb.addInt(alloc, "w", i64(_.width));
        return qb.toOwnedSlice(alloc);
    }
}

/// Build `POST /containers/{id}/exec` request.
pub fn buildCreateExecRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    config: CreateExecOptions,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, container_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/containers/{s}/exec", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, null, body);
}

/// Build `POST /exec/{id}/start` request (adds `Connection: Upgrade` / `Upgrade: tcp` when attached).
pub fn buildStartExecRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    exec_id: []const u8,
    options: StartExecOptions?,
): !BuildRequestResult {
    const opts = options orelse StartExecOptions.defaultOptions();
    const escaped = try escapeSegmentAlloc(alloc, exec_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/exec/{s}/start", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const body = try opts.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }

    let res = try docker.buildRequest(
        alloc,
        path,
        Method.POST,
        null,
        try BodyType.full(alloc, body),
        DockerCredentialsHeader.none(),
        "application/json",
    );
    if (res.ok && !opts.detach) {
        try res.request.setHeader(alloc, "Connection", "Upgrade");
        try res.request.setHeader(alloc, "Upgrade", "tcp");
    }
    return res;
}

/// Build `GET /exec/{id}/json` request.
pub fn buildInspectExecRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    exec_id: []const u8,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, exec_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/exec/{s}/json", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// Build `POST /exec/{id}/resize` request.
pub fn buildResizeExecRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    exec_id: []const u8,
    options: ResizeExecOptions,
): !BuildRequestResult {
    const escaped = try escapeSegmentAlloc(alloc, exec_id);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/exec/{s}/resize", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPostJson(alloc, path, qs, null);
}

fn appendSep(alloc: std.mem.Allocator, out: *std.ArrayList(u8), first: *bool): !void {
    if (!first.*) try out.append(alloc, ',');
    first.* = false;
}

fn appendBool(alloc: std.mem.Allocator, out: *std.ArrayList(u8), first: *bool, key: []const u8, val: bool): !void {
    try appendSep(alloc, out, first);
    try out.append(alloc, '"');
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, "\":");
    try out.appendSlice(alloc, if (val) "true" else "false");
}
