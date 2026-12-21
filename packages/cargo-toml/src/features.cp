// Cargo `[features]` microsyntax parser & transitive feature graph resolver
// 1:1 port of crates.io/cargo_toml@1.0.1 src/features.rs

const std = @import("std");
import { StringList, Dependency, DepsSet, Product, Manifest } from "./types.cp";

/// Maximum number of features and dependencies processed to protect against resource exhaustion.
pub const MAX_ITEMS: usize = 2048;

/// Dependency kind priority order: Normal < Build < Dev.
pub enum DepKind {
    Normal = 0,
    Build = 1,
    Dev = 2,

    pub fn rank(): u8 {
        return switch (_) { .Normal => 0, .Build => 1, .Dev => 2 };
    }
}

/// Identifies which dependency table and optional `[target.<cfg>]` a dependency belongs to.
pub struct TargetKey {
    kind: DepKind = .Normal,
    target: ([]const u8)? = null,

    pub fn eql(other: TargetKey): bool {
        if (_.kind != other.kind) return false;
        if (a := _.target) {
            if (b := other.target) return std.mem.eql(u8, a, b);
            return false;
        }
        return other.target == null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.target) { if (t.len > 0) unsafe { alloc.free(t); } _.target = null; }
    }
}

/// Parsed single feature action item (e.g. `"dep:foo"`, `"foo/bar"`, `"foo?/baz"`).
pub struct DepFeature {
    dep_key: []const u8 = "",
    feature_name: ([]const u8)? = null,
    is_conditional: bool = false,
    is_dep_only: bool = false,

    pub static fn parseToken(action: []const u8): DepFeature {
        let atarget = action;
        let dep_feat: ([]const u8)? = null;
        if (slash := std.mem.indexOfScalar(u8, action, '/')) {
            atarget = action[0..slash];
            dep_feat = action[slash + 1 ..];
        }
        let is_dep_prefix = false;
        if (std.mem.startsWith(u8, atarget, "dep:")) {
            atarget = atarget[4..];
            is_dep_prefix = true;
        }
        let is_conditional = false;
        if (atarget.len > 0 && atarget[atarget.len - 1] == '?') {
            atarget = atarget[0 .. atarget.len - 1];
            is_conditional = true;
        }
        return DepFeature {
            dep_key: atarget,
            feature_name: dep_feat,
            is_conditional: is_conditional,
            is_dep_only: is_dep_prefix,
        };
    }
}

