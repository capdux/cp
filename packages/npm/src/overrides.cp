// `package.json` `overrides` rule parser, nested matcher, `$ref` resolution, and Arborist override applier.
// Ported from npm@12.2.3 (@npmcli/arborist override-set.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    PackageManifest,
    trimAscii,
} from "./types.cp";
import { satisfies } from "./semver_util.cp";
import { parsePackageSpec } from "./spec.cp";
import { ArboristTree } from "./arborist.cp";

pub const MAX_OVERRIDE_RULES: usize = 64;
pub const MAX_OVERRIDE_PATH_DEPTH: usize = 6;

pub struct OverrideAncestor {
    pub name: MedStr = MedStr{},
    pub version_spec: SmallStr = SmallStr{},
}

pub struct OverrideRule {
    pub target_name: MedStr = MedStr{},
    pub target_spec: SmallStr = SmallStr{},
    pub replacement_spec: MedStr = MedStr{},
    pub is_self_ref: bool = false,
    pub self_ref_name: MedStr = MedStr{},
    pub ancestors: [MAX_OVERRIDE_PATH_DEPTH]OverrideAncestor = std.mem.zeroes([MAX_OVERRIDE_PATH_DEPTH]OverrideAncestor),
    pub ancestor_depth: usize = 0,

    pub fn isGlobal(): bool {
        return _.ancestor_depth == 0;
    }

    pub fn addAncestor(*_, name: []const u8, ver_spec: []const u8): bool {
        if (_.ancestor_depth >= MAX_OVERRIDE_PATH_DEPTH) return false;
        let a = OverrideAncestor{};
        a.name.set(name);
        a.version_spec.set(ver_spec);
        _.ancestors[_.ancestor_depth] = a;
        _.ancestor_depth += 1;
        return true;
    }
}

pub struct OverrideSet {
    pub rules: [MAX_OVERRIDE_RULES]OverrideRule = std.mem.zeroes([MAX_OVERRIDE_RULES]OverrideRule),
    pub count: usize = 0,

    /// Adds a global or scoped override rule (e.g. target="foo@^1.0.0", replacement="1.2.3" or "$foo").
    pub fn addRule(*_, target_raw: []const u8, replacement_raw: []const u8, manifest: PackageManifest): bool {
        if (_.count >= MAX_OVERRIDE_RULES) return false;
        let rule = parseOverrideRule(target_raw, replacement_raw, manifest) orelse return false;
        _.rules[_.count] = rule;
        _.count += 1;
        return true;
    }

    /// Adds a nested override rule scoped under a parent package (e.g. parent="express@^4", target="qs", replacement="6.11.2").
    pub fn addNestedRule(
        *_,
        parent_raw: []const u8,
        target_raw: []const u8,
        replacement_raw: []const u8,
        manifest: PackageManifest,
    ): bool {
        if (_.count >= MAX_OVERRIDE_RULES) return false;
        let rule = parseOverrideRule(target_raw, replacement_raw, manifest) orelse return false;
        const pspec = parsePackageSpec(parent_raw);
        if (pspec.name.isEmpty()) return false;
        * = rule.addAncestor(pspec.name.slice(), pspec.raw_spec.slice());
        _.rules[_.count] = rule;
        _.count += 1;
        return true;
    }

    /// Finds the most specific matching override rule for a dependency edge `(parent_name, parent_ver) -> (dep_name, dep_ver)`.
    pub fn findMatch(
        parent_name: []const u8,
        parent_version: []const u8,
        dep_name: []const u8,
        dep_version: []const u8,
    ): OverrideRule? {
        let best_idx: usize? = null;
        let best_specificity: usize = 0;

        let i: usize = 0;
        while (i < _.count) {
            const r = _.rules[i];
            if (!r.target_name.eql(dep_name)) {
                i += 1;
                continue;
            }
            if (!r.target_spec.isEmpty() and !r.target_spec.eql("*") and dep_version.len > 0) {
                if (!satisfies(dep_version, r.target_spec.slice())) {
                    i += 1;
                    continue;
                }
            }

            let matched = false;
            let spec_score: usize = 1;
            if (r.ancestor_depth == 0) {
                matched = true;
                spec_score = if (r.target_spec.isEmpty()) 1 else 2;
            } else {
                const anc = r.ancestors[r.ancestor_depth - 1];
                if (anc.name.eql(parent_name)) {
                    if (anc.version_spec.isEmpty() or anc.version_spec.eql("*") or
                        (parent_version.len > 0 and satisfies(parent_version, anc.version_spec.slice())))
                    {
                        matched = true;
                        spec_score = 10 + r.ancestor_depth * 2 + (if (r.target_spec.isEmpty()) @as(usize, 0) else @as(usize, 1));
                    }
                }
            }

            if (matched and (best_idx == null or spec_score > best_specificity)) {
                best_idx = i;
                best_specificity = spec_score;
            }
            i += 1;
        }

        if (idx := best_idx) return _.rules[idx];
        return null;
    }
}

