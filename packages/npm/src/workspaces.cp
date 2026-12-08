// Workspaces globbing, discovery, filtering, topological ordering, and cycle detection.
// Ported from npm@12.2.3 (lib/utils/get-workspaces.js, lib/utils/update-workspaces.js, @npmcli/map-workspaces).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    PackageManifest,
    trimAscii,
} from "./types.cp";

pub const MAX_WORKSPACES: usize = 32;
pub const MAX_WS_DEPS: usize = 16;

pub struct WorkspaceInfo {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub rel_path: PathStr = PathStr{},
    pub abs_path: PathStr = PathStr{},
    pub is_private: bool = false,
    pub deps: [MAX_WS_DEPS]MedStr = std.mem.zeroes([MAX_WS_DEPS]MedStr),
    pub dep_count: usize = 0,

    pub static fn init(name: []const u8, ver: []const u8, rel_path: []const u8): WorkspaceInfo {
        let w = WorkspaceInfo{};
        w.name.set(name);
        w.version.set(ver);
        w.rel_path.set(rel_path);
        return w;
    }

    pub fn addDep(*_, dep_name: []const u8): bool {
        if (_.dep_count >= MAX_WS_DEPS) return false;
        _.deps[_.dep_count] = MedStr.from(dep_name);
        _.dep_count += 1;
        return true;
    }
}

pub struct WorkspaceSet {
    pub items: [MAX_WORKSPACES]WorkspaceInfo = std.mem.zeroes([MAX_WORKSPACES]WorkspaceInfo),
    pub count: usize = 0,

    pub fn add(*_, ws: WorkspaceInfo): bool {
        if (_.count >= MAX_WORKSPACES) return false;
        _.items[_.count] = ws;
        _.count += 1;
        return true;
    }

    pub fn findByName(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.items[i].name.eql(name)) return i;
            i += 1;
        }
        return null;
    }

    pub fn findByPath(rel_path: []const u8): usize? {
        const norm = trimLeadingDotSlash(rel_path);
        let i: usize = 0;
        while (i < _.count) {
            if (std.mem.eql(u8, trimLeadingDotSlash(_.items[i].rel_path.slice()), norm)) return i;
            i += 1;
        }
        return null;
    }
}

fn trimLeadingDotSlash(p: []const u8): []const u8 {
    let s = trimAscii(p);
    while (std.mem.startsWith(u8, s, "./")) {
        s = s[2..];
    }
    while (s.len > 1 and s[s.len - 1] == '/') {
        s = s[0 .. s.len - 1];
    }
    return s;
}

/// Matches a workspace path against a glob pattern supporting `*`, `**`, and `?`.
pub fn matchWorkspaceGlob(pattern: []const u8, path: []const u8): bool {
    const p = trimLeadingDotSlash(pattern);
    const t = trimLeadingDotSlash(path);
    return globMatchImpl(p, t);
}

fn globMatchImpl(pat: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    while (pi < pat.len) {
        if (pi + 1 < pat.len and pat[pi] == '*' and pat[pi + 1] == '*') {
            pi += 2;
            if (pi < pat.len and pat[pi] == '/') pi += 1;
            if (pi == pat.len) return true;
            let k = ti;
            while (k <= text.len) {
                if (globMatchImpl(pat[pi..], text[k..])) return true;
                k += 1;
            }
            return false;
        }
        if (pat[pi] == '*') {
            pi += 1;
            let k = ti;
            while (k <= text.len) {
                if (globMatchImpl(pat[pi..], text[k..])) return true;
                if (k < text.len and text[k] == '/') break;
                k += 1;
            }
            return false;
        }
        if (ti >= text.len) return false;
        if (pat[pi] == '?' and text[ti] != '/') {
            pi += 1;
            ti += 1;
            continue;
        }
        if (pat[pi] == text[ti]) {
            pi += 1;
            ti += 1;
            continue;
        }
        return false;
    }
    return ti == text.len;
}

