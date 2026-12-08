import { sha256 } from "cap:crypto";
import { fileMtimeNs } from "./file_utils.cp";
const std = @import("std");

pub struct TestCaseResult {
    pub name: []u8 = "",
    pub passed: bool = true,
    pub duration_ms: f64 = 0.0,
    pub error_message: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) allocator.free(_.name);
        if (_.error_message.len > 0) allocator.free(_.error_message);
    }
}

pub struct TestSuiteReport {
    pub suite_name: []u8 = "",
    pub cases: std.ArrayList(TestCaseResult) = std.ArrayList(TestCaseResult).empty,

    pub static fn init(allocator: std.mem.Allocator, suite_name: []const u8): !TestSuiteReport {
        return TestSuiteReport{
            suite_name: try allocator.dupe(u8, suite_name),
            cases: std.ArrayList(TestCaseResult).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.suite_name.len > 0) allocator.free(_.suite_name);
        for (i of 0.._.cases.items.len) {
            _.cases.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.cases.deinit(allocator);
    }

    pub fn addPass(*_, allocator: std.mem.Allocator, name: []const u8, duration_ms: f64): !void {
        try _.cases.append(allocator, TestCaseResult{
            name: try allocator.dupe(u8, name),
            passed: true,
            duration_ms: duration_ms,
            error_message: "",
        });
    }

    pub fn addFail(*_, allocator: std.mem.Allocator, name: []const u8, duration_ms: f64, err_msg: []const u8): !void {
        try _.cases.append(allocator, TestCaseResult{
            name: try allocator.dupe(u8, name),
            passed: false,
            duration_ms: duration_ms,
            error_message: try allocator.dupe(u8, err_msg),
        });
    }

    pub fn passedCount(): usize {
        let n: usize = 0;
        for (c of _.cases.items) {
            if (c.passed) n += 1;
        }
        return n;
    }

    pub fn failedCount(): usize {
        return _.cases.items.len - _.passedCount();
    }

    pub fn totalDurationMs(): f64 {
        let sum: f64 = 0.0;
        for (c of _.cases.items) sum += c.duration_ms;
        return sum;
    }

    /// Format suite results in TAP (Test Anything Protocol v13) format.
    pub fn formatTap(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        const head = try std.fmt.allocPrint(allocator, "TAP version 13\n1..{d}\n", .{_.cases.items.len});
        defer allocator.free(head);
        try out.appendSlice(allocator, head);

        for (i of 0.._.cases.items.len) {
            const idx = @as(usize, @intCast(i));
            const c = _.cases.items[idx];
            const status: []const u8 = if (c.passed) "ok" else "not ok";
            const line = try std.fmt.allocPrint(allocator, "{s} {d} - {s}\n", .{ status, idx + 1, c.name });
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            if (!c.passed && c.error_message.len > 0) {
                const diag = try std.fmt.allocPrint(allocator, "  # {s}\n", .{c.error_message});
                defer allocator.free(diag);
                try out.appendSlice(allocator, diag);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Format human-readable Jake test summary.
    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "{s}: {d} passed, {d} failed, {d} total ({d:.2}ms)",
            .{ _.suite_name, _.passedCount(), _.failedCount(), _.cases.items.len, _.totalDurationMs() },
        );
    }
}

/// Filter test names by substring pattern (matching `jake test[pattern]`).
pub fn filterTestNames(allocator: std.mem.Allocator, names: []const []const u8, filter: []const u8): ![][]u8 {
    let out = std.ArrayList([]u8).empty;
    errdefer {
        for (s of out.items) allocator.free(s);
        out.deinit(allocator);
    }
    for (n of names) {
        if (filter.len == 0 || std.mem.indexOf(u8, n, filter) != null) {
            try out.append(allocator, try allocator.dupe(u8, n));
        }
    }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Incremental Content-Hash Build Cache (for FileTask / Rule dirty checks)
// ============================================================================

pub struct FileFingerprint {
    pub path: []u8 = "",
    pub hash: []u8 = "",
    pub mtime_ns: i128 = 0,
}

pub struct BuildCache {
    pub entries: std.ArrayList(FileFingerprint) = std.ArrayList(FileFingerprint).empty,

    pub static fn init(): BuildCache {
        return BuildCache{ entries: std.ArrayList(FileFingerprint).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            allocator.free(e.path);
            allocator.free(e.hash);
        }
        _.entries.deinit(allocator);
    }

    pub fn recordContent(*_, allocator: std.mem.Allocator, path: []const u8, content: []const u8): !void {
        const digest = sha256(content);
        const mtime = fileMtimeNs(path) orelse 0;
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.entries.items[idx].path, path)) {
                allocator.free(_.entries.items[idx].hash);
                _.entries.items[idx].hash = try allocator.dupe(u8, digest);
                _.entries.items[idx].mtime_ns = mtime;
                return;
            }
        }
        const pdup = try allocator.dupe(u8, path);
        errdefer allocator.free(pdup);
        const hdup = try allocator.dupe(u8, digest);
        try _.entries.append(allocator, FileFingerprint{ path: pdup, hash: hdup, mtime_ns: mtime });
    }

    pub fn isContentChanged(path: []const u8, content: []const u8): bool {
        const digest = sha256(content);
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.path, path)) {
                return !std.mem.eql(u8, e.hash, digest);
            }
        }
        return true;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}
