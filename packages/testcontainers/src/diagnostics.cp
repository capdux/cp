// Testcontainers startup diagnostics, failure dump formatting, and lifecycle metrics.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { ContainerRecord, DockerClient } from "./client.cp";
import { LogSource } from "./logs.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub enum DiagnosticLevel: u8 {
    Info,
    Warn,
    Error,

    pub fn asStr(): []const u8 {
        return switch (_) { .Info => "INFO", .Warn => "WARN", .Error => "ERROR" };
    }
}

pub struct DiagnosticEntry {
    level: DiagnosticLevel = .Info,
    timestamp_ms: i64 = 0,
    container_id: []u8 = [],
    message: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, lvl: DiagnosticLevel, ts_ms: i64, cid: []const u8, msg: []const u8): DiagnosticEntry! {
        const c = dupeBytes(alloc, cid)?;
        errdefer freeBytes(alloc, c);
        return DiagnosticEntry{
            level: lvl,
            timestamp_ms: ts_ms,
            container_id: c,
            message: dupeBytes(alloc, msg)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.container_id);
        freeBytes(alloc, _.message);
    }
}

/// Collects structured lifecycle events and formats failure diagnostic reports
/// (container state, port bindings, and recent stdout/stderr tail).
pub struct DiagnosticRecorder {
    entries: ManagedVec<DiagnosticEntry> = ManagedVec<DiagnosticEntry>.init(std.heap.page_allocator),
    containers_started: u64 = 0,
    containers_failed: u64 = 0,
    total_startup_ms: u64 = 0,

    pub static fn init(): DiagnosticRecorder { return DiagnosticRecorder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn record(*_, alloc: std.mem.Allocator, lvl: DiagnosticLevel, ts_ms: i64, cid: []const u8, msg: []const u8): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(DiagnosticEntry.init(alloc, lvl, ts_ms, cid, msg)?)?;
    }

    pub fn recordStartupSuccess(*_, duration_ms: u64) {
        _.containers_started += 1;
        _.total_startup_ms += duration_ms;
    }

    pub fn recordStartupFailure(*_) {
        _.containers_failed += 1;
    }

    pub fn averageStartupMs(): u64 {
        if (_.containers_started == 0) return 0;
        return _.total_startup_ms / _.containers_started;
    }

    pub fn entryCount(): usize { return _.entries.items.len; }

    /// Format a rich failure diagnostic dump for `container_id` including its
    /// status, image, port map, and stdout/stderr output.
    pub static fn formatFailureReport(alloc: std.mem.Allocator, client: *DockerClient, container_id: []const u8): ([]u8)! {
        const rec = client.findContainer(container_id) orelse {
            return std.fmt.allocPrint(alloc, "Container '{s}' not found in DockerClient", .{container_id});
        };
        const ports_json = rec.ports.toJson(alloc)?;
        defer freeBytes(alloc, ports_json);
        const stdout_bytes = rec.logs.collectBytes(alloc, .StdOut)?;
        defer freeBytes(alloc, stdout_bytes);
        const stderr_bytes = rec.logs.collectBytes(alloc, .StdErr)?;
        defer freeBytes(alloc, stderr_bytes);

        return std.fmt.allocPrint(
            alloc,
            "=== Testcontainers Failure Report ===\nContainer: {s} ({s})\nImage: {s}\nStatus: {s}\nPorts: {s}\n--- STDOUT ---\n{s}\n--- STDERR ---\n{s}\n",
            .{ rec.id, rec.name, rec.image_ref, rec.status.asStr(), ports_json, stdout_bytes, stderr_bytes },
        );
    }
}
