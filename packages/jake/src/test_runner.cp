import { sha256 } from "cap:crypto";
import { fileMtimeNs } from "./file_utils.cp";
import { ManagedVec, OwnedBytes } from "cap:col";
const std = @import("std");

pub struct TestCaseResult {
    pub name: []u8 = "",
    pub passed: bool = true,
    pub duration_ms: f64 = 0.0,
    pub error_message: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.error_message.len > 0) unsafe { allocator.free(_.error_message); }
    }
}

pub struct TestSuiteReport {
    pub suite_name: []u8 = "",
    pub cases: ManagedVec<TestCaseResult> = ManagedVec<TestCaseResult>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator, suite_name: []const u8): !TestSuiteReport {
        let sn = try OwnedBytes.fromSlice(allocator, suite_name);
        return TestSuiteReport{
            suite_name: try sn.toOwnedSlice(),
            cases: ManagedVec<TestCaseResult>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.suite_name.len > 0) unsafe { allocator.free(_.suite_name); }
        for (i of 0.._.cases.items.len) {
            _.cases.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.cases.deinit();
    }

    pub fn addPass(*_, allocator: std.mem.Allocator, name: []const u8, duration_ms: f64): !void {
        if (_.cases.buf.len == 0) _.cases.alloc = allocator;
        let nb = try OwnedBytes.fromSlice(allocator, name);
        try _.cases.push(TestCaseResult{
            name: try nb.toOwnedSlice(),
            passed: true,
            duration_ms: duration_ms,
            error_message: "",
        });
    }

    pub fn addFail(*_, allocator: std.mem.Allocator, name: []const u8, duration_ms: f64, err_msg: []const u8): !void {
        if (_.cases.buf.len == 0) _.cases.alloc = allocator;
        let nb = try OwnedBytes.fromSlice(allocator, name);
        let eb = try OwnedBytes.fromSlice(allocator, err_msg);
        try _.cases.push(TestCaseResult{
            name: try nb.toOwnedSlice(),
            passed: false,
            duration_ms: duration_ms,
            error_message: try eb.toOwnedSlice(),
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
        let out = OwnedBytes.init(allocator);
        try out.appendFmt("TAP version 13\n1..{d}\n", .{_.cases.items.len});

        for (i of 0.._.cases.items.len) {
            const idx = @as(usize, @intCast(i));
            const c = _.cases.items[idx];
            const status: []const u8 = if (c.passed) "ok" else "not ok";
            try out.appendFmt("{s} {d} - {s}\n", .{ status, idx + 1, c.name });
            if (!c.passed && c.error_message.len > 0) {
                try out.appendFmt("  # {s}\n", .{c.error_message});
            }
        }
        return try out.toOwnedSlice();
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
    let out = ManagedVec<[]u8>.init(allocator);
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit();
    }
    for (n of names) {
        if (filter.len == 0 || std.mem.indexOf(u8, n, filter) != null) {
            let b = try OwnedBytes.fromSlice(allocator, n);
            try out.push(try b.toOwnedSlice());
        }
    }
    return try out.toOwnedSlice();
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
    pub entries: ManagedVec<FileFingerprint> = ManagedVec<FileFingerprint>.init(std.heap.page_allocator),

    pub static fn init(): BuildCache {
        return BuildCache{ entries: ManagedVec<FileFingerprint>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { allocator.free(e.path); }
            unsafe { allocator.free(e.hash); }
        }
        _.entries.deinit();
    }

    pub fn recordContent(*_, allocator: std.mem.Allocator, path: []const u8, content: []const u8): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        const digest = sha256(content);
        const mtime = fileMtimeNs(path) orelse 0;
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.entries.items[idx].path, path)) {
                unsafe { allocator.free(_.entries.items[idx].hash); }
                let hb = try OwnedBytes.fromSlice(allocator, digest);
                _.entries.items[idx].hash = try hb.toOwnedSlice();
                _.entries.items[idx].mtime_ns = mtime;
                return;
            }
        }
        let pb = try OwnedBytes.fromSlice(allocator, path);
        const pdup = try pb.toOwnedSlice();
        errdefer { unsafe { allocator.free(pdup); } }
        let hb = try OwnedBytes.fromSlice(allocator, digest);
        try _.entries.push(FileFingerprint{ path: pdup, hash: try hb.toOwnedSlice(), mtime_ns: mtime });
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