/// How an enabled feature affects a specific dependency.
pub struct DepAction {
    dep_key: []const u8 = "",
    is_conditional: bool = false,
    is_dep_only: bool = false,
    dep_features: StringList = StringList.init(),

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, is_cond: bool, is_dep: bool): !DepAction {
        return DepAction {
            dep_key: try unsafe { alloc.dupe(u8, key) },
            is_conditional: is_cond,
            is_dep_only: is_dep,
            dep_features: StringList.init(),
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !DepAction {
        return DepAction {
            dep_key: try unsafe { alloc.dupe(u8, _.dep_key) },
            is_conditional: _.is_conditional,
            is_dep_only: _.is_dep_only,
            dep_features: try _.dep_features.clone(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.dep_key.len > 0) { unsafe { alloc.free(_.dep_key); } _.dep_key = ""; }
        _.dep_features.deinit(alloc);
    }
}

pub type Action = DepAction;

pub struct EnabledDepRecord {
    dep_key: []const u8 = "",
    by_feature: []const u8 = "",
    action: DepAction = DepAction {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.dep_key.len > 0) { unsafe { alloc.free(_.dep_key); } _.dep_key = ""; }
        if (_.by_feature.len > 0) { unsafe { alloc.free(_.by_feature); } _.by_feature = ""; }
        _.action.deinit(alloc);
    }
}

/// Result of `Feature.enablesRecursive`: all transitively enabled features and deps.
pub struct RecursiveEnables {
    features: StringList = StringList.init(),
    deps: std.ArrayList(EnabledDepRecord) = .empty,

    pub static fn init(): RecursiveEnables { return RecursiveEnables {}; }
    pub fn containsFeature(key: []const u8): bool { return _.features.contains(key); }

    pub fn containsDep(dep_key: []const u8): bool {
        for (rec of _.deps.items) { if (std.mem.eql(u8, rec.dep_key, dep_key)) return true; }
        return false;
    }

    pub fn getDepEnabler(dep_key: []const u8): ([]const u8)? {
        for (rec of _.deps.items) { if (std.mem.eql(u8, rec.dep_key, dep_key)) return rec.by_feature; }
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.features.deinit(alloc);
        for (*rec of _.deps.items) { rec.deinit(alloc); }
        _.deps.deinit(alloc);
    }
}

/// A resolved feature from `[features]` or implied by an optional dependency.
pub struct Feature {
    key: []const u8 = "",
    enables_deps: std.ArrayList(DepAction) = .empty,
    enables_features: StringList = StringList.init(),
    enabled_by: StringList = StringList.init(),
    required_by_bins: StringList = StringList.init(),
    explicit: bool = true,

    pub static fn init(alloc: std.mem.Allocator, feature_key: []const u8, is_explicit: bool): !Feature {
        return Feature { key: try unsafe { alloc.dupe(u8, feature_key) }, explicit: is_explicit };
    }

    pub fn isUserFacing(): bool {
        const starts_underscore = _.key.len > 0 && _.key[0] == '_';
        return (_.explicit || !_.isReferenced()) && !starts_underscore;
    }

    pub fn isReferenced(): bool { return !_.enabled_by.isEmpty(); }

    pub fn getDepAction(dep_key: []const u8): DepAction? {
        for (act of _.enables_deps.items) {
            if (std.mem.eql(u8, act.dep_key, dep_key)) return act;
        }
        return null;
    }

    fn getDepActionPtr(*_, dep_key: []const u8): (*DepAction)? {
        for (i of 0.._.enables_deps.items.len) {
            if (std.mem.eql(u8, _.enables_deps.items[i].dep_key, dep_key)) return &_.enables_deps.items[i];
        }
        return null;
    }

    fn mergeDepAction(*_, alloc: std.mem.Allocator, dep_key: []const u8, is_cond: bool, is_dep: bool, dep_feat: ([]const u8)?): ! {
        if (existing := _.getDepActionPtr(dep_key)) {
            if (!is_cond) existing.is_conditional = false;
            if (is_dep) existing.is_dep_only = true;
            if (df := dep_feat) * = try existing.dep_features.pushUnique(alloc, df);
            return;
        }
        let act = try DepAction.init(alloc, dep_key, is_cond, is_dep);
        errdefer act.deinit(alloc);
        if (df := dep_feat) * = try act.dep_features.pushUnique(alloc, df);
        try _.enables_deps.append(alloc, act);
    }

    fn sortInternal(*_) {
        _.enables_features.sortLex();
        _.enabled_by.sortLex();
        const n = _.enables_deps.items.len;
        if (n > 1) {
            let i: usize = 1;
            while (i < n) : (i += 1) {
                const key_item = _.enables_deps.items[i];
                let j: usize = i;
                while (j > 0 && std.mem.order(u8, _.enables_deps.items[j - 1].dep_key, key_item.dep_key) == .gt) : (j -= 1) {
                    _.enables_deps.items[j] = _.enables_deps.items[j - 1];
                }
                _.enables_deps.items[j] = key_item;
            }
        }
        for (*act of _.enables_deps.items) { act.dep_features.sortLex(); }
    }

    /// Transitively find all features and non-conditional dependencies enabled by this feature,
    /// with full cycle detection.
    pub fn enablesRecursive(alloc: std.mem.Allocator, all_features: []const Feature): !RecursiveEnables {
        let out = RecursiveEnables.init();
        errdefer out.deinit(alloc);
        try addFeatureRecursive(alloc, _, all_features, &out);
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { unsafe { alloc.free(_.key); } _.key = ""; }
        for (*act of _.enables_deps.items) { act.deinit(alloc); }
        _.enables_deps.deinit(alloc);
        _.enables_features.deinit(alloc);
        _.enabled_by.deinit(alloc);
        _.required_by_bins.deinit(alloc);
    }
}

fn findFeatureInSlice(all_features: []const Feature, key: []const u8): Feature? {
    for (f of all_features) { if (std.mem.eql(u8, f.key, key)) return f; }
    return null;
}

fn addFeatureRecursive(alloc: std.mem.Allocator, feat: Feature, all_features: []const Feature, out: *RecursiveEnables): ! {
    const inserted = try out.features.pushUnique(alloc, feat.key);
    if (!inserted) return;
    for (act of feat.enables_deps.items) {
        if (!act.is_conditional) {
            const dk = try unsafe { alloc.dupe(u8, act.dep_key) };
            errdefer { unsafe { alloc.free(dk); } }
            const bf = try unsafe { alloc.dupe(u8, feat.key) };
            errdefer { unsafe { alloc.free(bf); } }
            const ac = try act.clone(alloc);
            try out.deps.append(alloc, EnabledDepRecord { dep_key: dk, by_feature: bf, action: ac });
        }
    }
    for (child_key of feat.enables_features.slice()) {
        if (child := findFeatureInSlice(all_features, child_key)) {
            try addFeatureRecursive(alloc, child, all_features, out);
        }
    }
}

pub struct FeatureDepTarget {
    target_key: TargetKey = TargetKey {},
    dep: Dependency = Dependency {},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.target_key.deinit(alloc);
        _.dep.deinit(alloc);
    }
}

