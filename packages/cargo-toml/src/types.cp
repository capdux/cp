// Core data structures for Cargo.toml manifests (1:1 port of crates.io/cargo_toml@1.0.1)

const std = @import("std");
import { TomlValue } from "cap:toml";
import { CargoTomlError } from "./error.cp";
import {
    Inheritable,
    deinitInheritableString,
    deinitOptInheritableString,
} from "./inheritable.cp";

// ============================================================================
// Owned Collection Helpers (`StringList` & Generic `OrderedMap<V>`)
// ============================================================================

/// Owned list of UTF-8 strings with deep-clone, set operations, and cleanup.
pub struct StringList {
    items: std.ArrayList([]const u8) = .empty,

    pub static fn init(): StringList { return StringList {}; }
    pub fn len(): usize { return _.items.items.len; }
    pub fn isEmpty(): bool { return _.items.items.len == 0; }
    pub fn slice(): []const []const u8 { return _.items.items; }

    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    pub fn contains(needle: []const u8): bool {
        for (s of _.items.items) {
            if (std.mem.eql(u8, s, needle)) return true;
        }
        return false;
    }

    pub fn push(*_, alloc: std.mem.Allocator, s: []const u8): ! {
        const dup = try unsafe { alloc.dupe(u8, s) };
        errdefer { unsafe { alloc.free(dup); } }
        try _.items.append(alloc, dup);
    }

    pub fn pushUnique(*_, alloc: std.mem.Allocator, s: []const u8): !bool {
        if (_.contains(s)) return false;
        try _.push(alloc, s);
        return true;
    }

    pub fn remove(*_, alloc: std.mem.Allocator, needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i], needle)) {
                const removed = _.items.orderedRemove(i);
                if (removed.len > 0) unsafe { alloc.free(removed); }
                return true;
            }
        }
        return false;
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (s of _.items.items) { if (s.len > 0) unsafe { alloc.free(s); } }
        _.items.clearRetainingCapacity();
    }

    pub fn appendFrom(*_, alloc: std.mem.Allocator, other: StringList): ! {
        for (s of other.items.items) { try _.push(alloc, s); }
    }

    pub fn appendUniqueFrom(*_, alloc: std.mem.Allocator, other: StringList): ! {
        for (s of other.items.items) { * = try _.pushUnique(alloc, s); }
    }

    pub fn sortLex(*_) {
        const n = _.items.items.len;
        if (n <= 1) return;
        let i: usize = 1;
        while (i < n) : (i += 1) {
            const key = _.items.items[i];
            let j: usize = i;
            while (j > 0 && std.mem.order(u8, _.items.items[j - 1], key) == .gt) : (j -= 1) {
                _.items.items[j] = _.items.items[j - 1];
            }
            _.items.items[j] = key;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !StringList {
        let out = StringList.init();
        errdefer out.deinit(alloc);
        for (s of _.items.items) { try out.push(alloc, s); }
        return out;
    }

    pub fn eql(other: StringList): bool {
        if (_.items.items.len != other.items.items.len) return false;
        for (i of 0.._.items.items.len) {
            if (!std.mem.eql(u8, _.items.items[i], other.items.items[i])) return false;
        }
        return true;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.items.items) { if (s.len > 0) unsafe { alloc.free(s); } }
        _.items.deinit(alloc);
    }
}

/// Key-value pair stored in `OrderedMap<V>`.
pub struct MapEntry<V> {
    key: []const u8,
    value: V,
}

/// Deterministic insertion-ordered string-keyed map (equivalent to Rust's `BTreeMap<String, V>`).
pub struct OrderedMap<V> {
    entries: std.ArrayList(MapEntry<V>) = .empty,

    pub static fn init(): OrderedMap<V> { return OrderedMap<V> {}; }
    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }
    pub fn contains(key: []const u8): bool { return _.get(key) != null; }

    pub fn get(key: []const u8): V? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn getPtr(*_, key: []const u8): (*V)? {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) return &_.entries.items[i].value;
        }
        return null;
    }

    pub fn put(*_, alloc: std.mem.Allocator, key: []const u8, val: V): ! {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value.deinit(alloc);
                _.entries.items[i].value = val;
                return;
            }
        }
        const k_dup = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k_dup); } }
        try _.entries.append(alloc, MapEntry<V> { key: k_dup, value: val });
    }

    pub fn clone(alloc: std.mem.Allocator): !OrderedMap<V> {
        let out = OrderedMap<V>.init();
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            try out.put(alloc, e.key, try e.value.clone(alloc));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) {
            if (e.key.len > 0) unsafe { alloc.free(e.key); }
            e.value.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }
}

/// Owned TOML value representation for metadata, `profile.opt-level`, `unstable`, and `Lint.config`.
pub enum RawValueKind { Null, String, Integer, Float, Boolean, Array, Table }

pub struct RawValue {
    kind: RawValueKind = .Null,
    str_val: []const u8 = "",
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,

    pub static fn initNull(): RawValue { return RawValue {}; }
    pub static fn fromInt(v: i64): RawValue { return RawValue { kind: .Integer, int_val: v }; }
    pub static fn fromFloat(v: f64): RawValue { return RawValue { kind: .Float, float_val: v }; }
    pub static fn fromBool(v: bool): RawValue { return RawValue { kind: .Boolean, bool_val: v }; }

    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !RawValue {
        return RawValue { kind: .String, str_val: try unsafe { alloc.dupe(u8, s) } };
    }

