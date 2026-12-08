// Dependency tree (Arborist), Node/Edge graph, Lockfile v1-v3 model, hoisting, peer deps, diffing, and explain-dep.
// Ported from npm@12.2.3 (@npmcli/arborist, lib/arborist-cmd.js, lib/utils/explain-dep.js, lib/utils/validate-lockfile.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    DepType,
    DEFAULT_LOCKFILE_VERSION,
    PackageManifest,
    depTypeName,
} from "./types.cp";
import { parseSemVer, compareSemVer, satisfies } from "./semver_util.cp";
import { isValidSri } from "./registry.cp";

pub const MAX_TREE_NODES: usize = 64;
pub const MAX_TREE_EDGES: usize = 128;
pub const MAX_DIFF_ENTRIES: usize = 64;
pub const MAX_LOCKFILE_ENTRIES: usize = 64;

pub enum InstallStrategy {
    hoisted,
    nested,
    shallow,
    linked,
}

pub fn parseInstallStrategy(s: []const u8): InstallStrategy {
    if (std.mem.eql(u8, s, "nested")) return .nested;
    if (std.mem.eql(u8, s, "shallow")) return .shallow;
    if (std.mem.eql(u8, s, "linked")) return .linked;
    return .hoisted;
}

pub fn installStrategyName(st: InstallStrategy): []const u8 {
    return switch (st) {
        .hoisted => "hoisted",
        .nested => "nested",
        .shallow => "shallow",
        .linked => "linked",
    };
}

pub enum EdgeValidity {
    valid,
    missing,
    invalid_version,
    peer_conflict,
    extraneous,
}

pub fn edgeValidityName(v: EdgeValidity): []const u8 {
    return switch (v) {
        .valid => "valid",
        .missing => "missing",
        .invalid_version => "invalid",
        .peer_conflict => "peer-conflict",
        .extraneous => "extraneous",
    };
}

pub enum DiffAction {
    add,
    remove,
    change,
    unchanged,
}

pub fn diffActionName(a: DiffAction): []const u8 {
    return switch (a) {
        .add => "ADD",
        .remove => "REMOVE",
        .change => "CHANGE",
        .unchanged => "UNCHANGED",
    };
}

pub struct ArboristNode {
    pub id: usize = 0,
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub location: PathStr = PathStr{},
    pub resolved: LongStr = LongStr{},
    pub integrity: MedStr = MedStr{},
    pub license: SmallStr = SmallStr{},
    pub parent_id: i32 = -1,
    pub depth: u32 = 0,
    pub is_root: bool = false,
    pub is_link: bool = false,
    pub is_workspace: bool = false,
    pub is_dev: bool = false,
    pub is_optional: bool = false,
    pub is_peer: bool = false,
    pub is_bundled: bool = false,
    pub is_extraneous: bool = false,
    pub is_overridden: bool = false,
    pub is_private: bool = false,
    pub has_install_script: bool = false,
    pub has_shrinkwrap: bool = false,
    pub funding_url: LongStr = LongStr{},
    pub deprecated: LongStr = LongStr{},
    pub target_location: PathStr = PathStr{},

    pub fn pkgid(out: *LongStr) {
        out.clear();
        out.append(_.name.slice());
        if (!_.version.isEmpty()) {
            out.appendByte('@');
            out.append(_.version.slice());
        }
    }

    pub fn isProd(): bool {
        return !_.is_dev and !_.is_optional and !_.is_peer and !_.is_extraneous;
    }
}

pub struct ArboristEdge {
    pub source_id: usize = 0,
    pub target_id: i32 = -1,
    pub name: MedStr = MedStr{},
    pub spec: SmallStr = SmallStr{},
    pub dep_type: DepType = .prod,
    pub validity: EdgeValidity = .missing,
    pub overridden: bool = false,
}

pub struct TreeDiffEntry {
    pub action: DiffAction = .unchanged,
    pub name: MedStr = MedStr{},
    pub location: PathStr = PathStr{},
    pub old_version: SmallStr = SmallStr{},
    pub new_version: SmallStr = SmallStr{},
    pub is_dev: bool = false,
    pub is_optional: bool = false,
}

pub struct ReifyDiff {
    pub entries: [MAX_DIFF_ENTRIES]TreeDiffEntry = std.mem.zeroes([MAX_DIFF_ENTRIES]TreeDiffEntry),
    pub count: usize = 0,
    pub added: usize = 0,
    pub removed: usize = 0,
    pub changed: usize = 0,

