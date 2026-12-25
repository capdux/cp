// cap_cp/src/workspace.cp
// Monorepo workspace discovery (with `!` negative exclusions), `workspace:` & `catalog:` / `catalog:<name>`
// resolution, and `--filter` / `--workspaces` topological selection (inspired by Bun's workspace & CatalogMap).
// 100% Strict-RAII (zero raw manual heap).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists } from "cap:fs";
import { CapManifest, WorkspaceConfig, parseManifest, deinitBytesVec } from "./manifest.cp";
import { joinPath2, listSubdirs, readFileOwned } from "./fastfs.cp";

pub err WorkspaceError {
    OutOfMemory,
    IoFailed,
    CatalogNotFound,
    WorkspacePkgNotFound,
    CyclicWorkspaceDependency,
}

pub struct WorkspaceMember {
    pub name: OwnedBytes,
    pub version: OwnedBytes,
    pub rel_path: OwnedBytes,
    pub abs_path: OwnedBytes,
    pub workspace_deps: ManagedVec<OwnedBytes>,

    ~init() {
        _.name.~init();
        _.version.~init();
        _.rel_path.~init();
        _.abs_path.~init();
        deinitBytesVec(&_.workspace_deps);
    }
}

pub fn deinitMembersVec(vec: *ManagedVec<WorkspaceMember>) {
    let i: usize = 0;
    while (i < vec.items.len) : (i += 1) {
        vec.items[i].~init();
    }
    vec.~init();
}

/// Simple wildcard glob matcher supporting `*` (any chars except `/`) and `**` (any chars including `/`).
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    return globMatchRec(pattern, 0, text, 0);
}

fn globMatchRec(pat: []const u8, pi: usize, txt: []const u8, ti: usize): bool {
    let p = pi;
    let t = ti;
    while (p < pat.len) {
        if (pat[p] == '*') {
            if (p + 1 < pat.len && pat[p + 1] == '*') {
                // `**` matches anything including `/`
                let next_p = p + 2;
                if (next_p < pat.len && pat[next_p] == '/') next_p += 1;
                let k = t;
                while (k <= txt.len) : (k += 1) {
                    if (globMatchRec(pat, next_p, txt, k)) return true;
                }
                return false;
            }
            // Single `*` matches anything except `/`
            let k = t;
            while (k <= txt.len) : (k += 1) {
                if (globMatchRec(pat, p + 1, txt, k)) return true;
                if (k < txt.len && txt[k] == '/') break;
            }
            return false;
        }
        if (t >= txt.len) return false;
        if (pat[p] != txt[t]) return false;
        p += 1;
        t += 1;
    }
    return t == txt.len;
}

/// Checks whether a candidate relative path is matched by positive workspace patterns and NOT excluded by `!pattern`.
pub fn matchesWorkspacePatterns(ws_cfg: &WorkspaceConfig, rel_path: []const u8): bool {
    let matched = false;
    let i: usize = 0;
    while (i < ws_cfg.patterns.items.len) : (i += 1) {
        const pat = ws_cfg.patterns.items[i].asSlice();
        if (pat.len == 0) continue;
        if (pat[0] == '!') {
            if (globMatch(pat[1..], rel_path)) {
                matched = false;
            }
        } else {
            if (globMatch(pat, rel_path)) {
                matched = true;
            }
        }
    }
    return matched;
}

fn cloneStr(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!WorkspaceError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return WorkspaceError.OutOfMemory;
    return out;
}

fn collectCandidateDirs(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    rel_prefix: []const u8,
    depth: usize,
    out_rel: *ManagedVec<OwnedBytes>,
): void!WorkspaceError {
    if (depth > 4) return;
    const scan_dir = if (rel_prefix.len == 0)
        cloneStr(alloc, root_dir)?
    else
        joinPath2(alloc, root_dir, rel_prefix) catch return WorkspaceError.IoFailed;

    let subs = listSubdirs(alloc, scan_dir.asSlice()) catch return WorkspaceError.IoFailed;
    defer deinitBytesVec(&subs);
    let i: usize = 0;
    while (i < subs.items.len) : (i += 1) {
        const sub_name = subs.items[i].asSlice();
        if (sub_name.len == 0 || sub_name[0] == '.') continue;
        if (std.mem.eql(u8, sub_name, "cap_modules") || std.mem.eql(u8, sub_name, "node_modules")) continue;

        const child_rel = if (rel_prefix.len == 0)
            cloneStr(alloc, sub_name)?
        else
            joinPath2(alloc, rel_prefix, sub_name) catch return WorkspaceError.OutOfMemory;

        const child_abs = joinPath2(alloc, root_dir, child_rel.asSlice()) catch return WorkspaceError.OutOfMemory;
        const mf_path = joinPath2(alloc, child_abs.asSlice(), "cap.json") catch return WorkspaceError.OutOfMemory;
        if (exists(mf_path.asSlice())) {
            const rel_copy = cloneStr(alloc, child_rel.asSlice())?;
            out_rel.push(move rel_copy) catch return WorkspaceError.OutOfMemory;
        }
        collectCandidateDirs(alloc, root_dir, child_rel.asSlice(), depth + 1, out_rel)?;
    }
}