    pub static fn fromTomlValue(alloc: std.mem.Allocator, tv: TomlValue): !RawValue {
        return switch (tv.kind) {
            .String | .DateTime => try RawValue.fromStr(alloc, tv.str_val),
            .Integer => RawValue.fromInt(tv.int_val),
            .Float => RawValue.fromFloat(tv.float_val),
            .Boolean => RawValue.fromBool(tv.bool_val),
            .Array => RawValue { kind: .Array },
            .Table => RawValue { kind: .Table },
        };
    }

    pub fn asStr(): ([]const u8)? { return if (_.kind == .String) _.str_val else null; }
    pub fn asInt(): i64? { return if (_.kind == .Integer) _.int_val else null; }
    pub fn asBool(): bool? { return if (_.kind == .Boolean) _.bool_val else null; }

    pub fn clone(alloc: std.mem.Allocator): !RawValue {
        if (_.kind == .String) return try RawValue.fromStr(alloc, _.str_val);
        return _.*;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == .String && _.str_val.len > 0) {
            unsafe { alloc.free(_.str_val); }
            _.str_val = "";
        }
        _.kind = .Null;
    }
}

pub type RawValueMap = OrderedMap<RawValue>;

// ============================================================================
// Edition, Resolver, Publish, OptionalFile
// ============================================================================

/// Rust Edition setting (`2015`, `2018`, `2021`, `2024`).
pub enum Edition {
    E2015 = 2015,
    E2018 = 2018,
    E2021 = 2021,
    E2024 = 2024,

    pub static fn fromStr(s: []const u8): !Edition {
        if (std.mem.eql(u8, s, "2015")) return .E2015;
        if (std.mem.eql(u8, s, "2018")) return .E2018;
        if (std.mem.eql(u8, s, "2021")) return .E2021;
        if (std.mem.eql(u8, s, "2024")) return .E2024;
        return CargoTomlError.InvalidField;
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .E2015 => "2015", .E2018 => "2018", .E2021 => "2021", .E2024 => "2024" };
    }

    pub fn minRustVersionMinor(): u16 {
        return switch (_) { .E2015 => 1, .E2018 => 31, .E2021 => 56, .E2024 => 85 };
    }

    pub fn defaultResolver(): Resolver {
        return switch (_) { .E2015 | .E2018 => .V1, .E2021 => .V2, .E2024 => .V3 };
    }
}

/// Cargo feature resolver version (`"1"`, `"2"`, `"3"`).
pub enum Resolver {
    V1 = 1,
    V2 = 2,
    V3 = 3,

    pub static fn fromStr(s: []const u8): !Resolver {
        if (std.mem.eql(u8, s, "1")) return .V1;
        if (std.mem.eql(u8, s, "2")) return .V2;
        if (std.mem.eql(u8, s, "3")) return .V3;
        return CargoTomlError.InvalidField;
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .V1 => "1", .V2 => "2", .V3 => "3" };
    }
}

pub enum PublishKind { Flag, Registry }

/// Forbids publishing or selects custom registries.
pub struct Publish {
    kind: PublishKind = .Flag,
    flag: bool = true,
    registries: StringList = StringList.init(),

    pub static fn defaultVal(): Publish { return Publish {}; }
    pub static fn fromFlag(val: bool): Publish { return Publish { kind: .Flag, flag: val }; }

    pub static fn fromRegistries(regs: StringList): Publish {
        return Publish { kind: .Registry, flag: !regs.isEmpty(), registries: regs };
    }

    pub fn isDefault(): bool { return _.kind == .Flag && _.flag; }

    pub fn eqlBool(b: bool): bool {
        return switch (_.kind) {
            .Flag => _.flag == b,
            .Registry => (_.registries.isEmpty() != b),
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !Publish {
        if (_.kind == .Flag) return Publish.fromFlag(_.flag);
        return Publish.fromRegistries(try _.registries.clone(alloc));
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.registries.deinit(alloc);
        _.kind = .Flag;
        _.flag = true;
    }
}

pub enum OptionalFileKind { Flag, Path }

/// A way to specify or disable `README` or `build.rs`.
pub struct OptionalFile {
    kind: OptionalFileKind = .Flag,
    flag: bool = true,
    path: []const u8 = "",

    pub static fn defaultVal(): OptionalFile { return OptionalFile {}; }
    pub static fn fromFlag(val: bool): OptionalFile { return OptionalFile { kind: .Flag, flag: val }; }

    pub static fn fromPath(alloc: std.mem.Allocator, p: []const u8): !OptionalFile {
        return OptionalFile { kind: .Path, flag: true, path: try unsafe { alloc.dupe(u8, p) } };
    }

    pub fn display(): []const u8 {
        return switch (_.kind) {
            .Path => _.path,
            .Flag => if (_.flag) "<default>" else "<disabled>",
        };
    }

    pub fn isDefault(): bool { return _.kind == .Flag && _.flag; }
    pub fn asPath(): ([]const u8)? { return if (_.kind == .Path) _.path else null; }
    pub fn isSome(): bool { return _.kind == .Path || _.flag; }

    pub fn clone(alloc: std.mem.Allocator): !OptionalFile {
        if (_.kind == .Path) return try OptionalFile.fromPath(alloc, _.path);
        return OptionalFile.fromFlag(_.flag);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == .Path && _.path.len > 0) { unsafe { alloc.free(_.path); } _.path = ""; }
        _.kind = .Flag;
        _.flag = true;
    }
}

// ============================================================================
// Profiles, Badges & Lints
// ============================================================================

pub enum DebugSetting {
    None = 0,
    Lines = 1,
    Full = 2,