/// Evaluates whether a candidate relative path matches a list of workspace patterns (including `!` negations).
pub fn matchesWorkspacePatterns(patterns: []const MedStr, rel_path: []const u8): bool {
    let matched = false;
    let i: usize = 0;
    while (i < patterns.len) {
        const raw = trimAscii(patterns[i].slice());
        if (raw.len == 0) {
            i += 1;
            continue;
        }
        if (raw[0] == '!') {
            if (matchWorkspaceGlob(raw[1..], rel_path)) {
                matched = false;
            }
        } else {
            if (matchWorkspaceGlob(raw, rel_path)) {
                matched = true;
            }
        }
        i += 1;
    }
    return matched;
}

/// Filters a `WorkspaceSet` by `--workspace=<filter>` arguments (matching name, path, or parent dir).
pub fn filterWorkspaces(all: WorkspaceSet, filters: []const []const u8): WorkspaceSet {
    if (filters.len == 0) return all;
    let out = WorkspaceSet{};
    let i: usize = 0;
    while (i < all.count) {
        const ws = all.items[i];
        const norm_ws_path = trimLeadingDotSlash(ws.rel_path.slice());
        let hit = false;
        let f: usize = 0;
        while (f < filters.len) {
            const flt = trimLeadingDotSlash(filters[f]);
            if (ws.name.eql(filters[f]) or std.mem.eql(u8, norm_ws_path, flt)) {
                hit = true;
                break;
            }
            // Also match if filter is a parent directory prefix (e.g. "packages")
            if (std.mem.startsWith(u8, norm_ws_path, flt) and
                norm_ws_path.len > flt.len and norm_ws_path[flt.len] == '/')
            {
                hit = true;
                break;
            }
            f += 1;
        }
        if (hit) {
            * = out.add(ws);
        }
        i += 1;
    }
    return out;
}

pub struct TopoSortResult {
    pub order: [MAX_WORKSPACES]usize = std.mem.zeroes([MAX_WORKSPACES]usize),
    pub count: usize = 0,
    pub has_cycle: bool = false,
}

/// Topologically sorts workspaces so internal workspace dependencies come before their dependents (Kahn's algorithm).
pub fn topologicalSortWorkspaces(set: WorkspaceSet): TopoSortResult {
    let res = TopoSortResult{};
    const n = set.count;
    if (n == 0) return res;

    let in_degree: [MAX_WORKSPACES]usize = std.mem.zeroes([MAX_WORKSPACES]usize);
    let visited: [MAX_WORKSPACES]bool = std.mem.zeroes([MAX_WORKSPACES]bool);

    // Build in-degree: if workspace i depends on workspace dep_idx, then dep_idx must precede i
    let i: usize = 0;
    while (i < n) {
        let d: usize = 0;
        while (d < set.items[i].dep_count) {
            if (dep_idx := set.findByName(set.items[i].deps[d].slice())) {
                if (dep_idx != i) {
                    in_degree[i] += 1;
                }
            }
            d += 1;
        }
        i += 1;
    }

    let step: usize = 0;
    while (step < n) {
        let picked: usize? = null;
        let k: usize = 0;
        while (k < n) {
            if (!visited[k] and in_degree[k] == 0) {
                picked = k;
                break;
            }
            k += 1;
        }
        const u = picked orelse {
            res.has_cycle = true;
            return res;
        };
        visited[u] = true;
        res.order[res.count] = u;
        res.count += 1;

        // Decrement in-degree of any workspace that depends on u
        let m: usize = 0;
        while (m < n) {
            if (!visited[m]) {
                let d: usize = 0;
                while (d < set.items[m].dep_count) {
                    if (set.items[m].deps[d].eql(set.items[u].name.slice())) {
                        if (in_degree[m] > 0) in_degree[m] -= 1;
                    }
                    d += 1;
                }
            }
            m += 1;
        }
        step += 1;
    }

    return res;
}

/// Formats a human-readable summary of discovered workspaces.
pub fn formatWorkspaceSummary(set: WorkspaceSet, out: *HugeStr) {
    out.clear();
    if (set.count == 0) {
        out.set("No workspaces configured.");
        return;
    }
    let i: usize = 0;
    while (i < set.count) {
        if (i > 0) out.appendByte('\n');
        out.append(set.items[i].name.slice());
        out.appendByte('@');
        out.append(set.items[i].version.slice());
        out.append(" (");
        out.append(set.items[i].rel_path.slice());
        out.appendByte(')');
        i += 1;
    }
}