/// Discovers all workspace member packages under `root_dir`, applying both positive globs and `!` exclusions.
pub fn discoverWorkspaces(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    ws_cfg: &WorkspaceConfig,
): ManagedVec<WorkspaceMember>!WorkspaceError {
    let members = ManagedVec<WorkspaceMember>.init(alloc);
    if (ws_cfg.isEmpty()) return members;

    let candidates = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&candidates);
    collectCandidateDirs(alloc, root_dir, "", 0, &candidates)?;

    let i: usize = 0;
    while (i < candidates.items.len) : (i += 1) {
        const rel = candidates.items[i].asSlice();
        if (!matchesWorkspacePatterns(ws_cfg, rel)) continue;

        const abs_dir = joinPath2(alloc, root_dir, rel) catch return WorkspaceError.OutOfMemory;
        const mf_path = joinPath2(alloc, abs_dir.asSlice(), "cap.json") catch return WorkspaceError.OutOfMemory;
        const raw = readFileOwned(alloc, mf_path.asSlice()) catch continue;
        const mf = parseManifest(alloc, raw.asSlice()) catch continue;
        if (mf.name.asSlice().len == 0) continue;

        let ws_deps = ManagedVec<OwnedBytes>.init(alloc);
        let d: usize = 0;
        while (d < mf.deps.items.len) : (d += 1) {
            const dep = &mf.deps.items[d];
            if (std.mem.startsWith(u8, dep.val.asSlice(), "workspace:")) {
                const dn = cloneStr(alloc, dep.key.asSlice())?;
                ws_deps.push(move dn) catch return WorkspaceError.OutOfMemory;
            }
        }

        let new_member = WorkspaceMember{
            name: cloneStr(alloc, mf.name.asSlice())?,
            version: cloneStr(alloc, mf.version.asSlice())?,
            rel_path: cloneStr(alloc, rel)?,
            abs_path: move abs_dir,
            workspace_deps: move ws_deps,
        };
        members.push(move new_member) catch return WorkspaceError.OutOfMemory;
    }
    return members;
}

/// Resolves `catalog:` (default catalog) or `catalog:<name>` (named catalog) into a concrete Semver range.
pub fn resolveCatalogSpec(
    alloc: std.mem.Allocator,
    spec: []const u8,
    pkg_name: []const u8,
    ws_cfg: &WorkspaceConfig,
): OwnedBytes!WorkspaceError {
    if (!std.mem.startsWith(u8, spec, "catalog:")) {
        return cloneStr(alloc, spec);
    }
    const cat_name = spec["catalog:".len..];
    const resolved_opt = ws_cfg.lookupCatalog(cat_name, pkg_name);
    if (resolved_opt == null) return WorkspaceError.CatalogNotFound;
    return cloneStr(alloc, resolved_opt.?);
}

/// Resolves `workspace:*`, `workspace:^`, `workspace:~`, or `workspace:<ver>` to the concrete member version.
pub fn resolveWorkspaceVersion(
    alloc: std.mem.Allocator,
    spec: []const u8,
    pkg_name: []const u8,
    members: &ManagedVec<WorkspaceMember>,
): OwnedBytes!WorkspaceError {
    let i: usize = 0;
    while (i < members.items.len) : (i += 1) {
        const m = &members.items[i];
        if (std.mem.eql(u8, m.name.asSlice(), pkg_name)) {
            const suffix = if (std.mem.startsWith(u8, spec, "workspace:")) spec["workspace:".len..] else "*";
            if (std.mem.eql(u8, suffix, "^")) {
                let out = OwnedBytes.init(alloc);
                out.appendByte('^') catch return WorkspaceError.OutOfMemory;
                out.appendSlice(m.version.asSlice()) catch return WorkspaceError.OutOfMemory;
                return out;
            }
            if (std.mem.eql(u8, suffix, "~")) {
                let out = OwnedBytes.init(alloc);
                out.appendByte('~') catch return WorkspaceError.OutOfMemory;
                out.appendSlice(m.version.asSlice()) catch return WorkspaceError.OutOfMemory;
                return out;
            }
            return cloneStr(alloc, m.version.asSlice());
        }
    }
    return WorkspaceError.WorkspacePkgNotFound;
}