    pub static fn fromTomlValue(v: TomlValue): !DebugSetting {
        return switch (v.kind) {
            .Boolean => if (v.bool_val) .Full else .None,
            .Integer => switch (v.int_val) { 0 => .None, 1 => .Lines, 2 => .Full, else => CargoTomlError.InvalidField },
            .String => {
                if (std.mem.eql(u8, v.str_val, "none")) return .None;
                if (std.mem.eql(u8, v.str_val, "limited") ||
                    std.mem.eql(u8, v.str_val, "line-directives-only") ||
                    std.mem.eql(u8, v.str_val, "line-tables-only")) return .Lines;
                if (std.mem.eql(u8, v.str_val, "full")) return .Full;
                return CargoTomlError.InvalidField;
            },
            else => CargoTomlError.InvalidField,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .None => "none", .Lines => "limited", .Full => "full" };
    }
}

pub enum StripSetting {
    None,
    Debuginfo,
    Symbols,

    pub static fn fromTomlValue(v: TomlValue): !StripSetting {
        return switch (v.kind) {
            .Boolean => if (v.bool_val) .Symbols else .None,
            .String => {
                if (std.mem.eql(u8, v.str_val, "none")) return .None;
                if (std.mem.eql(u8, v.str_val, "debuginfo")) return .Debuginfo;
                if (std.mem.eql(u8, v.str_val, "symbols")) return .Symbols;
                return CargoTomlError.InvalidField;
            },
            else => CargoTomlError.InvalidField,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .None => "none", .Debuginfo => "debuginfo", .Symbols => "symbols" };
    }
}

pub enum LtoSetting {
    None,
    ThinLocal,
    Thin,
    Fat,

    pub static fn fromTomlValue(v: TomlValue): !LtoSetting {
        return switch (v.kind) {
            .Boolean => if (v.bool_val) .Fat else .ThinLocal,
            .String => {
                if (std.mem.eql(u8, v.str_val, "off") || std.mem.eql(u8, v.str_val, "n") || std.mem.eql(u8, v.str_val, "no")) return .None;
                if (std.mem.eql(u8, v.str_val, "thin")) return .Thin;
                if (std.mem.eql(u8, v.str_val, "fat") || std.mem.eql(u8, v.str_val, "on") ||
                    std.mem.eql(u8, v.str_val, "y") || std.mem.eql(u8, v.str_val, "yes") ||
                    std.mem.eql(u8, v.str_val, "true")) return .Fat;
                if (std.mem.eql(u8, v.str_val, "false")) return .ThinLocal;
                return CargoTomlError.InvalidField;
            },
            else => CargoTomlError.InvalidField,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .None => "off", .ThinLocal => "false", .Thin => "thin", .Fat => "fat" };
    }
}

pub enum PanicStrategy {
    Unwind,
    Abort,

    pub static fn fromStr(s: []const u8): !PanicStrategy {
        if (std.mem.eql(u8, s, "unwind")) return .Unwind;
        if (std.mem.eql(u8, s, "abort")) return .Abort;
        return CargoTomlError.InvalidField;
    }

    pub fn asStr(): []const u8 {
        return switch (_) { .Unwind => "unwind", .Abort => "abort" };
    }
}

pub struct Profile {
    opt_level: RawValue? = null,
    debug: DebugSetting? = null,
    split_debuginfo: ([]const u8)? = null,
    rpath: bool? = null,
    lto: LtoSetting? = null,
    debug_assertions: bool? = null,
    codegen_units: u16? = null,
    panic: ([]const u8)? = null,
    incremental: bool? = null,
    overflow_checks: bool? = null,
    strip: StripSetting? = null,
    package: RawValueMap = RawValueMap.init(),
    build_override: RawValue? = null,
    inherits: ([]const u8)? = null,

    pub static fn init(): Profile { return Profile {}; }

    pub fn panicStrategy(): PanicStrategy? {
        if (p := _.panic) return PanicStrategy.fromStr(p) catch null;
        return null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.opt_level != null) { _.opt_level.?.deinit(alloc); _.opt_level = null; }
        if (s := _.split_debuginfo) { if (s.len > 0) unsafe { alloc.free(s); } _.split_debuginfo = null; }
        if (p := _.panic) { if (p.len > 0) unsafe { alloc.free(p); } _.panic = null; }
        _.package.deinit(alloc);
        if (_.build_override != null) { _.build_override.?.deinit(alloc); _.build_override = null; }
        if (inh := _.inherits) { if (inh.len > 0) unsafe { alloc.free(inh); } _.inherits = null; }
    }
}

pub struct Profiles {
    release: Profile? = null,
    dev: Profile? = null,
    test_profile: Profile? = null,
    bench: Profile? = null,
    doc: Profile? = null,
    custom: OrderedMap<Profile> = OrderedMap<Profile>.init(),

    pub static fn init(): Profiles { return Profiles {}; }

    pub fn shouldSkipSerializing(): bool {
        return _.release == null && _.dev == null && _.test_profile == null &&
            _.bench == null && _.custom.isEmpty();
    }

    pub fn getCustom(name: []const u8): Profile? { return _.custom.get(name); }