    pub fn record(*_, entry: TreeDiffEntry): bool {
        if (_.count >= MAX_DIFF_ENTRIES) return false;
        _.entries[_.count] = entry;
        _.count += 1;
        switch (entry.action) {
            .add => _.added += 1,
            .remove => _.removed += 1,
            .change => _.changed += 1,
            .unchanged => {},
        }
        return true;
    }

    pub fn hasChanges(): bool {
        return _.added > 0 or _.removed > 0 or _.changed > 0;
    }
}

pub struct TreeStats {
    pub total_nodes: usize = 0,
    pub prod_nodes: usize = 0,
    pub dev_nodes: usize = 0,
    pub optional_nodes: usize = 0,
    pub peer_nodes: usize = 0,
    pub workspace_nodes: usize = 0,
    pub extraneous_nodes: usize = 0,
    pub link_nodes: usize = 0,
    pub max_depth: u32 = 0,
    pub missing_edges: usize = 0,
    pub invalid_edges: usize = 0,
    pub peer_conflicts: usize = 0,
}

pub struct ArboristTree {
    pub nodes: [MAX_TREE_NODES]ArboristNode = std.mem.zeroes([MAX_TREE_NODES]ArboristNode),
    pub node_count: usize = 0,
    pub edges: [MAX_TREE_EDGES]ArboristEdge = std.mem.zeroes([MAX_TREE_EDGES]ArboristEdge),
    pub edge_count: usize = 0,
    pub lockfile_version: u8 = DEFAULT_LOCKFILE_VERSION,
    pub strategy: InstallStrategy = .hoisted,

    pub static fn init(root_name: []const u8, root_version: []const u8): ArboristTree {
        let tree = ArboristTree{};
        let root = ArboristNode{};
        root.id = 0;
        root.name.set(root_name);
        root.version.set(root_version);
        root.location.set("");
        root.parent_id = -1;
        root.depth = 0;
        root.is_root = true;
        tree.nodes[0] = root;
        tree.node_count = 1;
        return tree;
    }

    pub fn addNode(*_, node: ArboristNode): usize? {
        if (_.node_count >= MAX_TREE_NODES) return null;
        const id = _.node_count;
        _.nodes[id] = node;
        _.nodes[id].id = id;
        _.node_count += 1;
        return id;
    }

    pub fn addChildPackage(
        *_,
        parent_id: usize,
        name: []const u8,
        version: []const u8,
        dep_type: DepType,
        resolved: []const u8,
        integrity: []const u8,
    ): usize? {
        if (parent_id >= _.node_count) return null;
        let n = ArboristNode{};
        n.name.set(name);
        n.version.set(version);
        n.parent_id = @intCast(parent_id);
        n.depth = _.nodes[parent_id].depth + 1;
        n.resolved.set(resolved);
        n.integrity.set(integrity);
        n.is_dev = (dep_type == .dev);
        n.is_optional = (dep_type == .optional);
        n.is_peer = (dep_type == .peer or dep_type == .peer_optional);
        n.is_bundled = (dep_type == .bundled);
        n.is_workspace = (dep_type == .workspace);

        // Compute hoisted or nested node_modules location
        if (_.strategy == .hoisted and _.findByLocationSimple(name) == null) {
            n.location.set("node_modules/");
            n.location.append(name);
        } else if (_.nodes[parent_id].location.isEmpty()) {
            n.location.set("node_modules/");
            n.location.append(name);
        } else {
            n.location.set(_.nodes[parent_id].location.slice());
            n.location.append("/node_modules/");
            n.location.append(name);
        }

        return _.addNode(n);
    }

    fn findByLocationSimple(pkg_name: []const u8): usize? {
        let loc = PathStr.from("node_modules/");
        loc.append(pkg_name);
        let i: usize = 0;
        while (i < _.node_count) {
            if (_.nodes[i].location.eql(loc.slice())) return i;
            i += 1;
        }
        return null;
    }

    pub fn findNodeByLocation(location: []const u8): usize? {
        let i: usize = 0;
        while (i < _.node_count) {
            if (_.nodes[i].location.eql(location)) return i;
            i += 1;
        }
        return null;
    }

