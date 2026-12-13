// Docker Compose client abstractions (Local & Containerised) and `docker compose ps --format json` parser (src/compose/client/*).

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { jsonExtractString } from "./json_codec.cp";
import { ComposeMode, LocalComposeOptions } from "./compose.cp";
import { ContainerisedComposeOptions } from "./compose_ext.cp";

/// Parsed row from `docker compose ps --format json` (NDJSON output).
pub struct ComposePsEntry {
    id: []u8 = [],
    name: []u8 = [],
    service: []u8 = [],
    state: []u8 = [],
    health: []u8 = [],

    pub static fn parseJsonLine(alloc: std.mem.Allocator, line: []const u8): ComposePsEntry! {
        const cid = (jsonExtractString(alloc, line, "ID")?) orelse return TcErr.ComposeFailed;
        errdefer alloc.free(cid);
        const name = (jsonExtractString(alloc, line, "Name")?) orelse alloc.dupe(u8, "")?;
        errdefer alloc.free(name);
        const svc = (jsonExtractString(alloc, line, "Service")?) orelse alloc.dupe(u8, "")?;
        errdefer alloc.free(svc);
        const st = (jsonExtractString(alloc, line, "State")?) orelse alloc.dupe(u8, "running")?;
        errdefer alloc.free(st);
        const hl = (jsonExtractString(alloc, line, "Health")?) orelse alloc.dupe(u8, "")?;
        return ComposePsEntry{
            id: cid,
            name: name,
            service: svc,
            state: st,
            health: hl,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        if (_.name.len > 0) alloc.free(_.name);
        if (_.service.len > 0) alloc.free(_.service);
        if (_.state.len > 0) alloc.free(_.state);
        if (_.health.len > 0) alloc.free(_.health);
    }

    pub fn isRunning(): bool {
        return strEq(_.state, "running");
    }

    pub fn isHealthy(): bool {
        return strEq(_.health, "healthy");
    }
}

/// Parse newline-delimited JSON output from `docker compose ps --format json`.
pub fn parseComposePsNdjson(alloc: std.mem.Allocator, ndjson: []const u8): std.ArrayList(ComposePsEntry)! {
    let entries: std.ArrayList(ComposePsEntry) = std.ArrayList(ComposePsEntry).empty;
    errdefer {
        for (*e of entries.items) e.deinit(alloc);
        entries.deinit(alloc);
    }
    let pos: usize = 0;
    while (pos < ndjson.len) {
        let end = pos;
        while (end < ndjson.len && ndjson[end] != '\n') : (end += 1) {}
        const line = std.mem.trim(u8, ndjson[pos..end], " \t\r");
        pos = if (end < ndjson.len) end + 1 else ndjson.len;
        if (line.len == 0) continue;
        entries.append(alloc, ComposePsEntry.parseJsonLine(alloc, line)?)?;
    }
    return entries;
}

/// Client wrapper encapsulating local vs containerised Docker Compose invocation.
pub struct ComposeClient {
    mode: ComposeMode = .Local,
    project_name: []u8 = [],

    pub static fn local(alloc: std.mem.Allocator, project_name: []const u8): ComposeClient! {
        return ComposeClient{
            mode: .Local,
            project_name: alloc.dupe(u8, project_name)?,
        };
    }

    pub static fn containerised(alloc: std.mem.Allocator, project_name: []const u8): ComposeClient! {
        return ComposeClient{
            mode: .Containerised,
            project_name: alloc.dupe(u8, project_name)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.project_name.len > 0) alloc.free(_.project_name);
    }

    pub fn buildPsCommand(alloc: std.mem.Allocator): ([]u8)! {
        if (_.mode == .Containerised) {
            return std.fmt.allocPrint(alloc, "docker run --rm -v /var/run/docker.sock:/var/run/docker.sock docker:27-cli compose -p {s} ps --format json", .{_.project_name});
        }
        return std.fmt.allocPrint(alloc, "docker compose -p {s} ps --format json", .{_.project_name});
    }
}