    pub fn putCustom(*_, alloc: std.mem.Allocator, name: []const u8, prof: Profile): ! {
        try _.custom.put(alloc, name, prof);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.release != null) { _.release.?.deinit(alloc); _.release = null; }
        if (_.dev != null) { _.dev.?.deinit(alloc); _.dev = null; }
        if (_.test_profile != null) { _.test_profile.?.deinit(alloc); _.test_profile = null; }
        if (_.bench != null) { _.bench.?.deinit(alloc); _.bench = null; }
        if (_.doc != null) { _.doc.?.deinit(alloc); _.doc = null; }
        _.custom.deinit(alloc);
    }
}

pub enum MaintenanceStatus {
    None,
    ActivelyDeveloped,
    PassivelyMaintained,
    AsIs,
    Experimental,
    LookingForMaintainer,
    Deprecated,

    pub static fn fromStr(s: []const u8): MaintenanceStatus {
        if (std.mem.eql(u8, s, "actively-developed")) return .ActivelyDeveloped;
        if (std.mem.eql(u8, s, "passively-maintained")) return .PassivelyMaintained;
        if (std.mem.eql(u8, s, "as-is")) return .AsIs;
        if (std.mem.eql(u8, s, "experimental")) return .Experimental;
        if (std.mem.eql(u8, s, "looking-for-maintainer")) return .LookingForMaintainer;
        if (std.mem.eql(u8, s, "deprecated")) return .Deprecated;
        return .None;
    }
}

pub struct Maintenance { status: MaintenanceStatus = .None }

pub struct Badge {
    repository: []const u8 = "",
    branch: []const u8 = "master",
    owned_branch: bool = false,
    service: ([]const u8)? = null,
    id: ([]const u8)? = null,
    project_name: ([]const u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.repository.len > 0) { unsafe { alloc.free(_.repository); } _.repository = ""; }
        if (_.owned_branch && _.branch.len > 0) unsafe { alloc.free(_.branch); }
        _.branch = "master";
        _.owned_branch = false;
        if (s := _.service) { if (s.len > 0) unsafe { alloc.free(s); } _.service = null; }
        if (s := _.id) { if (s.len > 0) unsafe { alloc.free(s); } _.id = null; }
        if (s := _.project_name) { if (s.len > 0) unsafe { alloc.free(s); } _.project_name = null; }
    }
}

pub struct Badges {
    appveyor: Badge? = null,
    circle_ci: Badge? = null,
    gitlab: Badge? = null,
    travis_ci: Badge? = null,
    codecov: Badge? = null,
    coveralls: Badge? = null,
    is_it_maintained_issue_resolution: Badge? = null,
    is_it_maintained_open_issues: Badge? = null,
    maintenance: Maintenance = Maintenance {},

    pub static fn init(): Badges { return Badges {}; }

    pub fn shouldSkipSerializing(): bool {
        return _.appveyor == null && _.circle_ci == null && _.gitlab == null &&
            _.travis_ci == null && _.codecov == null && _.coveralls == null &&
            _.is_it_maintained_issue_resolution == null &&
            _.is_it_maintained_open_issues == null &&
            _.maintenance.status == .None;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.appveyor != null) { _.appveyor.?.deinit(alloc); _.appveyor = null; }
        if (_.circle_ci != null) { _.circle_ci.?.deinit(alloc); _.circle_ci = null; }
        if (_.gitlab != null) { _.gitlab.?.deinit(alloc); _.gitlab = null; }
        if (_.travis_ci != null) { _.travis_ci.?.deinit(alloc); _.travis_ci = null; }
        if (_.codecov != null) { _.codecov.?.deinit(alloc); _.codecov = null; }
        if (_.coveralls != null) { _.coveralls.?.deinit(alloc); _.coveralls = null; }
        if (_.is_it_maintained_issue_resolution != null) { _.is_it_maintained_issue_resolution.?.deinit(alloc); _.is_it_maintained_issue_resolution = null; }
        if (_.is_it_maintained_open_issues != null) { _.is_it_maintained_open_issues.?.deinit(alloc); _.is_it_maintained_open_issues = null; }
        _.maintenance.status = .None;
    }
}

pub enum LintLevel {
    Allow,
    Warn,
    ForceWarn,
    Deny,
    Forbid,

    pub static fn fromStr(s: []const u8): !LintLevel {
        if (std.mem.eql(u8, s, "allow")) return .Allow;
        if (std.mem.eql(u8, s, "warn")) return .Warn;
        if (std.mem.eql(u8, s, "force-warn")) return .ForceWarn;
        if (std.mem.eql(u8, s, "deny")) return .Deny;
        if (std.mem.eql(u8, s, "forbid")) return .Forbid;
        return CargoTomlError.InvalidField;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Allow => "allow",
            .Warn => "warn",
            .ForceWarn => "force-warn",
            .Deny => "deny",
            .Forbid => "forbid",
        };
    }
}

pub struct Lint {
    level: LintLevel = .Warn,
    priority: i8 = 0,
    config: RawValueMap = RawValueMap.init(),

    pub static fn simple(lvl: LintLevel): Lint { return Lint { level: lvl }; }

