import { trim } from "cap:ascii";
import { JakeError } from "./logger.cp";
import { fileExists, isDirectoryPath, fileMtimeNs, mkdirP } from "./file_utils.cp";
import { joinNamespace } from "./namespace.cp";
const std = @import("std");

pub enum TaskKind {
    JakeTask,
    FileTask,
    DirectoryTask,
}

pub enum TaskStatus {
    Unstarted,
    Started,
    Done,
    Failed,
}

pub struct TaskContext {
    pub full_name: []const u8 = "",
    pub args: []const []const u8 = [],
    pub prereqs: []const []const u8 = [],
    pub source: []const u8 = "",
    pub user_data: usize = 0,
}

pub type TaskActionFn = fn (ctx: *const TaskContext, allocator: std.mem.Allocator) !void;

pub struct ParsedPrereq {
    pub name: []u8 = "",
    pub args: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) allocator.free(_.name);
        for (a of _.args.items) allocator.free(a);
        _.args.deinit(allocator);
    }
}

/// Parse a prerequisite string such as `"build[prod,fast]"` into name `"build"` and args `["prod", "fast"]`.
pub fn parsePrereqName(allocator: std.mem.Allocator, raw: []const u8): !ParsedPrereq {
    let args = std.ArrayList([]u8).empty;
    errdefer {
        for (a of args.items) allocator.free(a);
        args.deinit(allocator);
    }
    if (lbr := std.mem.indexOfScalar(u8, raw, '[')) {
        const rbr = std.mem.lastIndexOfScalar(u8, raw, ']') orelse raw.len;
        const name = trim(raw[0..lbr]);
        if (rbr > lbr + 1) {
            const inner = raw[lbr + 1 .. rbr];
            let it = std.mem.splitScalar(u8, inner, ',');
            while (seg := it.next()) {
                const t = trim(seg);
                if (t.len > 0) try args.append(allocator, try allocator.dupe(u8, t));
            }
        }
        return ParsedPrereq{
            name: try allocator.dupe(u8, name),
            args: args,
        };
    }
    return ParsedPrereq{
        name: try allocator.dupe(u8, trim(raw)),
        args: args,
    };
}

pub struct TaskOptions {
    pub concurrency: usize = 1,
    pub async_task: bool = false,
}

pub struct JakeTask {
    pub name: []u8 = "",
    pub full_name: []u8 = "",
    pub namespace_path: []u8 = "",
    pub description: []u8 = "",
    pub source: []u8 = "",
    pub kind: TaskKind = TaskKind.JakeTask,
    pub status: TaskStatus = TaskStatus.Unstarted,
    pub prereqs: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    pub action: TaskActionFn? = null,
    pub concurrency: usize = 1,
    pub run_count: usize = 0,
    pub user_data: usize = 0,

    pub static fn init(
        allocator: std.mem.Allocator,
        name: []const u8,
        ns_path: []const u8,
        kind: TaskKind,
        prereqs: []const []const u8,
        action: TaskActionFn?,
        description: []const u8,
        opts: TaskOptions,
    ): !JakeTask {
        const full = try joinNamespace(allocator, ns_path, name);
        errdefer allocator.free(full);
        const ndup = try allocator.dupe(u8, name);
        errdefer allocator.free(ndup);
        const nsdup = if (ns_path.len > 0) try allocator.dupe(u8, ns_path) else try allocator.alloc(u8, 0);
        errdefer if (nsdup.len > 0) allocator.free(nsdup);
        const ddup = if (description.len > 0) try allocator.dupe(u8, description) else try allocator.alloc(u8, 0);
        errdefer if (ddup.len > 0) allocator.free(ddup);

        let plist = std.ArrayList([]u8).empty;
        errdefer {
            for (p of plist.items) allocator.free(p);
            plist.deinit(allocator);
        }
        for (p of prereqs) {
            try plist.append(allocator, try allocator.dupe(u8, p));
        }

        return JakeTask{
            name: ndup,
            full_name: full,
            namespace_path: nsdup,
            description: ddup,
            source: try allocator.alloc(u8, 0),
            kind: kind,
            status: TaskStatus.Unstarted,
            prereqs: plist,
            action: action,
            concurrency: if (opts.concurrency == 0) 1 else opts.concurrency,
            run_count: 0,
            user_data: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) allocator.free(_.name);
        if (_.full_name.len > 0) allocator.free(_.full_name);
        if (_.namespace_path.len > 0) allocator.free(_.namespace_path);
        if (_.description.len > 0) allocator.free(_.description);
        if (_.source.len > 0) allocator.free(_.source);
        for (p of _.prereqs.items) allocator.free(p);
        _.prereqs.deinit(allocator);
    }

    pub fn setSource(*_, allocator: std.mem.Allocator, src: []const u8): !void {
        if (_.source.len > 0) allocator.free(_.source);
        _.source = try allocator.dupe(u8, src);
    }

    pub fn addPrereq(*_, allocator: std.mem.Allocator, prereq: []const u8): !void {
        try _.prereqs.append(allocator, try allocator.dupe(u8, prereq));
    }

    pub fn reenable(*_) {
        _.status = TaskStatus.Unstarted;
    }

    /// Determine whether this task needs to execute (matching Jake's JakeTask/FileTask/DirectoryTask logic).
    pub fn isNeeded(): bool {
        if (_.status == TaskStatus.Done) return false;
        switch (_.kind) {
            .JakeTask => { return true; }
            .DirectoryTask => {
                return !fileExists(_.name) || !isDirectoryPath(_.name);
            }
            .FileTask => {
                const target_mtime = fileMtimeNs(_.name) orelse return true;
                for (p of _.prereqs.items) {
                    if (pm := fileMtimeNs(p)) {
                        if (pm > target_mtime) return true;
                    }
                }
                return false;
            }
        }
    }

    /// Execute the task's own action (assuming prerequisites have already run).
    pub fn execute(*_, allocator: std.mem.Allocator, args: []const []const u8): !void {
        if (!_.isNeeded()) {
            _.status = TaskStatus.Done;
            return;
        }
        _.status = TaskStatus.Started;
        if (_.kind == TaskKind.DirectoryTask) {
            try mkdirP(_.name);
        }
        if (act := _.action) {
            let prereq_slices = try allocator.alloc([]const u8, _.prereqs.items.len);
            defer allocator.free(prereq_slices);
            for (i of 0.._.prereqs.items.len) {
                const idx = @as(usize, @intCast(i));
                prereq_slices[idx] = _.prereqs.items[idx];
            }
            const ctx = TaskContext{
                full_name: _.full_name,
                args: args,
                prereqs: prereq_slices,
                source: _.source,
                user_data: _.user_data,
            };
            act(&ctx, allocator) catch {
                _.status = TaskStatus.Failed;
                return JakeError.TaskFailed;
            };
        }
        _.run_count += 1;
        _.status = TaskStatus.Done;
    }
}
