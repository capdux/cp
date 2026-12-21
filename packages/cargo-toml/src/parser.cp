// Cargo.toml parser, workspace inheritance & auto-discovery engine
// 1:1 port of crates.io/cargo_toml@1.0.1 src/cargo_toml.rs

const std = @import("std");
import { TomlParser, TomlTable, TomlValue } from "cap:toml";
import { CargoTomlError } from "./error.cp";
import {
    Inheritable,
    checkWorkspaceInheritedTable,
    inheritOwnedString,
    maybeInheritOwnedString,
} from "./inheritable.cp";
import {
    StringList,
    RawValue,
    RawValueMap,
    Edition,
    Resolver,
    Publish,
    OptionalFile,
    DebugSetting,
    StripSetting,
    LtoSetting,
    Profile,
    Profiles,
    MaintenanceStatus,
    Badge,
    Badges,
    LintLevel,
    Lint,
    LintSet,
    LintGroups,
    Product,
    InheritedDependencyDetail,
    DependencyDetail,
    Dependency,
    DepsSet,
    Target,
    TargetDepsSet,
    FeatureSet,
    PatchSet,
    PackageTemplate,
    Workspace,
    Package,
    Manifest,
} from "./types.cp";
import {
    AbstractFilesystem,
    FsFilesystem,
    FileNameSet,
    joinPath,
    parentPath,
    fileNameOf,
} from "./afs.cp";

// ============================================================================
// Low-Level TOML Extraction Helpers
// ============================================================================

fn dupeStrVal(alloc: std.mem.Allocator, val: TomlValue): ![]const u8 {
    const s = val.asString() ?? return CargoTomlError.InvalidField;
    return try unsafe { alloc.dupe(u8, s) };
}

fn parseStringList(alloc: std.mem.Allocator, val: TomlValue): !StringList {
    if (val.kind != .Array) return CargoTomlError.InvalidField;
    let out = StringList.init();
    errdefer out.deinit(alloc);
    for (item of val.arr_val.items.items) {
        const s = item.asString() ?? return CargoTomlError.InvalidField;
        try out.push(alloc, s);
    }
    return out;
}

fn parseRawValueMap(alloc: std.mem.Allocator, tbl: TomlTable): !RawValueMap {
    let out = RawValueMap.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        try out.put(alloc, entry.key, try RawValue.fromTomlValue(alloc, entry.value));
    }
    return out;
}

fn parseOptionalFile(alloc: std.mem.Allocator, val: TomlValue): !OptionalFile {
    return switch (val.kind) {
        .Boolean => OptionalFile.fromFlag(val.bool_val),
        .String => try OptionalFile.fromPath(alloc, val.str_val),
        else => CargoTomlError.InvalidField,
    };
}

fn parsePublish(alloc: std.mem.Allocator, val: TomlValue): !Publish {
    return switch (val.kind) {
        .Boolean => Publish.fromFlag(val.bool_val),
        .Array => Publish.fromRegistries(try parseStringList(alloc, val)),
        else => CargoTomlError.InvalidField,
    };
}

fn parseInheritableString(alloc: std.mem.Allocator, val: TomlValue): !Inheritable<[]const u8> {
    if (try checkWorkspaceInheritedTable(val)) return Inheritable<[]const u8>.inherited();
    return Inheritable<[]const u8>.setVal(try dupeStrVal(alloc, val));
}

fn parseInheritableStringList(alloc: std.mem.Allocator, val: TomlValue): !Inheritable<StringList> {
    if (try checkWorkspaceInheritedTable(val)) return Inheritable<StringList>.inherited();
    return Inheritable<StringList>.setVal(try parseStringList(alloc, val));
}

fn parseInheritableEdition(val: TomlValue): !Inheritable<Edition> {
    if (try checkWorkspaceInheritedTable(val)) return Inheritable<Edition>.inherited();
    const s = val.asString() ?? return CargoTomlError.InvalidField;
    return Inheritable<Edition>.setVal(try Edition.fromStr(s));
}

fn parseInheritablePublish(alloc: std.mem.Allocator, val: TomlValue): !Inheritable<Publish> {
    if (try checkWorkspaceInheritedTable(val)) return Inheritable<Publish>.inherited();
    return Inheritable<Publish>.setVal(try parsePublish(alloc, val));
}

fn parseInheritableOptionalFile(alloc: std.mem.Allocator, val: TomlValue): !Inheritable<OptionalFile> {
    if (try checkWorkspaceInheritedTable(val)) return Inheritable<OptionalFile>.inherited();
    return Inheritable<OptionalFile>.setVal(try parseOptionalFile(alloc, val));
}

// ============================================================================
// Section Parsers
// ============================================================================