    pub fn clone(alloc: std.mem.Allocator): !Lint {
        return Lint { level: _.level, priority: _.priority, config: try _.config.clone(alloc) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.config.deinit(alloc); }
}

pub type LintSet = OrderedMap<Lint>;
pub type LintGroups = OrderedMap<LintSet>;
pub type Lints = LintGroups;

// ============================================================================
// Products & Dependencies
// ============================================================================

/// Cargo build target (`[lib]`, `[[bin]]`, `[[example]]`, `[[test]]`, `[[bench]]`).
pub struct Product {
    path: ([]const u8)? = null,
    name: ([]const u8)? = null,
    test_enabled: bool = true,
    doctest: bool = true,
    bench: bool = true,
    doc: bool = true,
    plugin: bool = false,
    proc_macro: bool = false,
    harness: bool = true,
    edition: Edition? = null,
    crate_type: StringList = StringList.init(),
    required_features: StringList = StringList.init(),

    pub static fn initDefault(): Product { return Product {}; }

    pub fn clone(alloc: std.mem.Allocator): !Product {
        let out = Product {
            test_enabled: _.test_enabled,
            doctest: _.doctest,
            bench: _.bench,
            doc: _.doc,
            plugin: _.plugin,
            proc_macro: _.proc_macro,
            harness: _.harness,
            edition: _.edition,
            crate_type: try _.crate_type.clone(alloc),
            required_features: try _.required_features.clone(alloc),
        };
        errdefer out.deinit(alloc);
        if (p := _.path) { out.path = try unsafe { alloc.dupe(u8, p) }; }
        if (n := _.name) { out.name = try unsafe { alloc.dupe(u8, n) }; }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.path) { if (p.len > 0) unsafe { alloc.free(p); } _.path = null; }
        if (n := _.name) { if (n.len > 0) unsafe { alloc.free(n); } _.name = null; }
        _.crate_type.deinit(alloc);
        _.required_features.deinit(alloc);
    }
}

pub struct InheritedDependencyDetail {
    features: StringList = StringList.init(),
    optional: bool = false,
    workspace: bool = true,
    default_features: bool? = null,

    pub static fn init(): InheritedDependencyDetail { return InheritedDependencyDetail {}; }

    pub fn clone(alloc: std.mem.Allocator): !InheritedDependencyDetail {
        return InheritedDependencyDetail {
            features: try _.features.clone(alloc),
            optional: _.optional,
            workspace: _.workspace,
            default_features: _.default_features,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.features.deinit(alloc); }
}

pub struct DependencyDetail {
    version: ([]const u8)? = null,
    package: ([]const u8)? = null,
    registry: ([]const u8)? = null,
    registry_index: ([]const u8)? = null,
    path: ([]const u8)? = null,
    inherited: bool = false,
    git: ([]const u8)? = null,
    branch: ([]const u8)? = null,
    tag: ([]const u8)? = null,
    rev: ([]const u8)? = null,
    features: StringList = StringList.init(),
    optional: bool = false,
    default_features: bool = true,
    unstable: RawValueMap = RawValueMap.init(),

    pub static fn initDefault(): DependencyDetail { return DependencyDetail {}; }

    pub fn clone(alloc: std.mem.Allocator): !DependencyDetail {
        let out = DependencyDetail {
            inherited: _.inherited,
            optional: _.optional,
            default_features: _.default_features,
            features: try _.features.clone(alloc),
            unstable: try _.unstable.clone(alloc),
        };
        errdefer out.deinit(alloc);
        if (v := _.version) { out.version = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.package) { out.package = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.registry) { out.registry = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.registry_index) { out.registry_index = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.path) { out.path = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.git) { out.git = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.branch) { out.branch = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.tag) { out.tag = try unsafe { alloc.dupe(u8, v) }; }
        if (v := _.rev) { out.rev = try unsafe { alloc.dupe(u8, v) }; }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.version) { if (v.len > 0) unsafe { alloc.free(v); } _.version = null; }
        if (v := _.package) { if (v.len > 0) unsafe { alloc.free(v); } _.package = null; }
        if (v := _.registry) { if (v.len > 0) unsafe { alloc.free(v); } _.registry = null; }
        if (v := _.registry_index) { if (v.len > 0) unsafe { alloc.free(v); } _.registry_index = null; }
        if (v := _.path) { if (v.len > 0) unsafe { alloc.free(v); } _.path = null; }
        if (v := _.git) { if (v.len > 0) unsafe { alloc.free(v); } _.git = null; }
        if (v := _.branch) { if (v.len > 0) unsafe { alloc.free(v); } _.branch = null; }
        if (v := _.tag) { if (v.len > 0) unsafe { alloc.free(v); } _.tag = null; }
        if (v := _.rev) { if (v.len > 0) unsafe { alloc.free(v); } _.rev = null; }
        _.features.deinit(alloc);
        _.unstable.deinit(alloc);
    }
}

pub enum DependencyKind { Simple, Inherited, Detailed }

pub struct Dependency {
    kind: DependencyKind = .Simple,
    simple_version: []const u8 = "",
    inherited_detail: InheritedDependencyDetail = InheritedDependencyDetail.init(),
    detailed: DependencyDetail = DependencyDetail.initDefault(),

    pub static fn fromSimple(alloc: std.mem.Allocator, ver: []const u8): !Dependency {
        return Dependency { kind: .Simple, simple_version: try unsafe { alloc.dupe(u8, ver) } };
    }

    pub static fn fromInherited(inh: InheritedDependencyDetail): Dependency {
        return Dependency { kind: .Inherited, inherited_detail: inh };
    }

