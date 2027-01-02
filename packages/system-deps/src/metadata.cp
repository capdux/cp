// Metadata parser for `[package.metadata.system-deps]` in Cargo.toml
// 1:1 port of system-deps/src/metadata.rs (MetaData, Dependency, VersionOverride,
// VersionOverrideBuilder, MetadataError, validate_version, cfg-scoped tables).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlValue, TomlDocument, parseToml } from "./toml_lite.cp";
import { CfgExpression, parseCfgExpr } from "./cfg_eval.cp";
import { BuildInternal } from "./env.cp";

pub struct VersionOverride {
    pub key: []u8;
    pub version: []u8;
    pub feature: ([]u8)?;
    pub optional: bool;
    pub name: ([]u8)?;
    pub fallback_names: ManagedVec<[]u8>;

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, version: []const u8): !VersionOverride {
        return VersionOverride{
            .key = try unsafe { alloc.dupe(u8, key) },
            .version = try unsafe { alloc.dupe(u8, version) },
            .feature = null,
            .optional = false,
            .name = null,
            .fallback_names = ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.version); }
        if (f := _.feature) {
            unsafe { alloc.free(f); }
            _.feature = null;
        }
        if (n := _.name) {
            unsafe { alloc.free(n); }
            _.name = null;
        }
        for (fb of _.fallback_names.items) {
            unsafe { alloc.free(fb); }
        }
        _.fallback_names.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !VersionOverride {
        let out = VersionOverride{
            .key = try unsafe { alloc.dupe(u8, _.key) },
            .version = try unsafe { alloc.dupe(u8, _.version) },
            .feature = if (f := _.feature) try unsafe { alloc.dupe(u8, f) } else null,
            .optional = _.optional,
            .name = if (n := _.name) try unsafe { alloc.dupe(u8, n) } else null,
            .fallback_names = ManagedVec<[]u8>.init(alloc),
        };
        errdefer out.deinit(alloc);
        for (fb of _.fallback_names.items) {
            try out.fallback_names.push(try unsafe { alloc.dupe(u8, fb) });
        }
        return out;
    }
}

pub struct Dependency {
    pub key: []u8;
    pub version: ([]u8)?;
    pub name: ([]u8)?;
    pub fallback_names: ManagedVec<[]u8>;
    pub has_fallback_names: bool;
    pub feature: ([]u8)?;
    pub optional: bool;
    pub build_internal: BuildInternal?;
    pub cfg: CfgExpression?;
    pub version_overrides: ManagedVec<VersionOverride>;

    pub static fn create(alloc: std.mem.Allocator, key: []const u8): !Dependency {
        return Dependency{
            .key = try unsafe { alloc.dupe(u8, key) },
            .version = null,
            .name = null,
            .fallback_names = ManagedVec<[]u8>.init(alloc),
            .has_fallback_names = false,
            .feature = null,
            .optional = false,
            .build_internal = null,
            .cfg = null,
            .version_overrides = ManagedVec<VersionOverride>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        if (v := _.version) {
            unsafe { alloc.free(v); }
            _.version = null;
        }
        if (n := _.name) {
            unsafe { alloc.free(n); }
            _.name = null;
        }
        for (fb of _.fallback_names.items) {
            unsafe { alloc.free(fb); }
        }
        _.fallback_names.deinit();
        if (f := _.feature) {
            unsafe { alloc.free(f); }
            _.feature = null;
        }
        if (*c := _.cfg) {
            c.deinit(alloc);
            _.cfg = null;
        }
        for (*vo of _.version_overrides.items) {
            vo.deinit(alloc);
        }
        _.version_overrides.deinit();
    }

    pub fn libName(): []const u8 {
        if (n := _.name) {
            return n;
        }
        return _.key;
    }

    pub fn setVersion(*_, alloc: std.mem.Allocator, v: []const u8): !void {
        if (old := _.version) {
            unsafe { alloc.free(old); }
        }
        _.version = try unsafe { alloc.dupe(u8, v) };
    }

    pub fn setName(*_, alloc: std.mem.Allocator, n: []const u8): !void {
        if (old := _.name) {
            unsafe { alloc.free(old); }
        }
        _.name = try unsafe { alloc.dupe(u8, n) };
    }

    pub fn setFeature(*_, alloc: std.mem.Allocator, f: []const u8): !void {
        if (old := _.feature) {
            unsafe { alloc.free(old); }
        }
        _.feature = try unsafe { alloc.dupe(u8, f) };
    }
}

pub enum MetadataErrorKind {
    MissingKey,
    NotATable,
    NestedCfg,
    NotStringOrTable,
    NotString,
    InvalidBuildInternal,
    CfgExprError,
    TomlError,
    UnexpectedVersionSetting,
    UnexpectedKey,
    MissingVersionField,
    InvalidVersionKey,
}

pub struct MetadataError {
    pub kind: MetadataErrorKind;
    pub detail: []u8;