    pub fn findNodeByName(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.node_count) {
            if (_.nodes[i].name.eql(name)) return i;
            i += 1;
        }
        return null;
    }

    pub fn addEdge(*_, source_id: usize, dep_name: []const u8, spec: []const u8, dep_type: DepType): bool {
        if (_.edge_count >= MAX_TREE_EDGES) return false;
        let e = ArboristEdge{};
        e.source_id = source_id;
        e.name.set(dep_name);
        e.spec.set(spec);
        e.dep_type = dep_type;
        e.target_id = -1;
        e.validity = .missing;
        _.edges[_.edge_count] = e;
        _.edge_count += 1;
        return true;
    }

    /// Resolves all edges by walking ancestor scopes (Node.js resolution algorithm) and checking semver validity.
    pub fn resolveAllEdges(*_) {
        let i: usize = 0;
        while (i < _.edge_count) {
            const target = _.resolveTargetForEdge(_.edges[i].source_id, _.edges[i].name.slice());
            if (tid := target) {
                _.edges[i].target_id = @intCast(tid);
                const ver = _.nodes[tid].version.slice();
                const spec = _.edges[i].spec.slice();
                if (spec.len == 0 or std.mem.eql(u8, spec, "*") or std.mem.eql(u8, spec, "latest") or
                    std.mem.startsWith(u8, spec, "file:") or std.mem.startsWith(u8, spec, "workspace:") or
                    satisfies(ver, spec))
                {
                    _.edges[i].validity = .valid;
                } else if (_.edges[i].dep_type == .peer or _.edges[i].dep_type == .peer_optional) {
                    _.edges[i].validity = .peer_conflict;
                } else {
                    _.edges[i].validity = .invalid_version;
                }
            } else {
                _.edges[i].target_id = -1;
                _.edges[i].validity = if (_.edges[i].dep_type == .optional or _.edges[i].dep_type == .peer_optional) .valid else .missing;
            }
            i += 1;
        }
    }

    fn resolveTargetForEdge(source_id: usize, dep_name: []const u8): usize? {
        if (source_id >= _.node_count) return null;
        // 1. Check direct child of source_id
        let i: usize = 1;
        while (i < _.node_count) {
            if (_.nodes[i].parent_id == @as(i32, @intCast(source_id)) and _.nodes[i].name.eql(dep_name)) {
                return i;
            }
            i += 1;
        }
        // 2. Walk up ancestors to root (hoisted resolution)
        let cur_parent = _.nodes[source_id].parent_id;
        while (cur_parent >= 0) {
            let j: usize = 1;
            while (j < _.node_count) {
                if (_.nodes[j].parent_id == cur_parent and _.nodes[j].name.eql(dep_name)) {
                    return j;
                }
                j += 1;
            }
            cur_parent = _.nodes[@as(usize, @intCast(cur_parent))].parent_id;
        }
        // 3. Fallback: top-level node_modules/<name>
        return _.findByLocationSimple(dep_name);
    }

    /// Computes summary statistics for the dependency tree.
    pub fn computeStats(): TreeStats {
        let st = TreeStats{};
        st.total_nodes = _.node_count;
        let i: usize = 0;
        while (i < _.node_count) {
            const n = _.nodes[i];
            if (n.depth > st.max_depth) st.max_depth = n.depth;
            if (!n.is_root) {
                if (n.is_workspace) st.workspace_nodes += 1;
                if (n.is_link) st.link_nodes += 1;
                if (n.is_extraneous) {
                    st.extraneous_nodes += 1;
                } else if (n.is_dev) {
                    st.dev_nodes += 1;
                } else if (n.is_optional) {
                    st.optional_nodes += 1;
                } else if (n.is_peer) {
                    st.peer_nodes += 1;
                } else {
                    st.prod_nodes += 1;
                }
            }
            i += 1;
        }
        let e: usize = 0;
        while (e < _.edge_count) {
            switch (_.edges[e].validity) {
                .missing => st.missing_edges += 1,
                .invalid_version => st.invalid_edges += 1,
                .peer_conflict => st.peer_conflicts += 1,
                else => {},
            }
            e += 1;
        }
        return st;
    }

    /// Detects whether adding or traversing edges creates a dependency cycle.
    pub fn hasCycle(): bool {
        let color: [MAX_TREE_NODES]u8 = std.mem.zeroes([MAX_TREE_NODES]u8);
        let i: usize = 0;
        while (i < _.node_count) {
            if (color[i] == 0) {
                if (_.dfsCycle(i, &color)) return true;
            }
            i += 1;
        }
        return false;
    }

    fn dfsCycle(u: usize, color: *[MAX_TREE_NODES]u8): bool {
        color.*[u] = 1;
        let e: usize = 0;
        while (e < _.edge_count) {
            if (_.edges[e].source_id == u and _.edges[e].target_id >= 0) {
                const v: usize = @intCast(_.edges[e].target_id);
                if (v < _.node_count) {
                    if (color.*[v] == 1) return true;
                    if (color.*[v] == 0 and _.dfsCycle(v, color)) return true;
                }
            }
            e += 1;
        }
        color.*[u] = 2;
        return false;
    }

    /// Marks any non-root node not reachable from root edges as extraneous.
    pub fn markExtraneous(*_): usize {
        let visited: [MAX_TREE_NODES]bool = std.mem.zeroes([MAX_TREE_NODES]bool);
        let queue: [MAX_TREE_NODES]usize = std.mem.zeroes([MAX_TREE_NODES]usize);
        let head: usize = 0;
        let tail: usize = 0;
        if (_.node_count == 0) return 0;
        visited[0] = true;
        queue[tail] = 0;
        tail += 1;

        while (head < tail) {
            const cur = queue[head];
            head += 1;
            let e: usize = 0;
            while (e < _.edge_count) {
                if (_.edges[e].source_id == cur and _.edges[e].target_id >= 0) {
                    const tid: usize = @intCast(_.edges[e].target_id);
                    if (tid < _.node_count and !visited[tid]) {
                        visited[tid] = true;
                        queue[tail] = tid;
                        tail += 1;
                    }
                }
                e += 1;
            }
        }

        let count: usize = 0;
        let i: usize = 1;
        while (i < _.node_count) {
            if (!visited[i] and !_.nodes[i].is_workspace) {
                _.nodes[i].is_extraneous = true;
                count += 1;
            } else {
                _.nodes[i].is_extraneous = false;
            }
            i += 1;
        }
        return count;
    }
}

