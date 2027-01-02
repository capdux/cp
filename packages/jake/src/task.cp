import { trim } from "cap:ascii";
import { JakeError } from "./logger.cp";
import { fileExists, isDirectoryPath, fileMtimeNs, mkdirP } from "./file_utils.cp";
import { joinNamespace } from "./namespace.cp";
import { ManagedVec, OwnedBytes } from "cap:col";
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

pub type TaskActionFn = fn (ctx: *const TaskContext, allocator: std.mem.Allocator) anyerror!void;

pub struct ParsedPrereq {
    pub name: []u8 = "",
    pub args: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        for (a of _.args.items) unsafe { allocator.free(a); }
        _.args.deinit();
    }
}

/// Parse a prerequisite string such as `"build[prod,fast]"` into name `"build"` and args `["prod", "fast"]`.
pub fn parsePrereqName(allocator: std.mem.Allocator, raw: []const u8): !ParsedPrereq {
    let args = ManagedVec<[]u8>.init(allocator);
    errdefer {
        for (a of args.items) unsafe { allocator.free(a); }
        args.deinit();
    }
    if (lbr := std.mem.indexOfScalar(u8, raw, '[')) {
        const rbr = std.mem.lastIndexOfScalar(u8, raw, ']') orelse raw.len;
        const name = trim(raw[0..lbr]);
        if (rbr > lbr + 1) {
            const inner = raw[lbr + 1 .. rbr];
            let it = std.mem.splitScalar(u8, inner, ',');
            while (seg := it.next()) {
                const t = trim(seg);
                if (t.len > 0) {
                    let b = try OwnedBytes.fromSlice(allocator, t);
                    try args.push(try b.toOwnedSlice());
                }
            }
        }
        let nb = try OwnedBytes.fromSlice(allocator, name);
        return ParsedPrereq{
            name: try nb.toOwnedSlice(),
            args: args,
        };
    }
    let nb = try OwnedBytes.fromSlice(allocator, trim(raw));
    return ParsedPrereq{
        name: try nb.toOwnedSlice(),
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
    pub prereqs: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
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
        errdefer { unsafe { allocator.free(full); } }
        const ndup = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(ndup); } }
        const nsdup = if (ns_path.len > 0) try unsafe { allocator.dupe(u8, ns_path) } else try unsafe { allocator.alloc(u8, 0) };
        errdefer if (nsdup.len > 0) unsafe { allocator.free(nsdup); }
        const ddup = if (description.len > 0) try unsafe { allocator.dupe(u8, description) } else try unsafe { allocator.alloc(u8, 0) };
        errdefer if (ddup.len > 0) unsafe { allocator.free(ddup); }

        let plist = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (p of plist.items) unsafe { allocator.free(p); }
            plist.deinit();
        }
        for (p of prereqs) {
            try plist.push(try unsafe { allocator.dupe(u8, p) });
        }

        return JakeTask{
            name: ndup,
            full_name: full,
            namespace_path: nsdup,
            description: ddup,
            source: try unsafe { allocator.alloc(u8, 0) },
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
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.full_name.len > 0) unsafe { allocator.free(_.full_name); }
        if (_.namespace_path.len > 0) unsafe { allocator.free(_.namespace_path); }
        if (_.description.len > 0) unsafe { allocator.free(_.description); }
        if (_.source.len > 0) unsafe { allocator.free(_.source); }
        for (p of _.prereqs.items) unsafe { allocator.free(p); }
        _.prereqs.deinit();
    }

    pub fn setSource(*_, allocator: std.mem.Allocator, src: []const u8): !void {
        if (_.source.len > 0) unsafe { allocator.free(_.source); }
        let b = try OwnedBytes.fromSlice(allocator, src);
        _.source = try b.toOwnedSlice();
    }

    pub fn addPrereq(*_, allocator: std.mem.Allocator, prereq: []const u8): !void {
        if (_.prereqs.buf.len == 0) _.prereqs.alloc = allocator;
        let b = try OwnedBytes.fromSlice(allocator, prereq);
        try _.prereqs.push(try b.toOwnedSlice());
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
            let prereq_slices = ManagedVec<[]const u8>.init(allocator);
            for (p of _.prereqs.items) {
                try prereq_slices.push(p);
            }
            const ctx = TaskContext{
                full_name: _.full_name,
                args: args,
                prereqs: prereq_slices.items,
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
