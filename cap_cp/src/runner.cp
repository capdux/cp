// cap_cp/src/runner.cp
// Monorepo topological script runner (`cap run --filter <expr>` / `cap run --workspaces`)
// and fast local package search over `packages/registry.json` (Strict-RAII, 0 leaks).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { parseManifest } from "./manifest.cp";
import {
    WorkspaceMember,
    discoverWorkspaces,
    selectWorkspacesTopo,
    deinitMembersVec,
} from "./workspace.cp";
import { joinPath2, readFileOwned } from "./fastfs.cp";

pub err RunnerError {
    OutOfMemory,
    InvalidManifest,
    WorkspaceFailed,
    ScriptNotFound,
    IoFailed,
}

pub struct RunPlanItem {
    pub pkg_name: OwnedBytes,
    pub work_dir: OwnedBytes,
    pub script_cmd: OwnedBytes,

    ~init() {
        _.pkg_name.~init();
        _.work_dir.~init();
        _.script_cmd.~init();
    }
}

pub fn deinitRunPlan(plan: *ManagedVec<RunPlanItem>) {
    let i: usize = 0;
    while (i < plan.items.len) : (i += 1) {
        plan.items[i].~init();
    }
    plan.~init();
}

pub struct SearchHit {
    pub pkg_target: OwnedBytes,
    pub description: OwnedBytes,

    ~init() {
        _.pkg_target.~init();
        _.description.~init();
    }
}

pub fn deinitSearchHits(hits: *ManagedVec<SearchHit>) {
    let i: usize = 0;
    while (i < hits.items.len) : (i += 1) {
        hits.items[i].~init();
    }
    hits.~init();
}

fn cloneBytes(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!RunnerError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return RunnerError.OutOfMemory;
    return out;
}

/// Builds a dependency-first topological execution plan for `cap run <script> [--filter <expr>] [--workspaces]`.
pub fn planScriptRun(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    script_name: []const u8,
    filter_expr: []const u8,
    all_workspaces: bool,
): ManagedVec<RunPlanItem>!RunnerError {
    let plan = ManagedVec<RunPlanItem>.init(alloc);

    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return RunnerError.OutOfMemory;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return RunnerError.InvalidManifest;
    const mf = parseManifest(alloc, raw.asSlice()) catch return RunnerError.InvalidManifest;

    // Single-project mode when neither `--workspaces` nor `--filter` is requested
    if (!all_workspaces && filter_expr.len == 0) {
        const cmd = mf.getScript(script_name) ?? return RunnerError.ScriptNotFound;
        let item = RunPlanItem{
            pkg_name: cloneBytes(alloc, mf.name.asSlice())?,
            work_dir: cloneBytes(alloc, project_root)?,
            script_cmd: cloneBytes(alloc, cmd)?,
        };
        plan.push(move item) catch return RunnerError.OutOfMemory;
        return plan;
    }

    let members = discoverWorkspaces(alloc, project_root, &mf.workspaces) catch return RunnerError.WorkspaceFailed;
    defer deinitMembersVec(&members);

    const order = selectWorkspacesTopo(alloc, &members, filter_expr, all_workspaces && filter_expr.len == 0) catch {
        return RunnerError.WorkspaceFailed;
    };

    let i: usize = 0;
    while (i < order.items.len) : (i += 1) {
        const idx = order.items[i];
        const m = &members.items[idx];
        const m_mf_path = joinPath2(alloc, m.abs_path.asSlice(), "cap.json") catch return RunnerError.OutOfMemory;
        const m_raw = readFileOwned(alloc, m_mf_path.asSlice()) catch continue;
        const m_mf = parseManifest(alloc, m_raw.asSlice()) catch continue;
        const cmd_opt = m_mf.getScript(script_name);
        if (cmd_opt == null) continue;

        let item = RunPlanItem{
            pkg_name: cloneBytes(alloc, m.name.asSlice())?,
            work_dir: cloneBytes(alloc, m.abs_path.asSlice())?,
            script_cmd: cloneBytes(alloc, cmd_opt.?)?,
        };
        plan.push(move item) catch return RunnerError.OutOfMemory;
    }

    return plan;
}

fn containsCaseInsensitive(hay: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > hay.len) return false;
    const lim = hay.len - needle.len + 1;
    let i: usize = 0;
    while (i < lim) : (i += 1) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) : (j += 1) {
            const a = std.ascii.toLower(hay[i + j]);
            const b = std.ascii.toLower(needle[j]);
            if (a != b) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

/// Fast local package search over `<registry_json_path>` (matches `cp_target` or `description`).
pub fn searchLocalRegistry(
    alloc: std.mem.Allocator,
    registry_json_path: []const u8,
    query: []const u8,
    max_hits: usize,
): ManagedVec<SearchHit>!RunnerError {
    let hits = ManagedVec<SearchHit>.init(alloc);
    const raw = readFileOwned(alloc, registry_json_path) catch return RunnerError.IoFailed;
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw.asSlice(), .{}) catch {
        return RunnerError.InvalidManifest;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return hits;
    const entries_val = parsed.value.object.get("entries") ?? return hits;
    if (entries_val != .array) return hits;

    for (ev of entries_val.array.items) {
        if (hits.items.len >= max_hits) break;
        if (ev != .object) continue;
        const obj = ev.object;
        let target: []const u8 = "";
        let desc: []const u8 = "";
        if (v := obj.get("cp_target")) {
            if (v == .string) target = v.string;
        }
        if (v := obj.get("description")) {
            if (v == .string) desc = v.string;
        }
        if (target.len == 0) continue;
        if (containsCaseInsensitive(target, query) || containsCaseInsensitive(desc, query)) {
            let h = SearchHit{
                pkg_target: cloneBytes(alloc, target)?,
                description: cloneBytes(alloc, desc)?,
            };
            hits.push(move h) catch return RunnerError.OutOfMemory;
        }
    }
    return hits;
}
