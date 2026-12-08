// Workspace-aware multi-package execution planner, link resolver, and banner/summary formatter.
// Ported from npm@12.2.3 (lib/base-cmd.js execWorkspaces, lib/utils/update-workspaces.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    CommandResult,
} from "./types.cp";
import {
    WorkspaceInfo,
    WorkspaceSet,
    MAX_WORKSPACES,
    filterWorkspaces,
    topologicalSortWorkspaces,
} from "./workspaces.cp";
import { ArboristTree } from "./arborist.cp";
import { joinPosixPath } from "./utils.cp";

pub struct WorkspaceExecTarget {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub rel_path: PathStr = PathStr{},
    pub abs_path: PathStr = PathStr{},
    pub is_root: bool = false,
}

pub struct WorkspaceRunPlan {
    pub targets: [MAX_WORKSPACES + 1]WorkspaceExecTarget = std.mem.zeroes([MAX_WORKSPACES + 1]WorkspaceExecTarget),
    pub count: usize = 0,
    pub has_cycle: bool = false,
    pub skipped_count: usize = 0,

    pub fn addTarget(*_, t: WorkspaceExecTarget): bool {
        if (_.count >= MAX_WORKSPACES + 1) return false;
        _.targets[_.count] = t;
        _.count += 1;
        return true;
    }
}

/// Plans the exact ordered list of workspace targets for a workspace-aware command (`--workspaces`, `--workspace=...`, `--include-workspace-root`).
pub fn planWorkspaceCommand(
    root_name: []const u8,
    root_version: []const u8,
    root_prefix: []const u8,
    all_workspaces: WorkspaceSet,
    filters: []const []const u8,
    include_root: bool,
    topological: bool,
): WorkspaceRunPlan {
    let plan = WorkspaceRunPlan{};

    if (include_root) {
        let rt = WorkspaceExecTarget{};
        rt.name.set(root_name);
        rt.version.set(root_version);
        rt.rel_path.set(".");
        rt.abs_path.set(root_prefix);
        rt.is_root = true;
        * = plan.addTarget(rt);
    }

    const filtered = filterWorkspaces(all_workspaces, filters);
    plan.skipped_count = if (all_workspaces.count >= filtered.count) all_workspaces.count - filtered.count else 0;

    if (topological and filtered.count > 0) {
        const topo = topologicalSortWorkspaces(filtered);
        if (topo.has_cycle) {
            plan.has_cycle = true;
        } else {
            let i: usize = 0;
            while (i < topo.count) {
                const ws = filtered.items[topo.order[i]];
                * = plan.addTarget(workspaceToTarget(ws, root_prefix));
                i += 1;
            }
            return plan;
        }
    }

    let i: usize = 0;
    while (i < filtered.count) {
        * = plan.addTarget(workspaceToTarget(filtered.items[i], root_prefix));
        i += 1;
    }
    return plan;
}

fn workspaceToTarget(ws: WorkspaceInfo, root_prefix: []const u8): WorkspaceExecTarget {
    let t = WorkspaceExecTarget{};
    t.name = ws.name;
    t.version = ws.version;
    t.rel_path = ws.rel_path;
    if (!ws.abs_path.isEmpty()) {
        t.abs_path = ws.abs_path;
    } else {
        joinPosixPath(root_prefix, ws.rel_path.slice(), &t.abs_path);
    }
    t.is_root = false;
    return t;
}

/// Registers workspace symlink nodes into an `ArboristTree` (mirrors Arborist workspace linking).
pub fn linkWorkspacesIntoTree(tree: *ArboristTree, set: WorkspaceSet): usize {
    let linked: usize = 0;
    let i: usize = 0;
    while (i < set.count) {
        const ws = set.items[i];
        if (tree.findNodeByName(ws.name.slice()) == null) {
            if (nid := tree.addChildPackage(0, ws.name.slice(), ws.version.slice(), .workspace, "", "")) {
                tree.nodes[nid].is_link = true;
                tree.nodes[nid].is_workspace = true;
                tree.nodes[nid].is_private = ws.is_private;
                tree.nodes[nid].target_location = ws.rel_path;
                * = tree.addEdge(0, ws.name.slice(), "workspace:*", .workspace);
                linked += 1;
            }
        }
        i += 1;
    }
    tree.resolveAllEdges();
    return linked;
}

/// Formats a workspace execution header banner (e.g. `> @acme/core@1.2.0 build (packages/core)`).
pub fn formatWorkspaceBanner(target: WorkspaceExecTarget, cmd_name: []const u8, out: *LongStr) {
    out.clear();
    out.append("> ");
    out.append(target.name.slice());
    if (!target.version.isEmpty()) {
        out.appendByte('@');
        out.append(target.version.slice());
    }
    if (cmd_name.len > 0) {
        out.appendByte(' ');
        out.append(cmd_name);
    }
    if (!target.rel_path.isEmpty() and !target.is_root) {
        out.append(" (");
        out.append(target.rel_path.slice());
        out.appendByte(')');
    }
}

pub struct WorkspaceBatchSummary {
    pub total_run: usize = 0,
    pub succeeded: usize = 0,
    pub failed: usize = 0,
    pub first_exit_code: i32 = 0,
}

/// Aggregates a slice of per-workspace `CommandResult` values into a batch summary.
pub fn summarizeWorkspaceResults(results: []const CommandResult): WorkspaceBatchSummary {
    let sum = WorkspaceBatchSummary{};
    sum.total_run = results.len;
    let i: usize = 0;
    while (i < results.len) {
        if (results[i].ok) {
            sum.succeeded += 1;
        } else {
            sum.failed += 1;
            if (sum.first_exit_code == 0) sum.first_exit_code = results[i].exit_code;
        }
        i += 1;
    }
    return sum;
}

/// Formats a human-readable workspace batch execution report.
pub fn formatWorkspaceBatchSummary(sum: WorkspaceBatchSummary, out: *LongStr) {
    out.clear();
    out.append("Workspaces completed: ");
    out.appendU64(sum.succeeded);
    out.appendByte('/');
    out.appendU64(sum.total_run);
    out.append(" succeeded");
    if (sum.failed > 0) {
        out.append(", ");
        out.appendU64(sum.failed);
        out.append(" failed");
    }
}