pub struct FeatureDependency {
    key: []const u8 = "",
    crate_name: []const u8 = "",
    targets: std.ArrayList(FeatureDepTarget) = .empty,

    pub fn dep(): Dependency { return _.targets.items[0].dep; }
    pub fn kind(): DepKind { return _.targets.items[0].target_key.kind; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) { unsafe { alloc.free(_.key); } _.key = ""; }
        if (_.crate_name.len > 0) { unsafe { alloc.free(_.crate_name); } _.crate_name = ""; }
        for (*t of _.targets.items) { t.deinit(alloc); }
        _.targets.deinit(alloc);
    }
}

pub struct HiddenFeatureRedirect {
    hidden_key: []const u8 = "",
    replacements: StringList = StringList.init(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.hidden_key.len > 0) { unsafe { alloc.free(_.hidden_key); } _.hidden_key = ""; }
        _.replacements.deinit(alloc);
    }
}

/// Full resolved feature graph returned by `FeatureResolver.parse`.
pub struct ResolvedFeatures {
    features: std.ArrayList(Feature) = .empty,
    dependencies: std.ArrayList(FeatureDependency) = .empty,
    removed_hidden_features: bool = false,
    hidden_features: std.ArrayList(HiddenFeatureRedirect) = .empty,

    pub static fn init(): ResolvedFeatures { return ResolvedFeatures {}; }
    pub fn featureCount(): usize { return _.features.items.len; }
    pub fn dependencyCount(): usize { return _.dependencies.items.len; }

    pub fn getFeature(key: []const u8): Feature? {
        for (f of _.features.items) { if (std.mem.eql(u8, f.key, key)) return f; }
        return null;
    }

    pub fn containsFeature(key: []const u8): bool { return _.getFeature(key) != null; }

    pub fn getDependency(key: []const u8): FeatureDependency? {
        for (d of _.dependencies.items) { if (std.mem.eql(u8, d.key, key)) return d; }
        return null;
    }

    pub fn containsDependency(key: []const u8): bool { return _.getDependency(key) != null; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.features.items) { f.deinit(alloc); }
        _.features.deinit(alloc);
        for (*d of _.dependencies.items) { d.deinit(alloc); }
        _.dependencies.deinit(alloc);
        for (*h of _.hidden_features.items) { h.deinit(alloc); }
        _.hidden_features.deinit(alloc);
    }
}

// ============================================================================
// FeatureResolver Engine
// ============================================================================

struct DepSyntaxEntry { key: []const u8, uses_dep_syntax: bool }
struct FeatureEdge { target: []const u8, parent: []const u8 }

fn findFeaturePtrMut(list: *std.ArrayList(Feature), key: []const u8): (*Feature)? {
    for (i of 0..list.items.len) {
        if (std.mem.eql(u8, list.items[i].key, key)) return &list.items[i];
    }
    return null;
}

