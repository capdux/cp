// Dependency graph resolver, registry catalog lookup, peer conflict detector, and lifecycle install ordering.
// Ported from npm@12.2.3 (@npmcli/arborist build-ideal-tree.js, peer-set.js, place-dep.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    DepType,
    PackageManifest,
} from "./types.cp";
import { parseSemVer, compareSemVer, satisfies } from "./semver_util.cp";
import { parsePackageSpec } from "./spec.cp";
import { ArboristTree, InstallStrategy, MAX_TREE_NODES } from "./arborist.cp";
import { Packument, buildTarballUrl } from "./registry.cp";
import { OverrideSet, applyOverridesToTree } from "./overrides.cp";

pub const MAX_CATALOG_PACKAGES: usize = 32;
pub const MAX_PKG_TRANSITIVE_DEPS: usize = 8;
pub const MAX_CONFLICTS: usize = 16;

pub struct CatalogDep {
    pub name: MedStr = MedStr{},
    pub range: SmallStr = SmallStr{},
    pub dep_type: DepType = .prod,
}

pub struct CatalogEntry {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub integrity: MedStr = MedStr{},
    pub license: SmallStr = SmallStr{},
    pub published_days_ago: u32 = 30,
    pub has_install_script: bool = false,
    pub deprecated: LongStr = LongStr{},
    pub deps: [MAX_PKG_TRANSITIVE_DEPS]CatalogDep = std.mem.zeroes([MAX_PKG_TRANSITIVE_DEPS]CatalogDep),
    pub dep_count: usize = 0,

    pub static fn init(name: []const u8, ver: []const u8): CatalogEntry {
        let e = CatalogEntry{};
        e.name.set(name);
        e.version.set(ver);
        return e;
    }

    pub fn addDep(*_, dep_name: []const u8, range: []const u8, dt: DepType): bool {
        if (_.dep_count >= MAX_PKG_TRANSITIVE_DEPS) return false;
        let d = CatalogDep{};
        d.name.set(dep_name);
        d.range.set(range);
        d.dep_type = dt;
        _.deps[_.dep_count] = d;
        _.dep_count += 1;
        return true;
    }
}

pub struct RegistryCatalog {
    pub entries: [MAX_CATALOG_PACKAGES]CatalogEntry = std.mem.zeroes([MAX_CATALOG_PACKAGES]CatalogEntry),
    pub count: usize = 0,

    pub fn register(*_, entry: CatalogEntry): bool {
        if (_.count >= MAX_CATALOG_PACKAGES) return false;
        _.entries[_.count] = entry;
        _.count += 1;
        return true;
    }

    /// Selects the highest matching version for `pkg_name` satisfying `range` and `min_release_age_days`.
    pub fn resolveBest(pkg_name: []const u8, range: []const u8, min_release_age_days: u32): CatalogEntry? {
        let best_idx: usize? = null;
        let i: usize = 0;
        while (i < _.count) {
            const e = _.entries[i];
            if (e.name.eql(pkg_name) and e.published_days_ago >= min_release_age_days) {
                const ok = range.len == 0 or std.mem.eql(u8, range, "*") or
                    std.mem.eql(u8, range, "latest") or satisfies(e.version.slice(), range);
                if (ok) {
                    if (b := best_idx) {
                        const va = parseSemVer(e.version.slice());
                        const vb = parseSemVer(_.entries[b].version.slice());
                        if (va != null and vb != null and compareSemVer(va.?, vb.?) > 0) {
                            best_idx = i;
                        }
                    } else {
                        best_idx = i;
                    }
                }
            }
            i += 1;
        }
        if (idx := best_idx) return _.entries[idx];
        return null;
    }
}

pub struct ResolveOptions {
    pub strategy: InstallStrategy = .hoisted,
    pub legacy_peer_deps: bool = false,
    pub strict_peer_deps: bool = false,
    pub omit_dev: bool = false,
    pub omit_optional: bool = false,
    pub min_release_age_days: u32 = 0,
    pub registry: LongStr = LongStr.from("https://registry.npmjs.org/"),
}