fn parseDependency(alloc: std.mem.Allocator, val: TomlValue): !Dependency {
    if (val.kind == .String) return try Dependency.fromSimple(alloc, val.str_val);
    if (val.kind != .Table) return CargoTomlError.InvalidField;
    const tbl = val.table_val;

    if (ws_val := tbl.get("workspace")) {
        const ws_bool = ws_val.asBool() ?? return CargoTomlError.InvalidField;
        if (!ws_bool) return CargoTomlError.InvalidField;
        let inh = InheritedDependencyDetail.init();
        errdefer inh.deinit(alloc);
        inh.workspace = true;
        if (opt_v := tbl.get("optional")) { inh.optional = opt_v.asBool() ?? return CargoTomlError.InvalidField; }
        if (df_v := tbl.get("default-features")) { inh.default_features = df_v.asBool() ?? return CargoTomlError.InvalidField; }
        else if (df_v2 := tbl.get("default_features")) { inh.default_features = df_v2.asBool() ?? return CargoTomlError.InvalidField; }
        if (feat_v := tbl.get("features")) { inh.features = try parseStringList(alloc, feat_v); }
        return Dependency.fromInherited(inh);
    }

    let det = DependencyDetail.initDefault();
    errdefer det.deinit(alloc);

    for (entry of tbl.entries.items) {
        const k = entry.key;
        const v = entry.value;
        if (std.mem.eql(u8, k, "version")) { det.version = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "package")) { det.package = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "registry")) { det.registry = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "registry-index")) { det.registry_index = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "path")) { det.path = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "git")) { det.git = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "branch")) { det.branch = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "tag")) { det.tag = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "rev")) { det.rev = try dupeStrVal(alloc, v); }
        else if (std.mem.eql(u8, k, "features")) { det.features.deinit(alloc); det.features = try parseStringList(alloc, v); }
        else if (std.mem.eql(u8, k, "optional")) { det.optional = v.asBool() ?? return CargoTomlError.InvalidField; }
        else if (std.mem.eql(u8, k, "default-features") || std.mem.eql(u8, k, "default_features")) {
            det.default_features = v.asBool() ?? return CargoTomlError.InvalidField;
        } else {
            try det.unstable.put(alloc, k, try RawValue.fromTomlValue(alloc, v));
        }
    }
    return Dependency.fromDetailed(det);
}

fn parseDepsSet(alloc: std.mem.Allocator, tbl: TomlTable): !DepsSet {
    let out = DepsSet.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        try out.put(alloc, entry.key, try parseDependency(alloc, entry.value));
    }
    return out;
}

fn parseTargetDepsSet(alloc: std.mem.Allocator, tbl: TomlTable): !TargetDepsSet {
    let out = TargetDepsSet.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        const sub = entry.value.asTable() ?? return CargoTomlError.InvalidField;
        let tgt = Target.init();
        errdefer tgt.deinit(alloc);
        if (d := sub.get("dependencies")) { tgt.dependencies = try parseDepsSet(alloc, d.asTable() ?? return CargoTomlError.InvalidField); }
        if (d := sub.get("dev-dependencies")) { tgt.dev_dependencies = try parseDepsSet(alloc, d.asTable() ?? return CargoTomlError.InvalidField); }
        if (d := sub.get("build-dependencies")) { tgt.build_dependencies = try parseDepsSet(alloc, d.asTable() ?? return CargoTomlError.InvalidField); }
        try out.put(alloc, entry.key, tgt);
    }
    return out;
}

fn parseFeatureSet(alloc: std.mem.Allocator, tbl: TomlTable): !FeatureSet {
    let out = FeatureSet.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        if (entry.value.kind == .Array) {
            try out.put(alloc, entry.key, try parseStringList(alloc, entry.value));
        } else if (entry.value.kind == .Table) {
            let list = StringList.init();
            if (en := entry.value.table_val.get("enables")) { list = try parseStringList(alloc, en); }
            try out.put(alloc, entry.key, list);
        } else {
            return CargoTomlError.InvalidField;
        }
    }
    return out;
}

fn parsePatchSet(alloc: std.mem.Allocator, tbl: TomlTable): !PatchSet {
    let out = PatchSet.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        const sub = entry.value.asTable() ?? return CargoTomlError.InvalidField;
        try out.put(alloc, entry.key, try parseDepsSet(alloc, sub));
    }
    return out;
}

