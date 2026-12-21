import { JakeError } from "./logger.cp";
import { JakeTask, parsePrereqName } from "./task.cp";
import { resolveNamespaceName } from "./namespace.cp";
import { Jake } from "./jake.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct DependencyEdge {
    pub from_task: []u8 = "",
    pub to_prereq: []u8 = "",
}

pub struct ParallelWave {
    pub level: usize = 0,
    pub task_names: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (n of _.task_names.items) unsafe { allocator.free(n); }
        _.task_names.deinit(allocator);
    }
}

pub struct ExecutionPlan {
    pub order: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    pub waves: std.ArrayList(ParallelWave) = std.ArrayList(ParallelWave).empty,

    pub static fn init(): ExecutionPlan {
        return ExecutionPlan{
            order: std.ArrayList([]u8).empty,
            waves: std.ArrayList(ParallelWave).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (n of _.order.items) unsafe { allocator.free(n); }
        _.order.deinit(allocator);
        for (i of 0.._.waves.items.len) {
            _.waves.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.waves.deinit(allocator);
    }

    pub fn totalTasks(): usize {
        return _.order.items.len;
    }

    pub fn waveCount(): usize {
        return _.waves.items.len;
    }
}

/// Build a complete topological execution plan + parallel execution waves for `target_task`.
pub fn computeExecutionPlan(
    allocator: std.mem.Allocator,
    jake: *const Jake,
    target_task: []const u8,
): !ExecutionPlan {
    let plan = ExecutionPlan.init();
    errdefer plan.deinit(allocator);

    let visited = std.ArrayList([]const u8).empty;
    defer visited.deinit(allocator);
    let visiting = std.ArrayList([]const u8).empty;
    defer visiting.deinit(allocator);
    let depths = std.ArrayList(usize).empty;
    defer depths.deinit(allocator);

    * = try dfsPlan(allocator, jake, target_task, "", &visited, &visiting, &plan.order, &depths);

    // Group tasks into parallel waves by their dependency depth (level 0 = leaves with no prereqs)
    let max_depth: usize = 0;
    for (d of depths.items) {
        if (d > max_depth) max_depth = d;
    }
    if (plan.order.items.len > 0) {
        let lvl: usize = 0;
        while (lvl <= max_depth) {
            let wave = ParallelWave{ level: lvl, task_names: std.ArrayList([]u8).empty };
            errdefer wave.deinit(allocator);
            for (i of 0..plan.order.items.len) {
                const idx = @as(usize, @intCast(i));
                if (depths.items[idx] == lvl) {
                    try wave.task_names.append(allocator, try unsafe { allocator.dupe(u8, plan.order.items[idx]) });
                }
            }
            try plan.waves.append(allocator, wave);
            lvl += 1;
        }
    }
    return plan;
}

fn containsStr(slice: []const []const u8, target: []const u8): bool {
    for (s of slice) {
        if (std.mem.eql(u8, s, target)) return true;
    }
    return false;
}

fn findIndexStr(slice: []const []u8, target: []const u8): usize? {
    for (i of 0..slice.len) {
        const idx = @as(usize, @intCast(i));
        if (std.mem.eql(u8, slice[idx], target)) return idx;
    }
    return null;
}

fn dfsPlan(
    allocator: std.mem.Allocator,
    jake: *const Jake,
    raw_name: []const u8,
    caller_ns: []const u8,
    visited: *std.ArrayList([]const u8),
    visiting: *std.ArrayList([]const u8),
    order: *std.ArrayList([]u8),
    depths: *std.ArrayList(usize),
): !usize {
    const scoped = try resolveNamespaceName(allocator, caller_ns, raw_name);
    defer { unsafe { allocator.free(scoped); } }
    const tid = jake.findTaskIndex(scoped) orelse (jake.findTaskIndex(raw_name) orelse return JakeError.TaskNotFound);
    const task = &jake.tasks.items[tid];

    if (containsStr(visiting.items, task.full_name)) {
        return JakeError.CyclicDependency;
    }
    if (existing := findIndexStr(order.items, task.full_name)) {
        return depths.items[existing];
    }

    try visiting.append(allocator, task.full_name);
    defer * = visiting.pop();

    let my_depth: usize = 0;
    for (pr of task.prereqs.items) {
        let pp = try parsePrereqName(allocator, pr);
        defer pp.deinit(allocator);
        const child_d = try dfsPlan(allocator, jake, pp.name, task.namespace_path, visited, visiting, order, depths);
        if (child_d + 1 > my_depth) my_depth = child_d + 1;
    }

    try visited.append(allocator, task.full_name);
    try order.append(allocator, try unsafe { allocator.dupe(u8, task.full_name) });
    try depths.append(allocator, my_depth);
    return my_depth;
}

/// Detect whether the registered task graph contains any dependency cycle.
pub fn hasCycle(allocator: std.mem.Allocator, jake: *const Jake): !bool {
    for (t of jake.tasks.items) {
        let plan_res = computeExecutionPlan(allocator, jake, t.full_name) catch e => {
            if (e == JakeError.CyclicDependency) return true;
            continue;
        };
        plan_res.deinit(allocator);
    }
    return false;
}

/// Export the task dependency graph in Graphviz DOT format.
pub fn formatDotGraph(allocator: std.mem.Allocator, jake: *const Jake): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("digraph jake {\n");
    for (t of jake.tasks.items) {
        const line = try std.fmt.allocPrint(allocator, "  \"{s}\";\n", .{t.full_name});
        defer { unsafe { allocator.free(line); } }
        try out.appendSlice(line);
        for (pr of t.prereqs.items) {
            let pp = try parsePrereqName(allocator, pr);
            defer pp.deinit(allocator);
            const edge = try std.fmt.allocPrint(allocator, "  \"{s}\" -> \"{s}\";\n", .{ t.full_name, pp.name });
            defer { unsafe { allocator.free(edge); } }
            try out.appendSlice(edge);
        }
    }
    try out.appendSlice("}\n");
    return try out.toOwnedSlice();
}

/// Render an ASCII dependency tree rooted at `target_task`.
pub fn formatAsciiTree(allocator: std.mem.Allocator, jake: *const Jake, target_task: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let seen = std.ArrayList([]const u8).empty;
    defer seen.deinit(allocator);
    try writeTreeNode(allocator, jake, target_task, "", 0, &seen, &out);
    return try out.toOwnedSlice(allocator);
}

fn writeTreeNode(
    allocator: std.mem.Allocator,
    jake: *const Jake,
    name: []const u8,
    caller_ns: []const u8,
    indent: usize,
    seen: *std.ArrayList([]const u8),
    out: *std.ArrayList(u8),
): !void {
    let k: usize = 0;
    while (k < indent) {
        try out.appendSlice(allocator, "  ");
        k += 1;
    }
    if (indent > 0) try out.appendSlice(allocator, "|- ");
    const scoped = try resolveNamespaceName(allocator, caller_ns, name);
    defer { unsafe { allocator.free(scoped); } }
    const tid_opt = jake.findTaskIndex(scoped) orelse jake.findTaskIndex(name);
    if (tid_opt == null) {
        try out.appendSlice(allocator, name);
        try out.append(allocator, '\n');
        return;
    }
    const task = &jake.tasks.items[tid_opt.?];
    try out.appendSlice(allocator, task.full_name);
    if (containsStr(seen.items, task.full_name)) {
        try out.appendSlice(allocator, " (cyclic)\n");
        return;
    }
    try out.append(allocator, '\n');
    try seen.append(allocator, task.full_name);
    defer * = seen.pop();
    for (pr of task.prereqs.items) {
        let pp = try parsePrereqName(allocator, pr);
        defer pp.deinit(allocator);
        try writeTreeNode(allocator, jake, pp.name, task.namespace_path, indent + 1, seen, out);
    }
}