pub struct PeerConflictInfo {
    pub requester_name: MedStr = MedStr{},
    pub peer_name: MedStr = MedStr{},
    pub required_range: SmallStr = SmallStr{},
    pub installed_version: SmallStr = SmallStr{},
}

pub struct ResolveResult {
    pub tree: ArboristTree = ArboristTree{},
    pub ok: bool = true,
    pub unresolved_count: usize = 0,
    pub peer_conflict_count: usize = 0,
    pub peer_conflicts: [MAX_CONFLICTS]PeerConflictInfo = std.mem.zeroes([MAX_CONFLICTS]PeerConflictInfo),
    pub deprecated_warnings: usize = 0,
}

/// Builds a complete ideal dependency tree from `root_manifest` using `catalog` and `overrides`.
pub fn buildIdealTreeFromCatalog(
    root_manifest: PackageManifest,
    catalog: RegistryCatalog,
    overrides: OverrideSet,
    opts: ResolveOptions,
): ResolveResult {
    let res = ResolveResult{};
    res.tree = ArboristTree.init(root_manifest.name.slice(), root_manifest.version.slice());
    res.tree.strategy = opts.strategy;

    // Queue of node IDs to expand transitively (BFS)
    let queue: [MAX_TREE_NODES]usize = std.mem.zeroes([MAX_TREE_NODES]usize);
    let q_head: usize = 0;
    let q_tail: usize = 0;

    // 1. Expand direct root dependencies
    let d: usize = 0;
    while (d < root_manifest.dep_count) {
        const dep = root_manifest.deps[d];
        if (opts.omit_dev and dep.dep_type == .dev) {
            d += 1;
            continue;
        }
        if (opts.omit_optional and dep.dep_type == .optional) {
            d += 1;
            continue;
        }
        if (opts.legacy_peer_deps and (dep.dep_type == .peer or dep.dep_type == .peer_optional)) {
            d += 1;
            continue;
        }

        const spec_str = dep.spec.slice();
        const resolved_spec = parsePackageSpec(spec_str);
        const lookup_name = if (resolved_spec.is_alias and !resolved_spec.alias_target_name.isEmpty())
            resolved_spec.alias_target_name.slice()
        else
            dep.name.slice();
        const lookup_range = if (resolved_spec.is_alias)
            resolved_spec.alias_target_spec.slice()
        else
            spec_str;

        * = res.tree.addEdge(0, dep.name.slice(), spec_str, dep.dep_type);
        if (entry := catalog.resolveBest(lookup_name, lookup_range, opts.min_release_age_days)) {
            let tarball = LongStr{};
            buildTarballUrl(opts.registry.slice(), entry.name.slice(), entry.version.slice(), &tarball);
            if (nid := res.tree.addChildPackage(
                0,
                dep.name.slice(),
                entry.version.slice(),
                dep.dep_type,
                tarball.slice(),
                entry.integrity.slice(),
            )) {
                res.tree.nodes[nid].license = entry.license;
                res.tree.nodes[nid].has_install_script = entry.has_install_script;
                res.tree.nodes[nid].deprecated = entry.deprecated;
                if (!entry.deprecated.isEmpty()) res.deprecated_warnings += 1;
                if (q_tail < MAX_TREE_NODES) {
                    queue[q_tail] = nid;
                    q_tail += 1;
                }
            }
        } else if (dep.dep_type != .optional and dep.dep_type != .peer_optional) {
            res.unresolved_count += 1;
            res.ok = false;
        }
        d += 1;
    }

    // 2. BFS transitive expansion
    while (q_head < q_tail) {
        const cur_id = queue[q_head];
        q_head += 1;
        const cur_node = res.tree.nodes[cur_id];
        const cat = findExactCatalogEntry(catalog, cur_node.name.slice(), cur_node.version.slice()) orelse continue;

        let td: usize = 0;
        while (td < cat.dep_count) {
            const cdep = cat.deps[td];
            if (opts.legacy_peer_deps and (cdep.dep_type == .peer or cdep.dep_type == .peer_optional)) {
                td += 1;
                continue;
            }
            * = res.tree.addEdge(cur_id, cdep.name.slice(), cdep.range.slice(), cdep.dep_type);

            // Check if hoisted version already satisfies
            if (existing := res.tree.findNodeByName(cdep.name.slice())) {
                const ex_ver = res.tree.nodes[existing].version.slice();
                if (satisfies(ex_ver, cdep.range.slice())) {
                    td += 1;
                    continue;
                }
                if (cdep.dep_type == .peer or cdep.dep_type == .peer_optional) {
                    if (res.peer_conflict_count < MAX_CONFLICTS) {
                        let pc = PeerConflictInfo{};
                        pc.requester_name = cur_node.name;
                        pc.peer_name = cdep.name;
                        pc.required_range = cdep.range;
                        pc.installed_version = res.tree.nodes[existing].version;
                        res.peer_conflicts[res.peer_conflict_count] = pc;
                        res.peer_conflict_count += 1;
                    }
                    if (opts.strict_peer_deps and cdep.dep_type == .peer) {
                        res.ok = false;
                    }
                    td += 1;
                    continue;
                }
            }

            if (sub := catalog.resolveBest(cdep.name.slice(), cdep.range.slice(), opts.min_release_age_days)) {
                let tarball = LongStr{};
                buildTarballUrl(opts.registry.slice(), sub.name.slice(), sub.version.slice(), &tarball);
                if (nid := res.tree.addChildPackage(
                    cur_id,
                    sub.name.slice(),
                    sub.version.slice(),
                    cdep.dep_type,
                    tarball.slice(),
                    sub.integrity.slice(),
                )) {
                    res.tree.nodes[nid].license = sub.license;
                    res.tree.nodes[nid].has_install_script = sub.has_install_script;
                    res.tree.nodes[nid].deprecated = sub.deprecated;
                    if (!sub.deprecated.isEmpty()) res.deprecated_warnings += 1;
                    if (q_tail < MAX_TREE_NODES) {
                        queue[q_tail] = nid;
                        q_tail += 1;
                    }
                }
            } else if (cdep.dep_type != .optional and cdep.dep_type != .peer_optional) {
                res.unresolved_count += 1;
                res.ok = false;
            }
            td += 1;
        }
    }

    res.tree.resolveAllEdges();
    if (overrides.count > 0) {
        * = applyOverridesToTree(&res.tree, overrides);
    }
    return res;
}