    pub static fn fromDetailed(det: DependencyDetail): Dependency {
        return Dependency { kind: .Detailed, detailed: det };
    }

    pub fn detail(): DependencyDetail? { return if (_.kind == .Detailed) _.detailed else null; }

    pub fn tryDetailMut(*_, alloc: std.mem.Allocator): !*DependencyDetail {
        * = alloc;
        return switch (_.kind) {
            .Detailed => &_.detailed,
            .Simple => {
                let det = DependencyDetail.initDefault();
                det.version = _.simple_version;
                _.simple_version = "";
                _.detailed = det;
                _.kind = .Detailed;
                return &_.detailed;
            },
            .Inherited => CargoTomlError.InheritedUnknownValue,
        };
    }

    pub fn tryReq(): ![]const u8 {
        return switch (_.kind) {
            .Simple => _.simple_version,
            .Detailed => _.detailed.version ?? "*",
            .Inherited => CargoTomlError.InheritedUnknownValue,
        };
    }

    pub fn req(): []const u8 {
        return _.tryReq() catch @panic("dependency version not available due to workspace inheritance");
    }

    pub fn reqFeatures(): []const []const u8 {
        return switch (_.kind) {
            .Simple => &.{},
            .Detailed => _.detailed.features.slice(),
            .Inherited => _.inherited_detail.features.slice(),
        };
    }

    pub fn optional(): bool {
        return switch (_.kind) {
            .Simple => false,
            .Detailed => _.detailed.optional,
            .Inherited => _.inherited_detail.optional,
        };
    }

    pub fn package(): ([]const u8)? { return if (_.kind == .Detailed) _.detailed.package else null; }
    pub fn git(): ([]const u8)? { return if (_.kind == .Detailed) _.detailed.git else null; }
    pub fn gitRev(): ([]const u8)? { return if (_.kind == .Detailed) _.detailed.rev else null; }

    pub fn isCratesIo(): !bool {
        return switch (_.kind) {
            .Simple => true,
            .Detailed => _.detailed.path == null && _.detailed.registry == null &&
                _.detailed.registry_index == null && _.detailed.git == null &&
                _.detailed.tag == null && _.detailed.branch == null && _.detailed.rev == null,
            .Inherited => CargoTomlError.InheritedUnknownValue,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !Dependency {
        return switch (_.kind) {
            .Simple => try Dependency.fromSimple(alloc, _.simple_version),
            .Inherited => Dependency.fromInherited(try _.inherited_detail.clone(alloc)),
            .Detailed => Dependency.fromDetailed(try _.detailed.clone(alloc)),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Simple => { if (_.simple_version.len > 0) { unsafe { alloc.free(_.simple_version); } _.simple_version = ""; } },
            .Inherited => _.inherited_detail.deinit(alloc),
            .Detailed => _.detailed.deinit(alloc),
        }
        _.kind = .Simple;
    }
}

pub type DepsSet = OrderedMap<Dependency>;

pub fn depsSetHasInherited(deps: DepsSet): bool {
    for (e of deps.entries.items) {
        if (e.value.kind == .Inherited) return true;
    }
    return false;
}

pub struct Target {
    dependencies: DepsSet = DepsSet.init(),
    dev_dependencies: DepsSet = DepsSet.init(),
    build_dependencies: DepsSet = DepsSet.init(),

    pub static fn init(): Target { return Target {}; }

    pub fn hasInherited(): bool {
        return depsSetHasInherited(_.dependencies) ||
            depsSetHasInherited(_.dev_dependencies) ||
            depsSetHasInherited(_.build_dependencies);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.dependencies.deinit(alloc);
        _.dev_dependencies.deinit(alloc);
        _.build_dependencies.deinit(alloc);
    }
}

pub type TargetDepsSet = OrderedMap<Target>;
pub type FeatureSet = OrderedMap<StringList>;
pub type PatchSet = OrderedMap<DepsSet>;

// ============================================================================
// Workspace, Package & Manifest
// ============================================================================

pub struct PackageTemplate {
    authors: StringList? = null,
    categories: StringList? = null,
    description: ([]const u8)? = null,
    documentation: ([]const u8)? = null,
    edition: Edition? = null,
    exclude: StringList? = null,
    homepage: ([]const u8)? = null,
    include: StringList? = null,
    keywords: StringList? = null,
    license: ([]const u8)? = null,
    license_file: ([]const u8)? = null,
    publish: Publish = Publish.defaultVal(),
    readme: OptionalFile = OptionalFile.defaultVal(),
    repository: ([]const u8)? = null,
    rust_version: ([]const u8)? = null,
    version: ([]const u8)? = null,

    pub static fn init(): PackageTemplate { return PackageTemplate {}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.authors != null) { _.authors.?.deinit(alloc); _.authors = null; }
        if (_.categories != null) { _.categories.?.deinit(alloc); _.categories = null; }
        if (v := _.description) { if (v.len > 0) unsafe { alloc.free(v); } _.description = null; }
        if (v := _.documentation) { if (v.len > 0) unsafe { alloc.free(v); } _.documentation = null; }
        if (_.exclude != null) { _.exclude.?.deinit(alloc); _.exclude = null; }
        if (v := _.homepage) { if (v.len > 0) unsafe { alloc.free(v); } _.homepage = null; }
        if (_.include != null) { _.include.?.deinit(alloc); _.include = null; }
        if (_.keywords != null) { _.keywords.?.deinit(alloc); _.keywords = null; }
        if (v := _.license) { if (v.len > 0) unsafe { alloc.free(v); } _.license = null; }
        if (v := _.license_file) { if (v.len > 0) unsafe { alloc.free(v); } _.license_file = null; }
        _.publish.deinit(alloc);
        _.readme.deinit(alloc);
        if (v := _.repository) { if (v.len > 0) unsafe { alloc.free(v); } _.repository = null; }
        if (v := _.rust_version) { if (v.len > 0) unsafe { alloc.free(v); } _.rust_version = null; }
        if (v := _.version) { if (v.len > 0) unsafe { alloc.free(v); } _.version = null; }
    }
}

pub struct Workspace {
    members: StringList = StringList.init(),
    default_members: StringList = StringList.init(),
    package: PackageTemplate? = null,
    exclude: StringList = StringList.init(),
    metadata: RawValueMap? = null,
    resolver: Resolver? = null,
    dependencies: DepsSet = DepsSet.init(),
    lints: LintGroups = LintGroups.init(),