/// Parses a single override entry and resolves `$dep` references against root `manifest` dependencies.
pub fn parseOverrideRule(target_raw: []const u8, replacement_raw: []const u8, manifest: PackageManifest): OverrideRule? {
    const t = trimAscii(target_raw);
    const r = trimAscii(replacement_raw);
    if (t.len == 0 or r.len == 0) return null;

    const spec = parsePackageSpec(t);
    if (spec.name.isEmpty()) return null;

    let rule = OverrideRule{};
    rule.target_name = spec.name;
    rule.target_spec.set(spec.raw_spec.slice());

    if (r[0] == '$' and r.len > 1) {
        const ref_name = r[1..];
        rule.is_self_ref = true;
        rule.self_ref_name.set(ref_name);
        if (dep := manifest.findDep(ref_name)) {
            rule.replacement_spec = dep.spec;
        } else {
            return null;
        }
    } else if (std.mem.eql(u8, r, ".")) {
        // "." refers to the root package's own dependency spec for target_name
        rule.is_self_ref = true;
        rule.self_ref_name = spec.name;
        if (dep := manifest.findDep(spec.name.slice())) {
            rule.replacement_spec = dep.spec;
        } else {
            return null;
        }
    } else {
        rule.replacement_spec.set(r);
    }

    return rule;
}

pub struct OverrideApplyReport {
    pub edges_overridden: usize = 0,
    pub nodes_marked: usize = 0,
}

/// Applies an `OverrideSet` to an `ArboristTree`, updating matching edge specs and marking affected nodes.
pub fn applyOverridesToTree(tree: *ArboristTree, overrides: OverrideSet): OverrideApplyReport {
    let report = OverrideApplyReport{};
    if (overrides.count == 0) return report;

    let e: usize = 0;
    while (e < tree.edge_count) {
        const src_id = tree.edges[e].source_id;
        const parent_name = if (src_id < tree.node_count) tree.nodes[src_id].name.slice() else "";
        const parent_ver = if (src_id < tree.node_count) tree.nodes[src_id].version.slice() else "";
        const dep_name = tree.edges[e].name.slice();
        const tid = tree.edges[e].target_id;
        const dep_ver = if (tid >= 0 and @as(usize, @intCast(tid)) < tree.node_count)
            tree.nodes[@as(usize, @intCast(tid))].version.slice()
        else
            "";

        if (rule := overrides.findMatch(parent_name, parent_ver, dep_name, dep_ver)) {
            tree.edges[e].spec.set(rule.replacement_spec.slice());
            tree.edges[e].overridden = true;
            report.edges_overridden += 1;
            if (tid >= 0 and @as(usize, @intCast(tid)) < tree.node_count) {
                if (!tree.nodes[@as(usize, @intCast(tid))].is_overridden) {
                    tree.nodes[@as(usize, @intCast(tid))].is_overridden = true;
                    report.nodes_marked += 1;
                }
            }
        }
        e += 1;
    }

    tree.resolveAllEdges();
    return report;
}

/// Validates that no override conflicts with a direct root dependency unless explicitly referencing it via `$`.
pub fn validateOverridesAgainstManifest(manifest: PackageManifest, overrides: OverrideSet, out_err: *LongStr): bool {
    out_err.clear();
    let i: usize = 0;
    while (i < overrides.count) {
        const r = overrides.rules[i];
        if (r.isGlobal() and !r.is_self_ref) {
            if (dep := manifest.findDep(r.target_name.slice())) {
                if (!dep.spec.eql(r.replacement_spec.slice())) {
                    out_err.set("Override for ");
                    out_err.append(r.target_name.slice());
                    out_err.append(" conflicts with direct dependency spec \"");
                    out_err.append(dep.spec.slice());
                    out_err.appendByte('"');
                    return false;
                }
            }
        }
        i += 1;
    }
    return true;
}

/// Formats an `OverrideSet` into a human-readable summary.
pub fn formatOverridesSummary(overrides: OverrideSet, out: *HugeStr) {
    out.clear();
    if (overrides.count == 0) {
        out.set("No overrides configured.");
        return;
    }
    let i: usize = 0;
    while (i < overrides.count) {
        if (i > 0) out.appendByte('\n');
        const r = overrides.rules[i];
        let a: usize = 0;
        while (a < r.ancestor_depth) {
            out.append(r.ancestors[a].name.slice());
            if (!r.ancestors[a].version_spec.isEmpty()) {
                out.appendByte('@');
                out.append(r.ancestors[a].version_spec.slice());
            }
            out.append(" > ");
            a += 1;
        }
        out.append(r.target_name.slice());
        if (!r.target_spec.isEmpty()) {
            out.appendByte('@');
            out.append(r.target_spec.slice());
        }
        out.append(" => ");
        out.append(r.replacement_spec.slice());
        i += 1;
    }
}