fn findExactCatalogEntry(catalog: RegistryCatalog, name: []const u8, ver: []const u8): CatalogEntry? {
    let i: usize = 0;
    while (i < catalog.count) {
        if (catalog.entries[i].name.eql(name) and catalog.entries[i].version.eql(ver)) {
            return catalog.entries[i];
        }
        i += 1;
    }
    return null;
}

pub struct InstallOrder {
    pub node_ids: [MAX_TREE_NODES]usize = std.mem.zeroes([MAX_TREE_NODES]usize),
    pub count: usize = 0,
}

/// Computes bottom-up dependency order for running lifecycle build/install scripts (deepest nodes first).
pub fn computeBuildOrder(tree: ArboristTree): InstallOrder {
    let order = InstallOrder{};
    let max_d: u32 = 0;
    let i: usize = 1;
    while (i < tree.node_count) {
        if (tree.nodes[i].depth > max_d) max_d = tree.nodes[i].depth;
        i += 1;
    }
    let d: i32 = @intCast(max_d);
    while (d >= 1) {
        let j: usize = 1;
        while (j < tree.node_count) {
            if (tree.nodes[j].depth == @as(u32, @intCast(d)) and order.count < MAX_TREE_NODES) {
                order.node_ids[order.count] = j;
                order.count += 1;
            }
            j += 1;
        }
        d -= 1;
    }
    return order;
}