fn parseProduct(alloc: std.mem.Allocator, tbl: TomlTable): !Product {
    let prod = Product.initDefault();
    errdefer prod.deinit(alloc);
    if (v := tbl.get("path")) { prod.path = try dupeStrVal(alloc, v); }
    if (v := tbl.get("name")) { prod.name = try dupeStrVal(alloc, v); }
    if (v := tbl.get("test")) { prod.test_enabled = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("doctest")) { prod.doctest = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("bench")) { prod.bench = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("doc")) { prod.doc = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("plugin")) { prod.plugin = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("proc-macro")) { prod.proc_macro = v.asBool() ?? return CargoTomlError.InvalidField; }
    else if (v2 := tbl.get("proc_macro")) { prod.proc_macro = v2.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("harness")) { prod.harness = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("edition")) { prod.edition = try Edition.fromStr(v.asString() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("crate-type")) { prod.crate_type.deinit(alloc); prod.crate_type = try parseStringList(alloc, v); }
    if (v := tbl.get("required-features")) { prod.required_features.deinit(alloc); prod.required_features = try parseStringList(alloc, v); }
    return prod;
}

fn parseProductArray(alloc: std.mem.Allocator, val: TomlValue): !std.ArrayList(Product) {
    if (val.kind != .Array) return CargoTomlError.InvalidField;
    let out: std.ArrayList(Product) = .empty;
    errdefer { for (*p of out.items) { p.deinit(alloc); } out.deinit(alloc); }
    for (item of val.arr_val.items.items) {
        try out.append(alloc, try parseProduct(alloc, item.asTable() ?? return CargoTomlError.InvalidField));
    }
    return out;
}

fn parseProfile(alloc: std.mem.Allocator, tbl: TomlTable): !Profile {
    let prof = Profile.init();
    errdefer prof.deinit(alloc);
    if (v := tbl.get("opt-level")) { prof.opt_level = try RawValue.fromTomlValue(alloc, v); }
    if (v := tbl.get("debug")) { prof.debug = try DebugSetting.fromTomlValue(v); }
    if (v := tbl.get("split-debuginfo")) { prof.split_debuginfo = try dupeStrVal(alloc, v); }
    if (v := tbl.get("rpath")) { prof.rpath = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("lto")) { prof.lto = try LtoSetting.fromTomlValue(v); }
    if (v := tbl.get("debug-assertions")) { prof.debug_assertions = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("codegen-units")) {
        const n = v.asInt() ?? return CargoTomlError.InvalidField;
        if (n < 0 || n > 65535) return CargoTomlError.InvalidField;
        prof.codegen_units = @intCast(n);
    }
    if (v := tbl.get("panic")) { prof.panic = try dupeStrVal(alloc, v); }
    if (v := tbl.get("incremental")) { prof.incremental = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("overflow-checks")) { prof.overflow_checks = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("strip")) { prof.strip = try StripSetting.fromTomlValue(v); }
    if (v := tbl.get("package")) { if (pt := v.asTable()) { prof.package = try parseRawValueMap(alloc, pt); } }
    if (v := tbl.get("build-override")) { prof.build_override = try RawValue.fromTomlValue(alloc, v); }
    if (v := tbl.get("inherits")) { prof.inherits = try dupeStrVal(alloc, v); }
    return prof;
}

fn parseProfiles(alloc: std.mem.Allocator, tbl: TomlTable): !Profiles {
    let out = Profiles.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        const prof = try parseProfile(alloc, entry.value.asTable() ?? return CargoTomlError.InvalidField);
        if (std.mem.eql(u8, entry.key, "release")) { out.release = prof; }
        else if (std.mem.eql(u8, entry.key, "dev")) { out.dev = prof; }
        else if (std.mem.eql(u8, entry.key, "test")) { out.test_profile = prof; }
        else if (std.mem.eql(u8, entry.key, "bench")) { out.bench = prof; }
        else if (std.mem.eql(u8, entry.key, "doc")) { out.doc = prof; }
        else { try out.putCustom(alloc, entry.key, prof); }
    }
    return out;
}

fn parseBadge(alloc: std.mem.Allocator, val: TomlValue): !Badge? {
    const tbl = val.asTable() ?? return null;
    const repo_v = tbl.get("repository") ?? return null;
    const repo_s = repo_v.asString() ?? return null;
    let b = Badge { repository: try unsafe { alloc.dupe(u8, repo_s) }, branch: "master", owned_branch: false };
    errdefer b.deinit(alloc);
    if (v := tbl.get("branch")) { if (s := v.asString()) { b.branch = try unsafe { alloc.dupe(u8, s) }; b.owned_branch = true; } }
    if (v := tbl.get("service")) { if (s := v.asString()) { b.service = try unsafe { alloc.dupe(u8, s) }; } }
    if (v := tbl.get("id")) { if (s := v.asString()) { b.id = try unsafe { alloc.dupe(u8, s) }; } }
    if (v := tbl.get("project-name")) { if (s := v.asString()) { b.project_name = try unsafe { alloc.dupe(u8, s) }; } }
    return b;
}

fn parseBadges(alloc: std.mem.Allocator, tbl: TomlTable): !Badges {
    let out = Badges.init();
    errdefer out.deinit(alloc);
    if (v := tbl.get("appveyor")) { out.appveyor = try parseBadge(alloc, v); }
    if (v := tbl.get("circle-ci")) { out.circle_ci = try parseBadge(alloc, v); }
    if (v := tbl.get("gitlab")) { out.gitlab = try parseBadge(alloc, v); }
    if (v := tbl.get("travis-ci")) { out.travis_ci = try parseBadge(alloc, v); }
    if (v := tbl.get("codecov")) { out.codecov = try parseBadge(alloc, v); }
    if (v := tbl.get("coveralls")) { out.coveralls = try parseBadge(alloc, v); }
    if (v := tbl.get("is-it-maintained-issue-resolution")) { out.is_it_maintained_issue_resolution = try parseBadge(alloc, v); }
    if (v := tbl.get("is-it-maintained-open-issues")) { out.is_it_maintained_open_issues = try parseBadge(alloc, v); }
    if (v := tbl.get("maintenance")) {
        if (mt := v.asTable()) {
            if (sv := mt.get("status")) {
                if (s := sv.asString()) { out.maintenance.status = MaintenanceStatus.fromStr(s); }
            }
        }
    }
    return out;
}

fn parseLint(alloc: std.mem.Allocator, val: TomlValue): !Lint {
    if (s := val.asString()) return Lint.simple(try LintLevel.fromStr(s));
    const tbl = val.asTable() ?? return CargoTomlError.InvalidField;
    const lvl_v = tbl.get("level") ?? return CargoTomlError.InvalidField;
    let lint = Lint { level: try LintLevel.fromStr(lvl_v.asString() ?? return CargoTomlError.InvalidField) };
    errdefer lint.deinit(alloc);
    for (entry of tbl.entries.items) {
        if (std.mem.eql(u8, entry.key, "level")) continue;
        if (std.mem.eql(u8, entry.key, "priority")) {
            const p = entry.value.asInt() ?? return CargoTomlError.InvalidField;
            if (p < -128 || p > 127) return CargoTomlError.InvalidField;
            lint.priority = @intCast(p);
        } else {
            try lint.config.put(alloc, entry.key, try RawValue.fromTomlValue(alloc, entry.value));
        }
    }
    return lint;
}