/// Computes the diff between an `actual` tree and an `ideal` tree (mirrors Arborist `Diff.calculate`).
pub fn computeTreeDiff(actual: ArboristTree, ideal: ArboristTree): ReifyDiff {
    let diff = ReifyDiff{};

    // Added or changed nodes in ideal
    let i: usize = 1;
    while (i < ideal.node_count) {
        const inode = ideal.nodes[i];
        if (aidx := actual.findNodeByLocation(inode.location.slice())) {
            const anode = actual.nodes[aidx];
            if (!anode.version.eql(inode.version.slice()) or !anode.name.eql(inode.name.slice())) {
                let entry = TreeDiffEntry{};
                entry.action = .change;
                entry.name = inode.name;
                entry.location = inode.location;
                entry.old_version = anode.version;
                entry.new_version = inode.version;
                entry.is_dev = inode.is_dev;
                entry.is_optional = inode.is_optional;
                * = diff.record(entry);
            }
        } else {
            let entry = TreeDiffEntry{};
            entry.action = .add;
            entry.name = inode.name;
            entry.location = inode.location;
            entry.new_version = inode.version;
            entry.is_dev = inode.is_dev;
            entry.is_optional = inode.is_optional;
            * = diff.record(entry);
        }
        i += 1;
    }

    // Removed nodes from actual
    let j: usize = 1;
    while (j < actual.node_count) {
        const anode = actual.nodes[j];
        if (ideal.findNodeByLocation(anode.location.slice()) == null) {
            let entry = TreeDiffEntry{};
            entry.action = .remove;
            entry.name = anode.name;
            entry.location = anode.location;
            entry.old_version = anode.version;
            entry.is_dev = anode.is_dev;
            entry.is_optional = anode.is_optional;
            * = diff.record(entry);
        }
        j += 1;
    }

    return diff;
}

/// Counts duplicate package installations that can be deduplicated (hoisted to a compatible ancestor).
pub fn countDeduplicableNodes(tree: ArboristTree): usize {
    let dupes: usize = 0;
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.depth > 1) {
            // Check if a top-level node with the same name & compatible version exists
            let j: usize = 1;
            while (j < tree.node_count) {
                if (j != i and tree.nodes[j].depth == 1 and tree.nodes[j].name.eql(n.name.slice())) {
                    if (tree.nodes[j].version.eql(n.version.slice())) {
                        dupes += 1;
                        break;
                    }
                }
                j += 1;
            }
        }
        i += 1;
    }
    return dupes;
}

/// Generates a human-readable dependency explanation (mirrors `lib/utils/explain-dep.js`).
pub fn explainDep(tree: ArboristTree, pkg_name: []const u8, out: *HugeStr): bool {
    out.clear();
    let found = false;
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.name.eql(pkg_name)) {
            if (found) out.append("\n\n");
            found = true;
            out.append(n.name.slice());
            out.appendByte('@');
            out.append(n.version.slice());
            if (n.is_dev) out.append(" dev");
            if (n.is_optional) out.append(" optional");
            if (n.is_extraneous) out.append(" extraneous");
            out.appendByte('\n');
            out.append(n.location.slice());

            // List all incoming edges targeting this node
            let e: usize = 0;
            while (e < tree.edge_count) {
                if (tree.edges[e].target_id == @as(i32, @intCast(i))) {
                    const src = tree.nodes[tree.edges[e].source_id];
                    out.append("\n  ");
                    out.append(depTypeName(tree.edges[e].dep_type));
                    out.append(" ");
                    out.append(n.name.slice());
                    out.append("@\"");
                    out.append(tree.edges[e].spec.slice());
                    out.append("\" from ");
                    if (src.is_root) {
                        out.append("the root project");
                    } else {
                        out.append(src.name.slice());
                        out.appendByte('@');
                        out.append(src.version.slice());
                    }
                }
                e += 1;
            }
        }
        i += 1;
    }
    return found;
}

