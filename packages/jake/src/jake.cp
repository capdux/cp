import { JakeError, Logger } from "./logger.cp";
import { Namespace, joinNamespace, splitNamespace, resolveNamespaceName } from "./namespace.cp";
import { JakeTask, TaskKind, TaskStatus, TaskActionFn, TaskOptions, parsePrereqName } from "./task.cp";
import { Rule } from "./rule.cp";
import { Program } from "./program.cp";
import { fileExists } from "./file_utils.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub struct Jake {
    pub tasks: std.ArrayList(JakeTask) = std.ArrayList(JakeTask).empty,
    pub namespaces: std.ArrayList(Namespace) = std.ArrayList(Namespace).empty,
    pub rules: std.ArrayList(Rule) = std.ArrayList(Rule).empty,
    pub ns_stack: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    pub current_desc: []u8 = "",
    pub logger: Logger = Logger.init(false),
    pub program: Program = Program.init(),
    pub execution_log: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator): !Jake {
        let j = Jake{
            tasks: std.ArrayList(JakeTask).empty,
            namespaces: std.ArrayList(Namespace).empty,
            rules: std.ArrayList(Rule).empty,
            ns_stack: std.ArrayList([]u8).empty,
            current_desc: try unsafe { allocator.alloc(u8, 0) },
            logger: Logger.init(false),
            program: Program.init(),
            execution_log: std.ArrayList([]u8).empty,
        };
        errdefer j.deinit(allocator);
        try j.namespaces.append(allocator, try Namespace.initRoot(allocator));
        return j;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.tasks.items.len) {
            _.tasks.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.tasks.deinit(allocator);
        for (i of 0.._.namespaces.items.len) {
            _.namespaces.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.namespaces.deinit(allocator);
        for (i of 0.._.rules.items.len) {
            _.rules.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.rules.deinit(allocator);
        for (s of _.ns_stack.items) unsafe { allocator.free(s); }
        _.ns_stack.deinit(allocator);
        if (_.current_desc.len > 0) unsafe { allocator.free(_.current_desc); }
        _.logger.deinit(allocator);
        _.program.deinit(allocator);
        for (e of _.execution_log.items) unsafe { allocator.free(e); }
        _.execution_log.deinit(allocator);
    }

    pub fn currentNamespacePath(): []const u8 {
        if (_.ns_stack.items.len == 0) return "";
        return _.ns_stack.items[_.ns_stack.items.len - 1];
    }

    /// Set the description for the next declared task (matching `desc("...")`).
    pub fn desc(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        if (_.current_desc.len > 0) unsafe { allocator.free(_.current_desc); }
        _.current_desc = try unsafe { allocator.dupe(u8, text) };
    }

    fn takeDesc(*_, allocator: std.mem.Allocator): ![]u8 {
        const d = _.current_desc;
        _.current_desc = try unsafe { allocator.alloc(u8, 0) };
        return d;
    }

    /// Enter a named namespace (call `endNamespace` when leaving).
    pub fn beginNamespace(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        const parent = _.currentNamespacePath();
        const full = try joinNamespace(allocator, parent, name);
        errdefer { unsafe { allocator.free(full); } }

        let exists_ns = false;
        for (ns of _.namespaces.items) {
            if (std.mem.eql(u8, ns.full_path, full)) {
                exists_ns = true;
                break;
            }
        }
        if (!exists_ns) {
            const new_ns = try Namespace.init(allocator, name, parent);
            try _.namespaces.append(allocator, new_ns);
            for (i of 0.._.namespaces.items.len) {
                const idx = @as(usize, @intCast(i));
                if (std.mem.eql(u8, _.namespaces.items[idx].full_path, parent)) {
                    try _.namespaces.items[idx].addChildNamespace(allocator, full);
                    break;
                }
            }
        }
        try _.ns_stack.append(allocator, full);
    }

    pub fn endNamespace(*_, allocator: std.mem.Allocator) {
        if (_.ns_stack.items.len > 0) {
            const popped = _.ns_stack.pop().?;
            unsafe { allocator.free(popped); }
        }
    }

    /// Register a standard task (matching `task(name, prereqs, action)`).
    pub fn task(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        prereqs: []const []const u8,
        action: TaskActionFn?,
    ): !usize {
        return try _.registerTask(allocator, name, TaskKind.JakeTask, prereqs, action, TaskOptions{});
    }

    /// Register a file task (matching `file(name, prereqs, action)`).
    pub fn file(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        prereqs: []const []const u8,
        action: TaskActionFn?,
    ): !usize {
        return try _.registerTask(allocator, name, TaskKind.FileTask, prereqs, action, TaskOptions{});
    }

    /// Register a directory task (matching `directory(name)`).
    pub fn directory(*_, allocator: std.mem.Allocator, name: []const u8): !usize {
        const empty_p: [0][]const u8 = [];
        return try _.registerTask(allocator, name, TaskKind.DirectoryTask, &empty_p, null, TaskOptions{});
    }

    fn registerTask(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        kind: TaskKind,
        prereqs: []const []const u8,
        action: TaskActionFn?,
        opts: TaskOptions,
    ): !usize {
        const ns_path = _.currentNamespacePath();
        const desc_str = try _.takeDesc(allocator);
        defer { unsafe { allocator.free(desc_str); } }

        const full = try joinNamespace(allocator, ns_path, name);
        defer { unsafe { allocator.free(full); } }

        // If task already exists, enhance it with additional prereqs / action (Rake/Jake semantics)
        for (i of 0.._.tasks.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.tasks.items[idx].full_name, full)) {
                for (p of prereqs) try _.tasks.items[idx].addPrereq(allocator, p);
                if (action != null) _.tasks.items[idx].action = action;
                if (desc_str.len > 0) {
                    if (_.tasks.items[idx].description.len > 0) unsafe { allocator.free(_.tasks.items[idx].description); }
                    _.tasks.items[idx].description = try unsafe { allocator.dupe(u8, desc_str) };
                }
                return idx;
            }
        }

        const idx = _.tasks.items.len;
        const t = try JakeTask.init(allocator, name, ns_path, kind, prereqs, action, desc_str, opts);
        try _.tasks.append(allocator, t);

        for (i of 0.._.namespaces.items.len) {
            const nidx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.namespaces.items[nidx].full_path, ns_path)) {
                try _.namespaces.items[nidx].addTask(allocator, full);
                break;
            }
        }
        return idx;
    }

    /// Register a pattern rule (matching `rule(pattern, source, prereqs, action)`).
    pub fn rule(
        *_,
        allocator: std.mem.Allocator,
        pattern: []const u8,
        source_pattern: []const u8,
        prereqs: []const []const u8,
        action: TaskActionFn?,
    ): !usize {
        const ns_path = _.currentNamespacePath();
        const desc_str = try _.takeDesc(allocator);
        defer { unsafe { allocator.free(desc_str); } }
        const idx = _.rules.items.len;
        const r = try Rule.init(allocator, pattern, source_pattern, ns_path, prereqs, action, desc_str);
        try _.rules.append(allocator, r);
        for (i of 0.._.namespaces.items.len) {
            const nidx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.namespaces.items[nidx].full_path, ns_path)) {
                try _.namespaces.items[nidx].addRule(allocator, idx);
                break;
            }
        }
        return idx;
    }

    pub fn findTaskIndex(full_name: []const u8): usize? {
        for (i of 0.._.tasks.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.tasks.items[idx].full_name, full_name)) return idx;
        }
        return null;
    }

    /// Attempt to synthesize a FileTask from a matching pattern Rule for `target_name`.
    pub fn attemptRule(*_, allocator: std.mem.Allocator, target_name: []const u8): !usize? {
        let i = _.rules.items.len;
        while (i > 0) {
            i -= 1;
            const r = &_.rules.items[i];
            if (r.matches(target_name)) {
                const src = try r.getSource(allocator, target_name);
                defer { unsafe { allocator.free(src); } }
                // Ensure source exists or can be produced by a task
                if (!fileExists(src) && _.findTaskIndex(src) == null) continue;
                let plist = ManagedVec<[]const u8>.init(allocator);
                try plist.push(src);
                for (p of r.prereqs.items) try plist.push(p);
                const tid = try _.registerTask(allocator, target_name, TaskKind.FileTask, plist.items, r.action, TaskOptions{});
                try _.tasks.items[tid].setSource(allocator, src);
                return tid;
            }
        }
        return null;
    }

    /// Invoke a task by name (supporting `task[arg1,arg2]` syntax, prerequisites, cycle detection, and rules).
    pub fn invoke(*_, allocator: std.mem.Allocator, invocation: []const u8): !void {
        let parsed = try parsePrereqName(allocator, invocation);
        defer parsed.deinit(allocator);

        let arg_slices = try unsafe { allocator.alloc([]const u8, parsed.args.items.len) };
        defer { unsafe { allocator.free(arg_slices); } }
        for (i of 0..parsed.args.items.len) {
            const idx = @as(usize, @intCast(i));
            arg_slices[idx] = parsed.args.items[idx];
        }

        let visiting = std.ArrayList([]const u8).empty;
        defer visiting.deinit(allocator);
        try _.runTaskRecursive(allocator, parsed.name, "", arg_slices, &visiting);
    }

    fn runTaskRecursive(
        *_,
        allocator: std.mem.Allocator,
        raw_name: []const u8,
        caller_ns: []const u8,
        args: []const []const u8,
        visiting: *std.ArrayList([]const u8),
    ): !void {
        // Resolve task in caller_ns first, then root
        const scoped = try resolveNamespaceName(allocator, caller_ns, raw_name);
        defer { unsafe { allocator.free(scoped); } }

        let tid_opt = _.findTaskIndex(scoped);
        if (tid_opt == null) {
            tid_opt = _.findTaskIndex(raw_name);
        }
        if (tid_opt == null) {
            tid_opt = try _.attemptRule(allocator, raw_name);
        }
        if (tid_opt == null) {
            // If it's an existing file on disk, treat as an already-satisfied placeholder file prerequisite
            if (fileExists(raw_name)) return;
            return JakeError.TaskNotFound;
        }
        const tid = tid_opt.?;

        // Cycle check
        const target_full = _.tasks.items[tid].full_name;
        for (v of visiting.items) {
            if (std.mem.eql(u8, v, target_full)) return JakeError.CyclicDependency;
        }
        if (_.tasks.items[tid].status == TaskStatus.Done && !_.program.opts.always_make) {
            return;
        }

        try visiting.append(allocator, target_full);
        defer * = visiting.pop();

        // Snapshot prereqs (since running rules could reallocate _.tasks)
        const ns_copy = try unsafe { allocator.dupe(u8, _.tasks.items[tid].namespace_path) };
        defer { unsafe { allocator.free(ns_copy); } }
        let prereq_copies = std.ArrayList([]u8).empty;
        defer {
            for (p of prereq_copies.items) unsafe { allocator.free(p); }
            prereq_copies.deinit(allocator);
        }
        for (p of _.tasks.items[tid].prereqs.items) {
            try prereq_copies.append(allocator, try unsafe { allocator.dupe(u8, p) });
        }

        // Run prerequisites first
        for (pr of prereq_copies.items) {
            let pp = try parsePrereqName(allocator, pr);
            defer pp.deinit(allocator);
            let pargs = try unsafe { allocator.alloc([]const u8, pp.args.items.len) };
            defer { unsafe { allocator.free(pargs); } }
            for (i of 0..pp.args.items.len) {
                const idx = @as(usize, @intCast(i));
                pargs[idx] = pp.args.items[idx];
            }
            try _.runTaskRecursive(allocator, pp.name, ns_copy, pargs, visiting);
        }

        // Re-locate task index (safe if rules appended new tasks)
        const cur_tid = _.findTaskIndex(scoped) orelse (_.findTaskIndex(raw_name) orelse tid);
        if (_.program.opts.always_make) {
            _.tasks.items[cur_tid].reenable();
        }
        const was_needed = _.tasks.items[cur_tid].isNeeded();
        try _.tasks.items[cur_tid].execute(allocator, args);
        if (was_needed) {
            try _.execution_log.append(allocator, try unsafe { allocator.dupe(u8, _.tasks.items[cur_tid].full_name) });
            try _.logger.log(allocator, _.tasks.items[cur_tid].full_name);
        }
    }

    /// Format all tasks with descriptions (matching `jake -T [filter]`).
    pub fn formatTaskDescriptions(allocator: std.mem.Allocator, filter: []const u8): ![]u8 {
        let max_len: usize = 0;
        for (t of _.tasks.items) {
            if (t.description.len == 0) continue;
            if (filter.len > 0 && std.mem.indexOf(u8, t.full_name, filter) == null) continue;
            if (t.full_name.len > max_len) max_len = t.full_name.len;
        }
        let out = OwnedBytes.init(allocator);
        for (t of _.tasks.items) {
            if (t.description.len == 0) continue;
            if (filter.len > 0 && std.mem.indexOf(u8, t.full_name, filter) == null) continue;
            try out.appendSlice("jake ");
            try out.appendSlice(t.full_name);
            let pad = max_len - t.full_name.len + 2;
            while (pad > 0) {
                try out.appendByte(' ');
                pad -= 1;
            }
            try out.appendSlice("# ");
            try out.appendSlice(t.description);
            try out.appendByte('\n');
        }
        return try out.toOwnedSlice();
    }

    /// Run CLI arguments through `Program` and execute requested tasks.
    pub fn runCli(*_, allocator: std.mem.Allocator, argv: []const []const u8): !void {
        try _.program.parseArgs(allocator, argv);
        _.logger.quiet = _.program.opts.quiet;
        if (_.program.opts.help || _.program.opts.version || _.program.opts.list_tasks) {
            return;
        }
        for (tname of _.program.task_names.items) {
            try _.invoke(allocator, tname);
        }
    }
}