fn findMemberIdx(members: &ManagedVec<WorkspaceMember>, name: []const u8): usize? {
    let i: usize = 0;
    while (i < members.items.len) : (i += 1) {
        const m = &members.items[i];
        if (std.mem.eql(u8, m.name.asSlice(), name)) return i;
    }
    return null;
}

/// Selects workspace member indices matching `--filter <expr>` (supports exact name, glob `@app/*`,
/// `./path` prefix, `pkg...` with transitive dependencies, or all when `all_workspaces == true`),
/// returned in topological dependency-first execution order.
pub fn selectWorkspacesTopo(
    alloc: std.mem.Allocator,
    members: &ManagedVec<WorkspaceMember>,
    filter_expr: []const u8,
    all_workspaces: bool,
): ManagedVec<usize>!WorkspaceError {
    const n = members.items.len;
    let selected = ManagedVec<bool>.init(alloc);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        selected.push(false) catch return WorkspaceError.OutOfMemory;
    }

    let include_deps = false;
    let core_expr = filter_expr;
    if (core_expr.len > 3 && std.mem.endsWith(u8, core_expr, "...")) {
        include_deps = true;
        core_expr = core_expr[0 .. core_expr.len - 3];
    }

    i = 0;
    while (i < n) : (i += 1) {
        const m = &members.items[i];
        if (all_workspaces || core_expr.len == 0) {
            selected.items[i] = true;
        } else if (std.mem.startsWith(u8, core_expr, "./")) {
            if (globMatch(core_expr[2..], m.rel_path.asSlice())) {
                selected.items[i] = true;
            }
        } else if (globMatch(core_expr, m.name.asSlice())) {
            selected.items[i] = true;
        }
    }

    // Expand transitive workspace dependencies if `pkg...` was requested
    if (include_deps) {
        let changed = true;
        while (changed) {
            changed = false;
            i = 0;
            while (i < n) : (i += 1) {
                if (!selected.items[i]) continue;
                const m = &members.items[i];
                let d: usize = 0;
                while (d < m.workspace_deps.items.len) : (d += 1) {
                    const dep_name = m.workspace_deps.items[d].asSlice();
                    const dep_idx = findMemberIdx(members, dep_name);
                    if (dep_idx != null) {
                        if (!selected.items[dep_idx.?]) {
                            selected.items[dep_idx.?] = true;
                            changed = true;
                        }
                    }
                }
            }
        }
    }

    // Topological sort (dependencies first) over selected nodes
    let state = ManagedVec<u8>.init(alloc); // 0=unvisited, 1=visiting, 2=done
    i = 0;
    while (i < n) : (i += 1) {
        state.push(0) catch return WorkspaceError.OutOfMemory;
    }

    let order = ManagedVec<usize>.init(alloc);
    i = 0;
    while (i < n) : (i += 1) {
        if (!selected.items[i]) continue;
        if (state.items[i] == 0) {
            topoVisit(members, &selected, &state, i, &order)?;
        }
    }
    return order;
}

fn topoVisit(
    members: &ManagedVec<WorkspaceMember>,
    selected: &ManagedVec<bool>,
    state: *ManagedVec<u8>,
    idx: usize,
    order: *ManagedVec<usize>,
): void!WorkspaceError {
    state.items[idx] = 1;
    const m = &members.items[idx];
    let d: usize = 0;
    while (d < m.workspace_deps.items.len) : (d += 1) {
        const dep_name = m.workspace_deps.items[d].asSlice();
        const dep_idx_opt = findMemberIdx(members, dep_name);
        if (dep_idx_opt == null) continue;
        const dep_idx = dep_idx_opt.?;
        if (!selected.items[dep_idx]) continue;
        const dst = state.items[dep_idx];
        if (dst == 1) return WorkspaceError.CyclicWorkspaceDependency;
        if (dst == 0) {
            topoVisit(members, selected, state, dep_idx, order)?;
        }
    }
    state.items[idx] = 2;
    order.push(idx) catch return WorkspaceError.OutOfMemory;
}