// ============================================================================
// Lockfile Validation (mirrors lib/utils/validate-lockfile.js)
// ============================================================================

pub struct LockfileValidation {
    pub valid: bool = true,
    pub lockfile_version: u8 = 3,
    pub error_count: usize = 0,
    pub errors: [16]LongStr = std.mem.zeroes([16]LongStr),

    pub fn addError(*_, msg: []const u8) {
        _.valid = false;
        if (_.error_count < 16) {
            _.errors[_.error_count] = LongStr.from(msg);
            _.error_count += 1;
        }
    }
}

/// Validates lockfile consistency between root manifest dependencies and the locked tree.
pub fn validateLockfile(manifest: PackageManifest, tree: ArboristTree): LockfileValidation {
    let val = LockfileValidation{};
    val.lockfile_version = tree.lockfile_version;

    if (tree.lockfile_version < 1 or tree.lockfile_version > 3) {
        val.addError("Unsupported lockfileVersion (expected 1, 2, or 3)");
    }

    // Verify all manifest dependencies are present and satisfied in the locked tree
    let i: usize = 0;
    while (i < manifest.dep_count) {
        const dep = manifest.deps[i];
        if (dep.dep_type == .optional or dep.dep_type == .peer_optional) {
            i += 1;
            continue;
        }
        if (idx := tree.findNodeByName(dep.name.slice())) {
            const locked = tree.nodes[idx];
            if (!dep.spec.isEmpty() and !dep.spec.eql("*") and !std.mem.startsWith(u8, dep.spec.slice(), "file:") and
                !satisfies(locked.version.slice(), dep.spec.slice()))
            {
                let msg = LongStr.from("Invalid: lock file's ");
                msg.append(locked.name.slice());
                msg.appendByte('@');
                msg.append(locked.version.slice());
                msg.append(" does not satisfy ");
                msg.append(dep.name.slice());
                msg.appendByte('@');
                msg.append(dep.spec.slice());
                val.addError(msg.slice());
            }
        } else {
            let msg = LongStr.from("Missing: ");
            msg.append(dep.name.slice());
            msg.appendByte('@');
            msg.append(dep.spec.slice());
            msg.append(" from lock file");
            val.addError(msg.slice());
        }
        i += 1;
    }

    // Verify integrity hashes on registry nodes
    let n: usize = 1;
    while (n < tree.node_count) {
        const node = tree.nodes[n];
        if (!node.is_link and !node.is_workspace and !node.integrity.isEmpty()) {
            if (!isValidSri(node.integrity.slice())) {
                let msg = LongStr.from("Invalid integrity hash for ");
                msg.append(node.name.slice());
                msg.appendByte('@');
                msg.append(node.version.slice());
                val.addError(msg.slice());
            }
        }
        n += 1;
    }

    return val;
}

/// Checks OS and CPU platform compatibility for a PackageManifest.
pub fn checkPlatformCompat(manifest: PackageManifest, current_os: []const u8, current_cpu: []const u8): bool {
    if (manifest.os_count > 0) {
        if (!matchesAllowDenyList(manifest.os_list[0..manifest.os_count], current_os)) return false;
    }
    if (manifest.cpu_count > 0) {
        if (!matchesAllowDenyList(manifest.cpu_list[0..manifest.cpu_count], current_cpu)) return false;
    }
    return true;
}

fn matchesAllowDenyList(items: []const TinyStr, actual: []const u8): bool {
    let has_positive = false;
    let matched_positive = false;
    let i: usize = 0;
    while (i < items.len) {
        const s = items[i].slice();
        if (s.len > 0 and s[0] == '!') {
            if (std.mem.eql(u8, s[1..], actual)) return false;
        } else if (s.len > 0) {
            has_positive = true;
            if (std.mem.eql(u8, s, actual)) matched_positive = true;
        }
        i += 1;
    }
    if (has_positive) return matched_positive;
    return true;
}
