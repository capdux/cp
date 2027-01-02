// Docker Compose client abstractions (Local & Containerised) and `docker compose ps --format json` parser (src/compose/client/*).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { jsonExtractString } from "./json_codec.cp";
import { ComposeMode, LocalComposeOptions } from "./compose.cp";
import { ContainerisedComposeOptions } from "./compose_ext.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Parsed row from `docker compose ps --format json` (NDJSON output).
pub struct ComposePsEntry {
    id: []u8 = [],
    name: []u8 = [],
    service: []u8 = [],
    state: []u8 = [],
    health: []u8 = [],

    pub static fn parseJsonLine(alloc: std.mem.Allocator, line: []const u8): ComposePsEntry! {
        const cid = (jsonExtractString(alloc, line, "ID")?) orelse return TcErr.ComposeFailed;
        errdefer freeBytes(alloc, cid);
        const name = (jsonExtractString(alloc, line, "Name")?) orelse dupeBytes(alloc, "")?;
        errdefer freeBytes(alloc, name);
        const svc = (jsonExtractString(alloc, line, "Service")?) orelse dupeBytes(alloc, "")?;
        errdefer freeBytes(alloc, svc);
        const st = (jsonExtractString(alloc, line, "State")?) orelse dupeBytes(alloc, "running")?;
        errdefer freeBytes(alloc, st);
        const hl = (jsonExtractString(alloc, line, "Health")?) orelse dupeBytes(alloc, "")?;
        return ComposePsEntry{
            id: cid,
            name: name,
            service: svc,
            state: st,
            health: hl,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.id);
        freeBytes(alloc, _.name);
        freeBytes(alloc, _.service);
        freeBytes(alloc, _.state);
        freeBytes(alloc, _.health);
    }

    pub fn isRunning(): bool {
        return strEq(_.state, "running");
    }

    pub fn isHealthy(): bool {
        return strEq(_.health, "healthy");
    }
}

/// Parse newline-delimited JSON output from `docker compose ps --format json`.
pub fn parseComposePsNdjson(alloc: std.mem.Allocator, ndjson: []const u8): ManagedVec<ComposePsEntry>! {
    let entries = ManagedVec<ComposePsEntry>.init(alloc);
    errdefer {
        for (*e of entries.items) e.deinit(alloc);
        entries.deinit();
    }
    let pos: usize = 0;
    while (pos < ndjson.len) {
        let end = pos;
        while (end < ndjson.len && ndjson[end] != '\n') : (end += 1) {}
        const line = std.mem.trim(u8, ndjson[pos..end], " \t\r");
        pos = if (end < ndjson.len) end + 1 else ndjson.len;
        if (line.len == 0) continue;
        entries.push(ComposePsEntry.parseJsonLine(alloc, line)?)?;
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
            project_name: dupeBytes(alloc, project_name)?,
        };
    }

    pub static fn containerised(alloc: std.mem.Allocator, project_name: []const u8): ComposeClient! {
        return ComposeClient{
            mode: .Containerised,
            project_name: dupeBytes(alloc, project_name)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.project_name);
    }

    pub fn buildPsCommand(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        if (_.mode == .Containerised) {
            out.appendFmt("docker run --rm -v /var/run/docker.sock:/var/run/docker.sock docker:27-cli compose -p {s} ps --format json", .{_.project_name})?;
        } else {
            out.appendFmt("docker compose -p {s} ps --format json", .{_.project_name})?;
        }
        return out.toOwnedSlice();
    }
}