fn findDepPtrMut(list: *std.ArrayList(FeatureDependency), key: []const u8): (*FeatureDependency)? {
    for (i of 0..list.items.len) {
        if (std.mem.eql(u8, list.items[i].key, key)) return &list.items[i];
    }
    return null;
}

fn findDepSyntaxFlag(entries: []const DepSyntaxEntry, key: []const u8): bool? {
    for (e of entries) { if (std.mem.eql(u8, e.key, key)) return e.uses_dep_syntax; }
    return null;
}

/// Resolves Cargo `[features]` microsyntax, implied optional dependency features,
/// `dep:` suppression, `?/feature` weak dependency features, reverse `enabled_by`
/// edges, and `_`-prefixed hidden feature inlining.
pub struct FeatureResolver {
    keep_hidden: bool = false,

    pub static fn init(): FeatureResolver { return FeatureResolver { keep_hidden: false }; }
    pub static fn initKeepHidden(): FeatureResolver { return FeatureResolver { keep_hidden: true }; }

    pub fn parse(alloc: std.mem.Allocator, manifest: Manifest): !ResolvedFeatures {
        let out = ResolvedFeatures.init();
        errdefer out.deinit(alloc);

        let count: usize = 0;
        let has_default = false;
        for (fe of manifest.features.entries.items) {
            if (count >= MAX_ITEMS) break;
            count += 1;
            if (std.mem.eql(u8, fe.key, "default")) has_default = true;
            try out.features.append(alloc, try parseSingleFeature(alloc, fe.key, fe.value.slice()));
        }
        if (!has_default) try out.features.append(alloc, try Feature.init(alloc, "default", true));

        let dep_syntax: std.ArrayList(DepSyntaxEntry) = .empty;
        defer dep_syntax.deinit(alloc);
        try collectNamedUsingDepSyntax(alloc, out.features.items, &dep_syntax);

        try addDepsGroup(alloc, &out.features, &out.dependencies, manifest.dependencies, dep_syntax.items, .Normal, null);
        try addDepsGroup(alloc, &out.features, &out.dependencies, manifest.build_dependencies, dep_syntax.items, .Build, null);
        for (te of manifest.target.entries.items) {
            try addDepsGroup(alloc, &out.features, &out.dependencies, te.value.dependencies, dep_syntax.items, .Normal, te.key);
            try addDepsGroup(alloc, &out.features, &out.dependencies, te.value.build_dependencies, dep_syntax.items, .Build, te.key);
        }
        try addDepsGroup(alloc, &out.features, &out.dependencies, manifest.dev_dependencies, dep_syntax.items, .Dev, null);
        for (te of manifest.target.entries.items) {
            try addDepsGroup(alloc, &out.features, &out.dependencies, te.value.dev_dependencies, dep_syntax.items, .Dev, te.key);
        }

        if (pkg := manifest.package) try setRequiredByBins(alloc, &out.features, manifest.bin.items, pkg.name);
        removeRedundantDepActionFeatures(alloc, &out.features, out.dependencies.items);
        try setEnabledBy(alloc, &out.features);

        if (!_.keep_hidden) {
            try removeHiddenFeatures(alloc, &out.features, &out.hidden_features);
            out.removed_hidden_features = out.hidden_features.items.len > 0;
        }
        for (*f of out.features.items) { f.sortInternal(); }
        return out;
    }
}

fn parseSingleFeature(alloc: std.mem.Allocator, feature_key: []const u8, actions: []const []const u8): !Feature {
    let feat = try Feature.init(alloc, feature_key, true);
    errdefer feat.deinit(alloc);
    let count: usize = 0;
    for (raw_action of actions) {
        if (count >= MAX_ITEMS) break;
        count += 1;
        const tok = DepFeature.parseToken(raw_action);
        if (tok.is_dep_only || tok.feature_name != null) {
            try feat.mergeDepAction(alloc, tok.dep_key, tok.is_conditional, tok.is_dep_only, tok.feature_name);
        } else {
            * = try feat.enables_features.pushUnique(alloc, tok.dep_key);
        }
    }
    return feat;
}

