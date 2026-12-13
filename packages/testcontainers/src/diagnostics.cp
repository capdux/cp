// Testcontainers startup diagnostics, failure dump formatting, and lifecycle metrics.

const std = @import("std");
import { ContainerRecord, DockerClient } from "./client.cp";
import { LogSource } from "./logs.cp";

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
        const c = alloc.dupe(u8, cid)?;
        errdefer alloc.free(c);
        return DiagnosticEntry{
            level: lvl,
            timestamp_ms: ts_ms,
            container_id: c,
            message: alloc.dupe(u8, msg)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.container_id.len > 0) alloc.free(_.container_id);
        if (_.message.len > 0) alloc.free(_.message);
    }
}

/// Collects structured lifecycle events and formats failure diagnostic reports
/// (container state, port bindings, and recent stdout/stderr tail).
pub struct DiagnosticRecorder {
    entries: std.ArrayList(DiagnosticEntry) = std.ArrayList(DiagnosticEntry).empty,
    containers_started: u64 = 0,
    containers_failed: u64 = 0,
    total_startup_ms: u64 = 0,

    pub static fn init(): DiagnosticRecorder { return DiagnosticRecorder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit(alloc);
    }

    pub fn record(*_, alloc: std.mem.Allocator, lvl: DiagnosticLevel, ts_ms: i64, cid: []const u8, msg: []const u8): !void {
        _.entries.append(alloc, DiagnosticEntry.init(alloc, lvl, ts_ms, cid, msg)?)?;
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
        defer alloc.free(ports_json);
        const stdout_bytes = rec.logs.collectBytes(alloc, .StdOut)?;
        defer alloc.free(stdout_bytes);
        const stderr_bytes = rec.logs.collectBytes(alloc, .StdErr)?;
        defer alloc.free(stderr_bytes);

        return std.fmt.allocPrint(
            alloc,
            "=== Testcontainers Failure Report ===\nContainer: {s} ({s})\nImage: {s}\nStatus: {s}\nPorts: {s}\n--- STDOUT ---\n{s}\n--- STDERR ---\n{s}\n",
            .{ rec.id, rec.name, rec.image_ref, rec.status.asStr(), ports_json, stdout_bytes, stderr_bytes },
        );
    }
}