    pub static fn init(): Workspace { return Workspace {}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.members.deinit(alloc);
        _.default_members.deinit(alloc);
        if (_.package != null) { _.package.?.deinit(alloc); _.package = null; }
        _.exclude.deinit(alloc);
        if (_.metadata != null) { _.metadata.?.deinit(alloc); _.metadata = null; }
        _.dependencies.deinit(alloc);
        _.lints.deinit(alloc);
    }
}

pub struct Package {
    name: []const u8 = "",
    version: Inheritable<[]const u8> = Inheritable<[]const u8>.inherited(),
    edition: Inheritable<Edition> = Inheritable<Edition>.setVal(.E2015),
    rust_version: (Inheritable<[]const u8>)? = null,
    build: OptionalFile? = null,
    workspace: ([]const u8)? = null,
    authors: Inheritable<StringList> = Inheritable<StringList>.setVal(StringList.init()),
    links: ([]const u8)? = null,
    description: (Inheritable<[]const u8>)? = null,
    homepage: (Inheritable<[]const u8>)? = null,
    documentation: (Inheritable<[]const u8>)? = null,
    readme: Inheritable<OptionalFile> = Inheritable<OptionalFile>.setVal(OptionalFile.defaultVal()),
    keywords: Inheritable<StringList> = Inheritable<StringList>.setVal(StringList.init()),
    categories: Inheritable<StringList> = Inheritable<StringList>.setVal(StringList.init()),
    exclude: Inheritable<StringList> = Inheritable<StringList>.setVal(StringList.init()),
    include: Inheritable<StringList> = Inheritable<StringList>.setVal(StringList.init()),
    license: (Inheritable<[]const u8>)? = null,
    license_file: (Inheritable<[]const u8>)? = null,
    repository: (Inheritable<[]const u8>)? = null,
    default_run: ([]const u8)? = null,
    autolib: bool = true,
    autobins: bool = true,
    autoexamples: bool = true,
    autotests: bool = true,
    autobenches: bool = true,
    publish: Inheritable<Publish> = Inheritable<Publish>.setVal(Publish.defaultVal()),
    resolver: Resolver? = null,
    metadata: RawValueMap? = null,

    pub static fn init(alloc: std.mem.Allocator, pkg_name: []const u8, pkg_version: []const u8): !Package {
        const name_dup = try unsafe { alloc.dupe(u8, pkg_name) };
        errdefer { unsafe { alloc.free(name_dup); } }
        return Package {
            name: name_dup,
            version: Inheritable<[]const u8>.setVal(try unsafe { alloc.dupe(u8, pkg_version) }),
            edition: Inheritable<Edition>.setVal(.E2021),
        };
    }

    pub fn getName(): []const u8 { return _.name; }
    pub fn getVersion(): ![]const u8 { return try _.version.get(); }
    pub fn getEdition(): !Edition { return try _.edition.get(); }
    pub fn getAuthors(): ![]const []const u8 { const v = try _.authors.get(); return v.slice(); }
    pub fn getCategories(): ![]const []const u8 { const v = try _.categories.get(); return v.slice(); }
    pub fn getKeywords(): ![]const []const u8 { const v = try _.keywords.get(); return v.slice(); }
    pub fn getExclude(): ![]const []const u8 { const v = try _.exclude.get(); return v.slice(); }
    pub fn getInclude(): ![]const []const u8 { const v = try _.include.get(); return v.slice(); }
    pub fn getDescription(): !([]const u8)? { return if (d := _.description) try d.get() else null; }
    pub fn getDocumentation(): !([]const u8)? { return if (d := _.documentation) try d.get() else null; }
    pub fn getHomepage(): !([]const u8)? { return if (d := _.homepage) try d.get() else null; }
    pub fn getLicense(): !([]const u8)? { return if (d := _.license) try d.get() else null; }
    pub fn getLicenseFile(): !([]const u8)? { return if (d := _.license_file) try d.get() else null; }
    pub fn getRepository(): !([]const u8)? { return if (d := _.repository) try d.get() else null; }
    pub fn getRustVersion(): !([]const u8)? { return if (d := _.rust_version) try d.get() else null; }
    pub fn getPublish(): !Publish { return try _.publish.get(); }
    pub fn getReadme(): !OptionalFile { return try _.readme.get(); }
    pub fn getLinks(): ([]const u8)? { return _.links; }