fn collectNamedUsingDepSyntax(alloc: std.mem.Allocator, features: []const Feature, out: *std.ArrayList(DepSyntaxEntry)): ! {
    for (f of features) { try out.append(alloc, DepSyntaxEntry { key: f.key, uses_dep_syntax: false }); }
    for (f of features) {
        for (act of f.enables_deps.items) {
            let found = false;
            for (*e of out.items) {
                if (std.mem.eql(u8, e.key, act.dep_key)) {
                    if (act.is_dep_only) e.uses_dep_syntax = true;
                    found = true;
                    break;
                }
            }
            if (!found) try out.append(alloc, DepSyntaxEntry { key: act.dep_key, uses_dep_syntax: act.is_dep_only });
        }
    }
}

fn addDepsGroup(
    alloc: std.mem.Allocator,
    features: *std.ArrayList(Feature),
    deps_for_features: *std.ArrayList(FeatureDependency),
    crate_deps: DepsSet,
    dep_syntax: []const DepSyntaxEntry,
    dep_kind: DepKind,
    only_for_target: ([]const u8)?,
): ! {
    let count: usize = 0;
    for (de of crate_deps.entries.items) {
        if (count >= MAX_ITEMS) break;
        count += 1;
        const key = de.key;
        const is_opt = de.value.optional();
        const syntax_flag = findDepSyntaxFlag(dep_syntax, key);
        const existing_dep = findDepPtrMut(deps_for_features, key);
        if (!is_opt && syntax_flag == null && existing_dep == null) continue;

        let target_dep_ptr: *FeatureDependency = undefined;
        if (ex := existing_dep) {
            target_dep_ptr = ex;
        } else {
            const k_dup = try unsafe { alloc.dupe(u8, key) };
            errdefer { unsafe { alloc.free(k_dup); } }
            const c_dup = try unsafe { alloc.dupe(u8, de.value.package() ?? key) };
            errdefer { unsafe { alloc.free(c_dup); } }
            try deps_for_features.append(alloc, FeatureDependency { key: k_dup, crate_name: c_dup, targets: .empty });
            target_dep_ptr = &deps_for_features.items[deps_for_features.items.len - 1];
        }

        let t_dup: ([]const u8)? = null;
        if (t := only_for_target) t_dup = try unsafe { alloc.dupe(u8, t) };
        const tk = TargetKey { kind: dep_kind, target: t_dup };
        let has_tk = false;
        for (existing_t of target_dep_ptr.targets.items) {
            if (existing_t.target_key.eql(tk)) { has_tk = true; break; }
        }
        if (has_tk) {
            if (td := t_dup) unsafe { alloc.free(td); }
        } else {
            try target_dep_ptr.targets.append(alloc, FeatureDepTarget { target_key: tk, dep: try de.value.clone(alloc) });
        }

        const suppressed_by_dep = syntax_flag ?? false;
        if (is_opt && !suppressed_by_dep && findFeaturePtrMut(features, key) == null) {
            let imp = try Feature.init(alloc, key, false);
            errdefer imp.deinit(alloc);
            try imp.mergeDepAction(alloc, key, false, false, null);
            try features.append(alloc, imp);
        }
    }
}

fn setRequiredByBins(alloc: std.mem.Allocator, features: *std.ArrayList(Feature), bins: []const Product, package_name: []const u8): ! {
    for (b of bins) {
        const bin_name = b.name ?? package_name;
        for (req_f of b.required_features.slice()) {
            if (fp := findFeaturePtrMut(features, req_f)) try fp.required_by_bins.push(alloc, bin_name);
        }
    }
}

fn removeRedundantDepActionFeatures(alloc: std.mem.Allocator, features: *std.ArrayList(Feature), dependencies: []const FeatureDependency) {
    for (*f of features.items) {
        for (*act of f.enables_deps.items) {
            if (act.dep_features.isEmpty()) continue;
            let det_opt: Dependency? = null;
            for (d of dependencies) {
                if (std.mem.eql(u8, d.key, act.dep_key)) { det_opt = d.dep(); break; }
            }
            if (dep_val := det_opt) {
                if (det := dep_val.detail()) {
                    let i: usize = 0;
                    while (i < act.dep_features.items.items.len) {
                        const df = act.dep_features.items.items[i];
                        if ((det.default_features && std.mem.eql(u8, df, "default")) || det.features.contains(df)) {
                            const removed = act.dep_features.items.orderedRemove(i);
                            if (removed.len > 0) unsafe { alloc.free(removed); }
                        } else {
                            i += 1;
                        }
                    }
                }
            }
        }
    }
}