fn parseLintGroups(alloc: std.mem.Allocator, tbl: TomlTable): !LintGroups {
    let out = LintGroups.init();
    errdefer out.deinit(alloc);
    for (entry of tbl.entries.items) {
        const sub = entry.value.asTable() ?? return CargoTomlError.InvalidField;
        let set = LintSet.init();
        errdefer set.deinit(alloc);
        for (le of sub.entries.items) { try set.put(alloc, le.key, try parseLint(alloc, le.value)); }
        try out.put(alloc, entry.key, set);
    }
    return out;
}

fn parsePackageTemplate(alloc: std.mem.Allocator, tbl: TomlTable): !PackageTemplate {
    let tmpl = PackageTemplate.init();
    errdefer tmpl.deinit(alloc);
    if (v := tbl.get("authors")) { tmpl.authors = try parseStringList(alloc, v); }
    if (v := tbl.get("categories")) { tmpl.categories = try parseStringList(alloc, v); }
    if (v := tbl.get("description")) { tmpl.description = try dupeStrVal(alloc, v); }
    if (v := tbl.get("documentation")) { tmpl.documentation = try dupeStrVal(alloc, v); }
    if (v := tbl.get("edition")) { tmpl.edition = try Edition.fromStr(v.asString() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("exclude")) { tmpl.exclude = try parseStringList(alloc, v); }
    if (v := tbl.get("homepage")) { tmpl.homepage = try dupeStrVal(alloc, v); }
    if (v := tbl.get("include")) { tmpl.include = try parseStringList(alloc, v); }
    if (v := tbl.get("keywords")) { tmpl.keywords = try parseStringList(alloc, v); }
    if (v := tbl.get("license")) { tmpl.license = try dupeStrVal(alloc, v); }
    if (v := tbl.get("license-file")) { tmpl.license_file = try dupeStrVal(alloc, v); }
    if (v := tbl.get("publish")) { tmpl.publish.deinit(alloc); tmpl.publish = try parsePublish(alloc, v); }
    if (v := tbl.get("readme")) { tmpl.readme.deinit(alloc); tmpl.readme = try parseOptionalFile(alloc, v); }
    if (v := tbl.get("repository")) { tmpl.repository = try dupeStrVal(alloc, v); }
    if (v := tbl.get("rust-version")) { tmpl.rust_version = try dupeStrVal(alloc, v); }
    if (v := tbl.get("version")) { tmpl.version = try dupeStrVal(alloc, v); }
    return tmpl;
}

fn parseWorkspace(alloc: std.mem.Allocator, tbl: TomlTable): !Workspace {
    let ws = Workspace.init();
    errdefer ws.deinit(alloc);
    if (v := tbl.get("members")) { ws.members.deinit(alloc); ws.members = try parseStringList(alloc, v); }
    if (v := tbl.get("default-members")) { ws.default_members.deinit(alloc); ws.default_members = try parseStringList(alloc, v); }
    if (v := tbl.get("exclude")) { ws.exclude.deinit(alloc); ws.exclude = try parseStringList(alloc, v); }
    if (v := tbl.get("resolver")) { ws.resolver = try Resolver.fromStr(v.asString() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("package")) { ws.package = try parsePackageTemplate(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("dependencies")) { ws.dependencies = try parseDepsSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("lints")) { ws.lints = try parseLintGroups(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("metadata")) { if (mt := v.asTable()) { ws.metadata = try parseRawValueMap(alloc, mt); } }
    return ws;
}

fn parsePackage(alloc: std.mem.Allocator, tbl: TomlTable): !Package {
    const name_v = tbl.get("name") ?? return CargoTomlError.InvalidField;
    let pkg = Package {
        name: try dupeStrVal(alloc, name_v),
        version: Inheritable<[]const u8>.setVal(try unsafe { alloc.dupe(u8, "0.0.0") }),
        edition: Inheritable<Edition>.setVal(.E2015),
    };
    errdefer pkg.deinit(alloc);

    let explicit_publish = false;
    let version_defaulted = true;

    if (v := tbl.get("version")) {
        version_defaulted = false;
        const next_ver = try parseInheritableString(alloc, v);
        if (pkg.version.isSet()) { if (old := pkg.version.value) unsafe { alloc.free(old); } }
        pkg.version = next_ver;
    }
    if (v := tbl.get("edition")) { pkg.edition = try parseInheritableEdition(v); }
    if (v := tbl.get("rust-version")) { pkg.rust_version = try parseInheritableString(alloc, v); }
    if (v := tbl.get("build")) { pkg.build = try parseOptionalFile(alloc, v); }
    if (v := tbl.get("workspace")) { pkg.workspace = try dupeStrVal(alloc, v); }
    if (v := tbl.get("authors")) { const next_a = try parseInheritableStringList(alloc, v); if (pkg.authors.isSet()) pkg.authors.value.?.deinit(alloc); pkg.authors = next_a; }
    if (v := tbl.get("links")) { pkg.links = try dupeStrVal(alloc, v); }
    if (v := tbl.get("description")) { pkg.description = try parseInheritableString(alloc, v); }
    if (v := tbl.get("homepage")) { pkg.homepage = try parseInheritableString(alloc, v); }
    if (v := tbl.get("documentation")) { pkg.documentation = try parseInheritableString(alloc, v); }
    if (v := tbl.get("readme")) { if (pkg.readme.isSet()) pkg.readme.value.?.deinit(alloc); pkg.readme = try parseInheritableOptionalFile(alloc, v); }
    if (v := tbl.get("keywords")) { if (pkg.keywords.isSet()) pkg.keywords.value.?.deinit(alloc); pkg.keywords = try parseInheritableStringList(alloc, v); }
    if (v := tbl.get("categories")) { if (pkg.categories.isSet()) pkg.categories.value.?.deinit(alloc); pkg.categories = try parseInheritableStringList(alloc, v); }
    if (v := tbl.get("exclude")) { if (pkg.exclude.isSet()) pkg.exclude.value.?.deinit(alloc); pkg.exclude = try parseInheritableStringList(alloc, v); }
    if (v := tbl.get("include")) { if (pkg.include.isSet()) pkg.include.value.?.deinit(alloc); pkg.include = try parseInheritableStringList(alloc, v); }
    if (v := tbl.get("license")) { pkg.license = try parseInheritableString(alloc, v); }
    if (v := tbl.get("license-file")) { pkg.license_file = try parseInheritableString(alloc, v); }
    if (v := tbl.get("repository")) { pkg.repository = try parseInheritableString(alloc, v); }
    if (v := tbl.get("default-run")) { pkg.default_run = try dupeStrVal(alloc, v); }
    if (v := tbl.get("autolib")) { pkg.autolib = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("autobins")) { pkg.autobins = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("autoexamples")) { pkg.autoexamples = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("autotests")) { pkg.autotests = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("autobenches")) { pkg.autobenches = v.asBool() ?? return CargoTomlError.InvalidField; }
    if (v := tbl.get("publish")) {
        explicit_publish = true;
        const next_p = try parseInheritablePublish(alloc, v);
        if (pkg.publish.isSet()) pkg.publish.value.?.deinit(alloc);
        pkg.publish = next_p;
    }
    if (v := tbl.get("resolver")) { pkg.resolver = try Resolver.fromStr(v.asString() ?? return CargoTomlError.InvalidField); }
    if (v := tbl.get("metadata")) { if (mt := v.asTable()) { pkg.metadata = try parseRawValueMap(alloc, mt); } }

    // Cargo rule: missing version (0.0.0) defaults `publish` to `false`
    if (version_defaulted && !explicit_publish && pkg.version.isSet()) {
        if (ver := pkg.version.value) {
            if (std.mem.eql(u8, ver, "0.0.0") && pkg.publish.isSet() && pkg.publish.value.?.isDefault()) {
                pkg.publish.value.?.deinit(alloc);
                pkg.publish.set(Publish.fromFlag(false));
            }
        }
    }
    return pkg;
}

// ============================================================================
// Public Entry Points
// ============================================================================

/// Parse a `Cargo.toml` UTF-8 string into an uncompleted `Manifest`.
pub fn parseManifest(alloc: std.mem.Allocator, content: []const u8): !Manifest {
    let doc = TomlParser.parse(alloc, content) catch return CargoTomlError.Parse;
    defer doc.deinit();

    const root = doc.asTable();
    let manifest = Manifest.init();
    errdefer manifest.deinit(alloc);

    if (v := root.get("package")) { manifest.package = try parsePackage(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("workspace")) { manifest.workspace = try parseWorkspace(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("dependencies")) { manifest.dependencies = try parseDepsSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("dev-dependencies")) { manifest.dev_dependencies = try parseDepsSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("build-dependencies")) { manifest.build_dependencies = try parseDepsSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("target")) { manifest.target = try parseTargetDepsSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("features")) { manifest.features = try parseFeatureSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("replace")) { manifest.replace = try parseDepsSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("patch")) { manifest.patch = try parsePatchSet(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("lib")) { manifest.lib = try parseProduct(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("profile")) { manifest.profile = try parseProfiles(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("badges")) { manifest.badges = try parseBadges(alloc, v.asTable() ?? return CargoTomlError.InvalidField); }
    if (v := root.get("bin")) { manifest.bin = try parseProductArray(alloc, v); }
    if (v := root.get("bench")) { manifest.bench = try parseProductArray(alloc, v); }
    if (v := root.get("test")) { manifest.test_products = try parseProductArray(alloc, v); }
    if (v := root.get("example")) { manifest.example = try parseProductArray(alloc, v); }
    if (v := root.get("lints")) {
        if (manifest.lints.isSet()) manifest.lints.value.?.deinit(alloc);
        if (try checkWorkspaceInheritedTable(v)) {
            manifest.lints = Inheritable<LintGroups>.inherited();
        } else {
            manifest.lints = Inheritable<LintGroups>.setVal(try parseLintGroups(alloc, v.asTable() ?? return CargoTomlError.InvalidField));
        }
    }
    return manifest;
}

pub fn fromStr(alloc: std.mem.Allocator, content: []const u8): !Manifest {
    return try parseManifest(alloc, content);
}

pub fn fromSlice(alloc: std.mem.Allocator, bytes: []const u8): !Manifest {
    if (!std.unicode.utf8ValidateSlice(bytes)) return CargoTomlError.InvalidUtf8;
    return try parseManifest(alloc, bytes);
}

pub fn fromPath(alloc: std.mem.Allocator, cargo_toml_path: []const u8): !Manifest {
    return try fromPathWithMetadata(alloc, cargo_toml_path);
}

pub fn fromPathWithMetadata(alloc: std.mem.Allocator, cargo_toml_path: []const u8): !Manifest {
    const fs = FsFilesystem.init(".");
    const bytes = try fs.readFile(alloc, cargo_toml_path);
    defer { unsafe { alloc.free(bytes); } }
    let manifest = try fromSlice(alloc, bytes);
    errdefer manifest.deinit(alloc);
    try completeFromPath(alloc, &manifest, cargo_toml_path);
    return manifest;
}

// ============================================================================
// Workspace Inheritance & Auto-Discovery Completion
// ============================================================================

fn inheritStringListField(alloc: std.mem.Allocator, target: *Inheritable<StringList>, ws_val: StringList?): ! {
    if (target.isInherited()) {
        if (src := ws_val) target.set(try src.clone(alloc));
    }
}

fn inheritDepsSet(alloc: std.mem.Allocator, deps_to_inherit: *DepsSet, ws_opt: Workspace?, workspace_base_path: []const u8): ! {
    for (*entry of deps_to_inherit.entries.items) {
        if (entry.value.kind != .Inherited) continue;
        const ws = ws_opt ?? return CargoTomlError.WorkspaceIntegrity;
        const tmpl = ws.dependencies.get(entry.key) ?? return CargoTomlError.WorkspaceIntegrity;

        let overrides = try entry.value.inherited_detail.clone(alloc);
        defer overrides.deinit(alloc);
        let resolved = try tmpl.clone(alloc);
        errdefer resolved.deinit(alloc);

        if (overrides.optional) {
            let det_ptr = try resolved.tryDetailMut(alloc);
            det_ptr.optional = true;
        }
        if (df := overrides.default_features) {
            let det_ptr = try resolved.tryDetailMut(alloc);
            det_ptr.default_features = df;
        }
        if (!overrides.features.isEmpty()) {
            let det_ptr = try resolved.tryDetailMut(alloc);
            try det_ptr.features.appendFrom(alloc, overrides.features);
        }
        if (resolved.kind == .Detailed) {
            resolved.detailed.inherited = true;
            if (rel_p := resolved.detailed.path) {
                const joined = try joinPath(alloc, workspace_base_path, rel_p);
                unsafe { alloc.free(rel_p); }
                resolved.detailed.path = joined;
            }
        }
        entry.value.deinit(alloc);
        entry.value = resolved;
    }
}

fn inheritPackageProperties(alloc: std.mem.Allocator, pkg: *Package, ws: PackageTemplate, workspace_base_path: []const u8): ! {
    try inheritStringListField(alloc, &pkg.authors, ws.authors);
    try inheritStringListField(alloc, &pkg.categories, ws.categories);
    if (ed := ws.edition) pkg.edition.inherit(ed);
    try inheritStringListField(alloc, &pkg.exclude, ws.exclude);
    try inheritStringListField(alloc, &pkg.include, ws.include);
    try inheritStringListField(alloc, &pkg.keywords, ws.keywords);
    try inheritOwnedString(alloc, &pkg.version, ws.version);
    try maybeInheritOwnedString(alloc, &pkg.description, ws.description);
    try maybeInheritOwnedString(alloc, &pkg.documentation, ws.documentation);
    try maybeInheritOwnedString(alloc, &pkg.homepage, ws.homepage);
    try maybeInheritOwnedString(alloc, &pkg.license, ws.license);
    try maybeInheritOwnedString(alloc, &pkg.repository, ws.repository);
    try maybeInheritOwnedString(alloc, &pkg.rust_version, ws.rust_version);
    if (pkg.publish.isInherited()) pkg.publish.set(try ws.publish.clone(alloc));
    if (pkg.readme.isInherited()) {
        if (ws.readme.kind == .Flag) {
            pkg.readme.set(OptionalFile.fromFlag(ws.readme.flag));
        } else {
            const joined = try joinPath(alloc, workspace_base_path, ws.readme.path);
            defer { unsafe { alloc.free(joined); } }
            pkg.readme.set(try OptionalFile.fromPath(alloc, joined));
        }
    }
    if (pkg.license_file != null && pkg.license_file.?.isInherited()) {
        if (ws_lf := ws.license_file) {
            pkg.license_file.?.set(try joinPath(alloc, workspace_base_path, ws_lf));
        }
    }
}

/// Apply workspace inheritance from `ws_opt` (at `workspace_base_path_in`) into `manifest`.
pub fn inheritWorkspace(alloc: std.mem.Allocator, manifest: *Manifest, ws_opt: Workspace?, workspace_base_path_in: []const u8): ! {
    let base_path = workspace_base_path_in;
    if (fname := fileNameOf(base_path)) {
        if (std.mem.eql(u8, fname, "Cargo.toml")) {
            base_path = parentPath(base_path) ?? return CargoTomlError.Other;
        }
    }
    try inheritDepsSet(alloc, &manifest.dependencies, ws_opt, base_path);
    try inheritDepsSet(alloc, &manifest.build_dependencies, ws_opt, base_path);
    try inheritDepsSet(alloc, &manifest.dev_dependencies, ws_opt, base_path);
    for (*te of manifest.target.entries.items) {
        try inheritDepsSet(alloc, &te.value.dependencies, ws_opt, base_path);
        try inheritDepsSet(alloc, &te.value.build_dependencies, ws_opt, base_path);
        try inheritDepsSet(alloc, &te.value.dev_dependencies, ws_opt, base_path);
    }
    if (ws := ws_opt) {
        if (manifest.lints.isInherited()) manifest.lints.set(try ws.lints.clone(alloc));
    }
    if (manifest.package == null) return;
    if (ws := ws_opt) {
        if (ws_pkg := ws.package) try inheritPackageProperties(alloc, &manifest.package.?, ws_pkg, base_path);
    }
    if (manifest.package.?.needsWorkspaceInheritance()) return CargoTomlError.WorkspaceIntegrity;
}

fn compareProducts(a: Product, b: Product): std.math.Order {
    const ord_name = std.mem.order(u8, a.name ?? "", b.name ?? "");
    if (ord_name != .eq) return ord_name;
    return std.mem.order(u8, a.path ?? "", b.path ?? "");
}

fn sortProducts(products: []Product) {
    if (products.len <= 1) return;
    let i: usize = 1;
    while (i < products.len) : (i += 1) {
        const key = products[i];
        let j: usize = i;
        while (j > 0 && compareProducts(products[j - 1], key) == .gt) : (j -= 1) {
            products[j] = products[j - 1];
        }
        products[j] = key;
    }
}

struct PartialOverrideEntry { name: []const u8, product: Product }

struct AutosetResult {
    fully_overridden: StringList = StringList.init(),
    partial_overridden: std.ArrayList(PartialOverrideEntry) = .empty,

    fn takePartial(*_, name: []const u8): Product? {
        let i: usize = 0;
        while (i < _.partial_overridden.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.partial_overridden.items[i].name, name)) {
                return _.partial_overridden.orderedRemove(i).product;
            }
        }
        return null;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.fully_overridden.deinit(alloc);
        for (*e of _.partial_overridden.items) { e.product.deinit(alloc); }
        _.partial_overridden.deinit(alloc);
    }
}

fn autosetProducts(
    alloc: std.mem.Allocator,
    pkg_edition: Edition,
    out: *std.ArrayList(Product),
    dir: []const u8,
    fs: AbstractFilesystem,
): !AutosetResult {
    let res = AutosetResult {};
    errdefer res.deinit(alloc);

    let kept: std.ArrayList(Product) = .empty;
    errdefer { for (*p of kept.items) { p.deinit(alloc); } kept.deinit(alloc); }

    for (prod of out.items) {
        if (p := prod.path) {
            * = try res.fully_overridden.pushUnique(alloc, p);
            try kept.append(alloc, prod);
        } else if (n := prod.name) {
            try res.partial_overridden.append(alloc, PartialOverrideEntry { name: n, product: prod });
        } else {
            let tmp = prod;
            tmp.deinit(alloc);
        }
    }
    out.clearRetainingCapacity();
    for (p of kept.items) { try out.append(alloc, p); }
    kept.deinit(alloc);

    if (entries := fs.fileNamesIn(alloc, dir) catch null) {
        let entries_mut = entries;
        defer entries_mut.deinit(alloc);
        for (name of entries_mut.slice()) {
            const rel_path = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir, name });
            defer { unsafe { alloc.free(rel_path); } }
            if (std.mem.endsWith(u8, name, ".rs")) {
                if (!res.fully_overridden.contains(rel_path)) {
                    const stem = name[0 .. name.len - 3];
                    if (partial := res.takePartial(stem)) {
                        let p_mut = partial;
                        p_mut.path = try unsafe { alloc.dupe(u8, rel_path) };
                        try out.append(alloc, p_mut);
                    } else {
                        let prod = Product.initDefault();
                        prod.name = try unsafe { alloc.dupe(u8, stem) };
                        prod.path = try unsafe { alloc.dupe(u8, rel_path) };
                        prod.edition = pkg_edition;
                        try out.append(alloc, prod);
                    }
                }
            } else if (sub := fs.fileNamesIn(alloc, rel_path) catch null) {
                let sub_mut = sub;
                defer sub_mut.deinit(alloc);
                if (sub_mut.contains("main.rs")) {
                    const main_rel = try std.fmt.allocPrint(alloc, "{s}/main.rs", .{ rel_path });
                    defer { unsafe { alloc.free(main_rel); } }
                    if (!res.fully_overridden.contains(main_rel)) {
                        if (partial := res.takePartial(name)) {
                            let p_mut = partial;
                            p_mut.path = try unsafe { alloc.dupe(u8, main_rel) };
                            try out.append(alloc, p_mut);
                        } else {
                            let prod = Product.initDefault();
                            prod.name = try unsafe { alloc.dupe(u8, name) };
                            prod.path = try unsafe { alloc.dupe(u8, main_rel) };
                            prod.edition = pkg_edition;
                            try out.append(alloc, prod);
                        }
                    }
                }
            }
        }
    }
    return res;
}

fn replaceDashWithUnderscore(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, s) };
    for (i of 0..out.len) { if (out[i] == '-') out[i] = '_'; }
    return out;
}

fn completeFromFsInner(alloc: std.mem.Allocator, manifest: *Manifest, fs: AbstractFilesystem): ! {
    if (manifest.package == null) return;
    const pkg_edition = try manifest.package.?.edition.get();
    const pkg_name = manifest.package.?.name;

    let src_files = fs.fileNamesIn(alloc, "src") catch FileNameSet.init();
    defer src_files.deinit(alloc);

    const has_lib_path = if (l := manifest.lib) l.path != null else false;
    if (!has_lib_path && (manifest.package.?.autolib || manifest.lib != null) && src_files.contains("lib.rs")) {
        if (manifest.lib == null) manifest.lib = Product.initDefault();
        manifest.lib.?.path = try unsafe { alloc.dupe(u8, "src/lib.rs") };
    }
    if (manifest.lib != null) {
        if (manifest.lib.?.name == null) manifest.lib.?.name = try replaceDashWithUnderscore(alloc, pkg_name);
        if (manifest.lib.?.edition == null) manifest.lib.?.edition = pkg_edition;
        if (manifest.lib.?.crate_type.isEmpty()) try manifest.lib.?.crate_type.push(alloc, "lib");
        manifest.lib.?.required_features.clear(alloc);
    }

    if (manifest.package.?.autobins) {
        let bin_res = try autosetProducts(alloc, pkg_edition, &manifest.bin, "src/bin", fs);
        defer bin_res.deinit(alloc);
        if (src_files.contains("main.rs") && !bin_res.fully_overridden.contains("src/main.rs")) {
            if (partial := bin_res.takePartial(pkg_name)) {
                let p_mut = partial;
                p_mut.path = try unsafe { alloc.dupe(u8, "src/main.rs") };
                try manifest.bin.append(alloc, p_mut);
            } else {
                let prod = Product.initDefault();
                prod.name = try unsafe { alloc.dupe(u8, pkg_name) };
                prod.path = try unsafe { alloc.dupe(u8, "src/main.rs") };
                prod.edition = pkg_edition;
                try manifest.bin.append(alloc, prod);
            }
        }
    }
    sortProducts(manifest.bin.items);

    if (manifest.package.?.autoexamples) {
        let ex_res = try autosetProducts(alloc, pkg_edition, &manifest.example, "examples", fs);
        ex_res.deinit(alloc);
    }
    sortProducts(manifest.example.items);

    if (manifest.package.?.autotests) {
        let t_res = try autosetProducts(alloc, pkg_edition, &manifest.test_products, "tests", fs);
        t_res.deinit(alloc);
    }
    sortProducts(manifest.test_products.items);

    if (manifest.package.?.autobenches) {
        let b_res = try autosetProducts(alloc, pkg_edition, &manifest.bench, "benches", fs);
        b_res.deinit(alloc);
    }
    sortProducts(manifest.bench.items);

    let root_files = fs.fileNamesIn(alloc, "") catch FileNameSet.init();
    defer root_files.deinit(alloc);

    const build_is_auto = if (b := manifest.package.?.build) (b.kind == .Flag && b.flag) else true;
    if (build_is_auto && root_files.contains("build.rs")) {
        if (manifest.package.?.build != null) manifest.package.?.build.?.deinit(alloc);
        manifest.package.?.build = try OptionalFile.fromPath(alloc, "build.rs");
    }

    const cur_readme = try manifest.package.?.readme.get();
    if (cur_readme.kind == .Flag && cur_readme.flag) {
        let found_readme: ([]const u8)? = root_files.get("README.md");
        if (found_readme == null) found_readme = root_files.get("README.txt");
        if (found_readme == null) found_readme = root_files.get("README");
        if (rn := found_readme) {
            manifest.package.?.readme.value.?.deinit(alloc);
            manifest.package.?.readme.set(try OptionalFile.fromPath(alloc, rn));
        }
    }
}

pub fn completeFromAbstractFilesystem(
    alloc: std.mem.Allocator,
    manifest: *Manifest,
    fs: AbstractFilesystem,
    ws_manifest_opt: (*const Manifest)?,
    ws_path_opt: ([]const u8)?,
): ! {
    if (ws_m := ws_manifest_opt) {
        try inheritWorkspace(alloc, manifest, ws_m.workspace, ws_path_opt ?? "");
    } else if (manifest.workspace != null) {
        try inheritWorkspace(alloc, manifest, manifest.workspace, "");
    } else if (manifest.needsWorkspaceInheritance()) {
        const ws_hint: ([]const u8)? = if (p := manifest.package) p.workspace else null;
        let ws_raw = try fs.readRootWorkspaceRaw(alloc, ws_hint);
        defer ws_raw.deinit(alloc);
        let ws_manifest = try fromSlice(alloc, ws_raw.content);
        defer ws_manifest.deinit(alloc);
        if (ws_manifest.workspace == null) return CargoTomlError.WorkspaceIntegrity;
        try inheritWorkspace(alloc, manifest, ws_manifest.workspace, ws_raw.base_path);
    }
    try completeFromFsInner(alloc, manifest, fs);
}

pub fn completeFromPath(alloc: std.mem.Allocator, manifest: *Manifest, cargo_toml_path: []const u8): ! {
    const manifest_dir = parentPath(cargo_toml_path) ?? return CargoTomlError.Other;
    try completeFromAbstractFilesystem(alloc, manifest, AbstractFilesystem.fromOs(FsFilesystem.init(manifest_dir)), null, null);
}

pub fn completeFromPathAndWorkspace(
    alloc: std.mem.Allocator,
    manifest: *Manifest,
    cargo_toml_path: []const u8,
    ws_manifest_opt: (*const Manifest)?,
    ws_path_opt: ([]const u8)?,
): ! {
    const manifest_dir = parentPath(cargo_toml_path) ?? return CargoTomlError.Other;
    try completeFromAbstractFilesystem(alloc, manifest, AbstractFilesystem.fromOs(FsFilesystem.init(manifest_dir)), ws_manifest_opt, ws_path_opt);
}