    pub fn needsWorkspaceInheritance(): bool {
        if (!_.authors.isSet() || !_.categories.isSet() || !_.edition.isSet() ||
            !_.exclude.isSet() || !_.include.isSet() || !_.keywords.isSet() ||
            !_.version.isSet() || !_.publish.isSet() || !_.readme.isSet()) return true;
        if (d := _.description) { if (!d.isSet()) return true; }
        if (d := _.documentation) { if (!d.isSet()) return true; }
        if (d := _.homepage) { if (!d.isSet()) return true; }
        if (d := _.license) { if (!d.isSet()) return true; }
        if (d := _.license_file) { if (!d.isSet()) return true; }
        if (d := _.repository) { if (!d.isSet()) return true; }
        if (d := _.rust_version) { if (!d.isSet()) return true; }
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = ""; }
        deinitInheritableString(alloc, &_.version);
        deinitOptInheritableString(alloc, &_.rust_version);
        if (_.build != null) { _.build.?.deinit(alloc); _.build = null; }
        if (w := _.workspace) { if (w.len > 0) unsafe { alloc.free(w); } _.workspace = null; }
        if (_.authors.isSet()) { _.authors.value.?.deinit(alloc); _.authors.value = null; }
        if (l := _.links) { if (l.len > 0) unsafe { alloc.free(l); } _.links = null; }
        deinitOptInheritableString(alloc, &_.description);
        deinitOptInheritableString(alloc, &_.homepage);
        deinitOptInheritableString(alloc, &_.documentation);
        if (_.readme.isSet()) { _.readme.value.?.deinit(alloc); _.readme.value = null; }
        if (_.keywords.isSet()) { _.keywords.value.?.deinit(alloc); _.keywords.value = null; }
        if (_.categories.isSet()) { _.categories.value.?.deinit(alloc); _.categories.value = null; }
        if (_.exclude.isSet()) { _.exclude.value.?.deinit(alloc); _.exclude.value = null; }
        if (_.include.isSet()) { _.include.value.?.deinit(alloc); _.include.value = null; }
        deinitOptInheritableString(alloc, &_.license);
        deinitOptInheritableString(alloc, &_.license_file);
        deinitOptInheritableString(alloc, &_.repository);
        if (dr := _.default_run) { if (dr.len > 0) unsafe { alloc.free(dr); } _.default_run = null; }
        if (_.publish.isSet()) { _.publish.value.?.deinit(alloc); _.publish.value = null; }
        if (_.metadata != null) { _.metadata.?.deinit(alloc); _.metadata = null; }
    }
}

pub struct Manifest {
    package: Package? = null,
    workspace: Workspace? = null,
    dependencies: DepsSet = DepsSet.init(),
    dev_dependencies: DepsSet = DepsSet.init(),
    build_dependencies: DepsSet = DepsSet.init(),
    target: TargetDepsSet = TargetDepsSet.init(),
    features: FeatureSet = FeatureSet.init(),
    replace: DepsSet = DepsSet.init(),
    patch: PatchSet = PatchSet.init(),
    lib: Product? = null,
    profile: Profiles = Profiles.init(),
    badges: Badges = Badges.init(),
    bin: std.ArrayList(Product) = .empty,
    bench: std.ArrayList(Product) = .empty,
    test_products: std.ArrayList(Product) = .empty,
    example: std.ArrayList(Product) = .empty,
    lints: Inheritable<LintGroups> = Inheritable<LintGroups>.setVal(LintGroups.init()),

    pub static fn init(): Manifest { return Manifest {}; }

    pub fn needsWorkspaceInheritance(): bool {
        if (pkg := _.package) { if (pkg.needsWorkspaceInheritance()) return true; }
        if (!_.lints.isSet()) return true;
        return _.anyDepInherited();
    }

    pub fn anyDepInherited(): bool {
        if (depsSetHasInherited(_.dependencies) ||
            depsSetHasInherited(_.build_dependencies) ||
            depsSetHasInherited(_.dev_dependencies)) return true;
        for (te of _.target.entries.items) {
            if (te.value.hasInherited()) return true;
        }
        return false;
    }

    pub fn getPackage(): Package { return _.package ?? @panic("not a package"); }
    pub fn getLints(): !LintGroups { return try _.lints.get(); }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.package != null) { _.package.?.deinit(alloc); _.package = null; }
        if (_.workspace != null) { _.workspace.?.deinit(alloc); _.workspace = null; }
        _.dependencies.deinit(alloc);
        _.dev_dependencies.deinit(alloc);
        _.build_dependencies.deinit(alloc);
        _.target.deinit(alloc);
        _.features.deinit(alloc);
        _.replace.deinit(alloc);
        _.patch.deinit(alloc);
        if (_.lib != null) { _.lib.?.deinit(alloc); _.lib = null; }
        _.profile.deinit(alloc);
        _.badges.deinit(alloc);
        for (*p of _.bin.items) { p.deinit(alloc); }
        _.bin.deinit(alloc);
        for (*p of _.bench.items) { p.deinit(alloc); }
        _.bench.deinit(alloc);
        for (*p of _.test_products.items) { p.deinit(alloc); }
        _.test_products.deinit(alloc);
        for (*p of _.example.items) { p.deinit(alloc); }
        _.example.deinit(alloc);
        if (_.lints.isSet()) { _.lints.value.?.deinit(alloc); _.lints.value = null; }
    }
}