fn setEnabledBy(alloc: std.mem.Allocator, features: *std.ArrayList(Feature)): ! {
    let edges: std.ArrayList(FeatureEdge) = .empty;
    defer edges.deinit(alloc);
    for (f of features.items) {
        for (child_k of f.enables_features.slice()) {
            if (!std.mem.eql(u8, child_k, f.key)) try edges.append(alloc, FeatureEdge { target: child_k, parent: f.key });
        }
        for (act of f.enables_deps.items) {
            if (!act.is_conditional && !act.is_dep_only && !std.mem.eql(u8, act.dep_key, f.key)) {
                try edges.append(alloc, FeatureEdge { target: act.dep_key, parent: f.key });
            }
        }
    }
    for (edge of edges.items) {
        if (fp := findFeaturePtrMut(features, edge.target)) * = try fp.enabled_by.pushUnique(alloc, edge.parent);
    }
}

fn removeHiddenFeatures(alloc: std.mem.Allocator, features: *std.ArrayList(Feature), hidden_redirects: *std.ArrayList(HiddenFeatureRedirect)): ! {
    let to_remove = StringList.init();
    defer to_remove.deinit(alloc);
    for (f of features.items) {
        if (f.key.len > 0 && f.key[0] == '_') * = try to_remove.pushUnique(alloc, f.key);
    }
    if (to_remove.isEmpty()) return;
    to_remove.sortLex();

    for (rem_key of to_remove.slice()) {
        let found_idx: usize? = null;
        for (i of 0..features.items.len) {
            if (std.mem.eql(u8, features.items[i].key, rem_key)) { found_idx = @intCast(i); break; }
        }
        const idx = found_idx ?? continue;
        let janky = features.orderedRemove(idx);
        defer janky.deinit(alloc);

        for (parent_key of janky.enabled_by.slice()) {
            if (parent := findFeaturePtrMut(features, parent_key)) {
                * = parent.enabled_by.remove(alloc, janky.key);
                try parent.enables_features.appendUniqueFrom(alloc, janky.enables_features);
                * = parent.enables_features.remove(alloc, janky.key);
                for (ja of janky.enables_deps.items) {
                    if (existing := parent.getDepActionPtr(ja.dep_key)) {
                        if (!ja.is_conditional) existing.is_conditional = false;
                        if (ja.is_dep_only) existing.is_dep_only = true;
                        try existing.dep_features.appendUniqueFrom(alloc, ja.dep_features);
                    } else {
                        try parent.enables_deps.append(alloc, try ja.clone(alloc));
                    }
                }
            }
        }
        for (child_key of janky.enables_features.slice()) {
            if (child := findFeaturePtrMut(features, child_key)) {
                try child.enabled_by.appendUniqueFrom(alloc, janky.enabled_by);
                * = child.enabled_by.remove(alloc, janky.key);
                let bin_count: usize = 0;
                for (bin_name of janky.required_by_bins.slice()) {
                    if (bin_count >= 10) break;
                    bin_count += 1;
                    * = try child.required_by_bins.pushUnique(alloc, bin_name);
                }
            }
        }
        for (ja of janky.enables_deps.items) {
            if (!ja.is_dep_only && !janky.enables_features.contains(ja.dep_key)) {
                if (dep_feat := findFeaturePtrMut(features, ja.dep_key)) {
                    try dep_feat.enabled_by.appendUniqueFrom(alloc, janky.enabled_by);
                    * = dep_feat.enabled_by.remove(alloc, janky.key);
                }
            }
        }
        const hk_dup = try unsafe { alloc.dupe(u8, janky.key) };
        errdefer { unsafe { alloc.free(hk_dup); } }
        try hidden_redirects.append(alloc, HiddenFeatureRedirect {
            hidden_key: hk_dup,
            replacements: try janky.enables_features.clone(alloc),
        });
    }
}