    pub static fn create(alloc: std.mem.Allocator, kind: MetadataErrorKind, detail: []const u8): !MetadataError {
        return MetadataError{
            .kind = kind,
            .detail = try unsafe { alloc.dupe(u8, detail) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) {
            unsafe { alloc.free(_.detail); }
            _.detail = "";
        }
    }
}

pub struct MetaData {
    pub deps: ManagedVec<Dependency>;

    pub static fn init(): MetaData {
        return MetaData{
            .deps = ManagedVec<Dependency>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.deps.items) {
            d.deinit(alloc);
        }
        _.deps.deinit();
    }

    pub fn len(): usize {
        return _.deps.items.len;
    }

    pub fn getByKey(*_, key: []const u8): (*Dependency)? {
        let i: usize = 0;
        while (i < _.deps.items.len) {
            if (std.mem.eql(u8, _.deps.items[i].key, key)) {
                return &_.deps.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub static fn fromStr(alloc: std.mem.Allocator, toml_src: []const u8): !MetaData {
        let doc = parseToml(alloc, toml_src) catch {
            return error.TomlParseFailed;
        };
        defer doc.deinit();

        const pkg_val = doc.root.get("package") orelse return error.MissingPackageTable;
        if (!pkg_val.isTable()) {
            return error.PackageNotATable;
        }
        const meta_val = pkg_val.get("metadata") orelse return error.MissingMetadataTable;
        if (!meta_val.isTable()) {
            return error.MetadataNotATable;
        }
        const sysdeps_val = meta_val.get("system-deps") orelse return error.MissingSystemDepsTable;
        if (!sysdeps_val.isTable()) {
            return error.SystemDepsNotATable;
        }

        let md = MetaData.init();
        errdefer md.deinit(alloc);

        try parseDepsTable(alloc, &md, sysdeps_val, null);
        return md;
    }
}

fn isCfgKey(key: []const u8): bool {
    return std.mem.startsWith(u8, key, "cfg(") && std.mem.endsWith(u8, key, ")");
}

fn parseDepsTable(
    alloc: std.mem.Allocator,
    md: *MetaData,
    table: *TomlValue,
    active_cfg: (*const CfgExpression)?,
): !void {
    for (entry of table.table_entries.items) {
        const key = entry.key;
        const val = entry.value;

        if (isCfgKey(key)) {
            if (active_cfg != null) {
                return error.NestedCfgNotAllowed;
            }
            if (!val.isTable()) {
                return error.CfgValueNotATable;
            }
            let parsed_cfg = parseCfgExpr(alloc, key) catch {
                return error.InvalidCfgExpression;
            };
            defer parsed_cfg.deinit(alloc);
            try parseDepsTable(alloc, md, val, &parsed_cfg);
            continue;
        }

        let dep = try Dependency.create(alloc, key);
        errdefer dep.deinit(alloc);

        if (cfg_ptr := active_cfg) {
            dep.cfg = try cfg_ptr.clone(alloc);
        }

        if (ver_str := val.asStr()) {
            try dep.setVersion(alloc, ver_str);
            if (md.deps.buf.len == 0) {
                md.deps.alloc = alloc;
            }
            try md.deps.push(dep);
            continue;
        }

        if (!val.isTable()) {
            return error.DepNotStringOrTable;
        }

        try parseDepTable(alloc, &dep, val);
        if (md.deps.buf.len == 0) {
            md.deps.alloc = alloc;
        }
        try md.deps.push(dep);
    }
}

fn parseFallbackNames(alloc: std.mem.Allocator, out: *ManagedVec<[]u8>, val: *TomlValue): !void {
    if (s := val.asStr()) {
        try out.push(try unsafe { alloc.dupe(u8, s) });
        return;
    }
    if (val.isArray()) {
        for (item of val.array_items.items) {
            const s = item.asStr() orelse return error.FallbackNameNotString;
            try out.push(try unsafe { alloc.dupe(u8, s) });
        }
        return;
    }
    return error.FallbackNameInvalidType;
}

fn parseVersionOverrideTable(alloc: std.mem.Allocator, dep_key: []const u8, ver_key: []const u8, tbl: *TomlValue): !VersionOverride {
    * = dep_key;
    let ver_str: ([]const u8)? = null;
    let feature_str: ([]const u8)? = null;
    let name_str: ([]const u8)? = null;
    let optional_val = false;
    let fallbacks = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (fb of fallbacks.items) {
            unsafe { alloc.free(fb); }
        }
        fallbacks.deinit();
    }

    for (entry of tbl.table_entries.items) {
        const k = entry.key;
        const v = entry.value;
        if (std.mem.eql(u8, k, "version")) {
            ver_str = v.asStr() orelse return error.VersionSettingNotString;
        } else if (std.mem.eql(u8, k, "feature")) {
            feature_str = v.asStr() orelse return error.FeatureNotString;
        } else if (std.mem.eql(u8, k, "name")) {
            name_str = v.asStr() orelse return error.NameNotString;
        } else if (std.mem.eql(u8, k, "optional")) {
            optional_val = v.asBool() orelse return error.OptionalNotBool;
        } else if (std.mem.eql(u8, k, "fallback-names")) {
            try parseFallbackNames(alloc, &fallbacks, v);
        } else {
            return error.UnexpectedVersionSettingKey;
        }
    }

    const final_ver = ver_str orelse return error.MissingVersionField;
    let vo = try VersionOverride.init(alloc, ver_key, final_ver);
    errdefer vo.deinit(alloc);
    vo.optional = optional_val;
    if (fs := feature_str) {
        vo.feature = try unsafe { alloc.dupe(u8, fs) };
    }
    if (ns := name_str) {
        vo.name = try unsafe { alloc.dupe(u8, ns) };
    }
    for (fb of fallbacks.items) {
        try vo.fallback_names.push(fb);
    }
    fallbacks.clear();
    return vo;
}

fn parseDepTable(alloc: std.mem.Allocator, dep: *Dependency, table: *TomlValue): !void {
    for (entry of table.table_entries.items) {
        const k = entry.key;
        const v = entry.value;

        if (std.mem.eql(u8, k, "version")) {
            const s = v.asStr() orelse return error.VersionNotString;
            try dep.setVersion(alloc, s);
        } else if (std.mem.eql(u8, k, "name")) {
            const s = v.asStr() orelse return error.NameNotString;
            try dep.setName(alloc, s);
        } else if (std.mem.eql(u8, k, "feature")) {
            const s = v.asStr() orelse return error.FeatureNotString;
            try dep.setFeature(alloc, s);
        } else if (std.mem.eql(u8, k, "optional")) {
            const b = v.asBool() orelse return error.OptionalNotBool;
            dep.optional = b;
        } else if (std.mem.eql(u8, k, "build-internal")) {
            const s = v.asStr() orelse return error.BuildInternalNotString;
            dep.build_internal = BuildInternal.fromStr(s) catch return error.InvalidBuildInternal;
        } else if (std.mem.eql(u8, k, "fallback-names")) {
            dep.has_fallback_names = true;
            try parseFallbackNames(alloc, &dep.fallback_names, v);
        } else if (validateVersionKey(k)) {
            if (!v.isTable()) {
                return error.VersionOverrideNotTable;
            }
            let vo = try parseVersionOverrideTable(alloc, dep.key, k, v);
            try dep.version_overrides.push(vo);
        } else {
            return error.UnexpectedDependencyKey;
        }
    }
}

/// Validates feature-gated version override keys like `v1`, `v1_2`, `v2_10_3`
pub fn validateVersionKey(key: []const u8): bool {
    if (key.len < 2 || key[0] != 'v') {
        return false;
    }
    let idx: usize = 1;
    let expect_digit = true;
    while (idx < key.len) {
        const ch = key[idx];
        if (ch >= '0' && ch <= '9') {
            expect_digit = false;
        } else if (ch == '_' || ch == '.') {
            if (expect_digit) {
                return false;
            }
            expect_digit = true;
        } else {
            return false;
        }
        idx += 1;
    }
    return !expect_digit;
}

/// Validates a semantic or dotted numeric version string such as "1.2.3", "2.0", "1.2.3-alpha"
pub fn validateVersion(version: []const u8): bool {
    if (version.len == 0) {
        return false;
    }
    let has_digit = false;
    for (c of version) {
        if (c >= '0' && c <= '9') {
            has_digit = true;
        } else if (c == '.' || c == '-' || c == '+' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
            continue;
        } else {
            return false;
        }
    }
    return has_digit;
}

/// Compares two dotted version strings (e.g. "1.2.10" vs "1.2.2").
/// Returns -1 if a < b, 0 if a == b, 1 if a > b.
pub fn compareVersions(a: []const u8, b: []const u8): i32 {
    let ia = std.mem.splitScalar(u8, a, '.');
    let ib = std.mem.splitScalar(u8, b, '.');

    while (true) {
        const sa = ia.next();
        const sb = ib.next();
        if (sa == null && sb == null) {
            return 0;
        }
        const pa = parseLeadingInt(sa orelse "0");
        const pb = parseLeadingInt(sb orelse "0");
        if (pa < pb) {
            return -1;
        }
        if (pa > pb) {
            return 1;
        }
    }
}

fn parseLeadingInt(s: []const u8): u64 {
    let val: u64 = 0;
    for (c of s) {
        if (c >= '0' && c <= '9') {
            val = val * 10 + @as(u64, c - '0');
        } else {
            break;
        }
    }
    return val;
}

/// Checks whether `actual` satisfies a version requirement string such as
/// ">= 1.2, < 2.0" or "1.4" (minimum version).
pub fn versionSatisfies(actual: []const u8, req: []const u8): bool {
    const trimmed = std.mem.trim(u8, req, " \t\r\n");
    if (trimmed.len == 0) {
        return true;
    }

    let it = std.mem.splitScalar(u8, trimmed, ',');
    while (clause_raw := it.next()) {
        const clause = std.mem.trim(u8, clause_raw, " \t\r\n");
        if (clause.len == 0) {
            continue;
        }
        if (std.mem.startsWith(u8, clause, ">=")) {
            let target = std.mem.trim(u8, clause[2..], " \t");
            if (compareVersions(actual, target) < 0) {
                return false;
            }
        } else if (std.mem.startsWith(u8, clause, "<=")) {
            let target = std.mem.trim(u8, clause[2..], " \t");
            if (compareVersions(actual, target) > 0) {
                return false;
            }
        } else if (std.mem.startsWith(u8, clause, ">")) {
            let target = std.mem.trim(u8, clause[1..], " \t");
            if (compareVersions(actual, target) <= 0) {
                return false;
            }
        } else if (std.mem.startsWith(u8, clause, "<")) {
            let target = std.mem.trim(u8, clause[1..], " \t");
            if (compareVersions(actual, target) >= 0) {
                return false;
            }
        } else if (std.mem.startsWith(u8, clause, "=")) {
            let target = std.mem.trim(u8, clause[1..], " \t");
            if (compareVersions(actual, target) != 0) {
                return false;
            }
        } else {
            if (compareVersions(actual, clause) < 0) {
                return false;
            }
        }
    }
    return true;
}
