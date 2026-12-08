// `VERGEN_CARGO_*` instruction generator (1:1 port of `src/feature/cargo.rs`).
const std = @import("std");
import { RegexLite } from "regex-lite";
import {
    CARGO_DEBUG,
    CARGO_FEATURES,
    CARGO_OPT_LEVEL,
    CARGO_TARGET_TRIPLE,
    CARGO_DEPENDENCIES,
    VergenKey,
    VergenError,
    EnvStore,
} from "./constants.cp";
import {
    DefaultConfig,
    CargoRustcEnvMap,
    CargoWarning,
    CargoRerunIfChanged,
    addMapEntry,
    addUnavailableMapEntry,
} from "./emitter.cp";

/// Dependency classification mirroring `cargo_metadata::DependencyKind`.
pub enum DependencyKind {
    Normal,
    Development,
    Build,
    Unknown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            DependencyKind.Normal => "normal",
            DependencyKind.Development => "dev",
            DependencyKind.Build => "build",
            DependencyKind.Unknown => "unknown",
        };
    }
}

/// A resolved Cargo dependency entry for `VERGEN_CARGO_DEPENDENCIES`.
pub struct DependencyEntry {
    pub name: []const u8,
    pub version: []const u8,
    pub kind: DependencyKind = DependencyKind.Normal,
}

/// Builder for `Cargo` configuration (`VERGEN_CARGO_*` instructions).
pub struct CargoBuilder {
    all_flag: bool = false,
    opt_debug: bool? = null,
    opt_features: bool? = null,
    opt_opt_level: bool? = null,
    opt_target_triple: bool? = null,
    opt_dependencies: bool? = null,
    opt_name_filter: ([]const u8)? = null,
    opt_dep_kind_filter: DependencyKind? = null,
    opt_dep_entries: []const DependencyEntry = &.{},

    pub static fn init(): CargoBuilder {
        return CargoBuilder{};
    }

    /// Enable all standard `VERGEN_CARGO_*` flags by default.
    pub fn all(*_): *CargoBuilder {
        _.all_flag = true;
        return _;
    }

    /// Enable or disable `VERGEN_CARGO_DEBUG`.
    pub fn debug(*_, enable: bool): *CargoBuilder {
        _.opt_debug = enable;
        return _;
    }

    /// Enable or disable `VERGEN_CARGO_FEATURES`.
    pub fn features(*_, enable: bool): *CargoBuilder {
        _.opt_features = enable;
        return _;
    }

    /// Enable or disable `VERGEN_CARGO_OPT_LEVEL`.
    pub fn optLevel(*_, enable: bool): *CargoBuilder {
        _.opt_opt_level = enable;
        return _;
    }

    /// Enable or disable `VERGEN_CARGO_TARGET_TRIPLE`.
    pub fn targetTriple(*_, enable: bool): *CargoBuilder {
        _.opt_target_triple = enable;
        return _;
    }

    /// Enable or disable `VERGEN_CARGO_DEPENDENCIES`.
    pub fn dependencies(*_, enable: bool): *CargoBuilder {
        _.opt_dependencies = enable;
        return _;
    }

    /// Filter emitted dependencies using a regular expression against dependency names.
    pub fn nameFilter(*_, pattern: []const u8): *CargoBuilder {
        _.opt_name_filter = pattern;
        return _;
    }

    /// Filter emitted dependencies by `DependencyKind`.
    pub fn depKindFilter(*_, kind: DependencyKind): *CargoBuilder {
        _.opt_dep_kind_filter = kind;
        return _;
    }

    /// Provide explicit dependency metadata entries to format for `VERGEN_CARGO_DEPENDENCIES`.
    pub fn withDependencyEntries(*_, entries: []const DependencyEntry): *CargoBuilder {
        _.opt_dep_entries = entries;
        return _;
    }

    /// Finalize into a `Cargo` configuration.
    pub fn build(): Cargo {
        return Cargo{
            .all = _.all_flag,
            .debug = _.opt_debug orelse _.all_flag,
            .features = _.opt_features orelse _.all_flag,
            .opt_level = _.opt_opt_level orelse _.all_flag,
            .target_triple = _.opt_target_triple orelse _.all_flag,
            .dependencies = _.opt_dependencies orelse false,
            .name_filter = _.opt_name_filter,
            .dep_kind_filter = _.opt_dep_kind_filter,
            .dep_entries = _.opt_dep_entries,
        };
    }
}

/// Configuration for `VERGEN_CARGO_*` build-time instructions.
pub struct Cargo {
    pub all: bool = false,
    pub debug: bool = false,
    pub features: bool = false,
    pub opt_level: bool = false,
    pub target_triple: bool = false,
    pub dependencies: bool = false,
    pub name_filter: ([]const u8)? = null,
    pub dep_kind_filter: DependencyKind? = null,
    pub dep_entries: []const DependencyEntry = &.{},

    pub static fn builder(): CargoBuilder {
        return CargoBuilder.init();
    }

    /// Convenience method: enable `debug`, `features`, `opt_level`, and `target_triple`.
    pub static fn allCargo(): Cargo {
        let b = CargoBuilder.init();
        return b.all().build();
    }

    pub static fn allBuilder(): CargoBuilder {
        let b = CargoBuilder.init();
        * = b.all();
        return b;
    }

    pub fn any(): bool {
        return _.debug || _.features || _.opt_level || _.target_triple || _.dependencies;
    }

    /// Populate `VERGEN_CARGO_*` entries into `env_map` and `warnings`.
    pub fn addEntries(
        alloc: std.mem.Allocator,
        config: DefaultConfig,
        env_store: *const EnvStore,
        env_map: *CargoRustcEnvMap,
        warnings: *CargoWarning,
        rerun: *CargoRerunIfChanged,
    ): !void {
        * = rerun;
        if (!_.any()) return;

        if (_.debug) {
            if (ov := env_store.get(CARGO_DEBUG)) {
                addMapEntry(alloc, VergenKey.CargoDebug, ov, env_map)?;
            } else if (v := env_store.get("DEBUG")) {
                addMapEntry(alloc, VergenKey.CargoDebug, v, env_map)?;
            } else if (config.fail_on_error) {
                return VergenError.MissingCargoEnv;
            } else {
                addUnavailableMapEntry(alloc, VergenKey.CargoDebug, env_map, warnings)?;
            }
        }

        if (_.features) {
            if (ov := env_store.get(CARGO_FEATURES)) {
                addMapEntry(alloc, VergenKey.CargoFeatures, ov, env_map)?;
            } else {
                const feat_str = collectCargoFeatures(alloc, env_store)?;
                defer alloc.free(feat_str);
                addMapEntry(alloc, VergenKey.CargoFeatures, feat_str, env_map)?;
            }
        }

        if (_.opt_level) {
            if (ov := env_store.get(CARGO_OPT_LEVEL)) {
                addMapEntry(alloc, VergenKey.CargoOptLevel, ov, env_map)?;
            } else if (v := env_store.get("OPT_LEVEL")) {
                addMapEntry(alloc, VergenKey.CargoOptLevel, v, env_map)?;
            } else if (config.fail_on_error) {
                return VergenError.MissingCargoEnv;
            } else {
                addUnavailableMapEntry(alloc, VergenKey.CargoOptLevel, env_map, warnings)?;
            }
        }

        if (_.target_triple) {
            if (ov := env_store.get(CARGO_TARGET_TRIPLE)) {
                addMapEntry(alloc, VergenKey.CargoTargetTriple, ov, env_map)?;
            } else if (v := env_store.get("TARGET")) {
                addMapEntry(alloc, VergenKey.CargoTargetTriple, v, env_map)?;
            } else if (config.fail_on_error) {
                return VergenError.MissingCargoEnv;
            } else {
                addUnavailableMapEntry(alloc, VergenKey.CargoTargetTriple, env_map, warnings)?;
            }
        }

        if (_.dependencies) {
            if (ov := env_store.get(CARGO_DEPENDENCIES)) {
                addMapEntry(alloc, VergenKey.CargoDependencies, ov, env_map)?;
            } else {
                const dep_str = formatDependencies(
                    alloc,
                    _.dep_entries,
                    _.name_filter,
                    _.dep_kind_filter,
                )?;
                defer alloc.free(dep_str);
                addMapEntry(alloc, VergenKey.CargoDependencies, dep_str, env_map)?;
            }
        }
    }
}

/// Collect all `CARGO_FEATURE_*` variables, normalize to lowercase kebab-case (`_` -> `-`),
/// sort lexicographically, and join with `,`.
pub fn collectCargoFeatures(alloc: std.mem.Allocator, env_store: *const EnvStore): ![]u8 {
    const prefix = "CARGO_FEATURE_";
    let raw_pairs = env_store.collectWithPrefix(alloc, prefix)?;
    defer raw_pairs.deinit(alloc);

    let names: std.ArrayList([]u8) = .empty;
    defer {
        for (n of names.items) alloc.free(n);
        names.deinit(alloc);
    }

    for (pair of raw_pairs.items) {
        const suffix = pair.key[prefix.len..];
        let norm = alloc.alloc(u8, suffix.len)?;
        let i: usize = 0;
        while (i < suffix.len) : (i += 1) {
            const c = suffix[i];
            if (c >= 'A' && c <= 'Z') {
                norm[i] = c + 32;
            } else if (c == '_') {
                norm[i] = '-';
            } else {
                norm[i] = c;
            }
        }
        names.append(alloc, norm)?;
    }

    sortStringSlices(names.items);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let idx: usize = 0;
    while (idx < names.items.len) : (idx += 1) {
        if (idx > 0) out.append(alloc, ',')?;
        out.appendSlice(alloc, names.items[idx])?;
    }
    return out.toOwnedSlice(alloc);
}

/// Format dependency entries as sorted, comma-separated `name version` pairs after
/// applying optional `name_filter` (regex) and `dep_kind_filter`.
pub fn formatDependencies(
    alloc: std.mem.Allocator,
    entries: []const DependencyEntry,
    name_filter: ([]const u8)?,
    dep_kind_filter: DependencyKind?,
): ![]u8 {
    let re_opt: RegexLite? = null;
    if (pat := name_filter) {
        const compiled = RegexLite.compile(pat);
        if (!compiled.isOk()) return VergenError.InvalidRegexFilter;
        re_opt = compiled;
    }

    let formatted: std.ArrayList([]u8) = .empty;
    defer {
        for (s of formatted.items) alloc.free(s);
        formatted.deinit(alloc);
    }

    for (entry of entries) {
        if (kf := dep_kind_filter) {
            if (entry.kind != kf) continue;
        }
        if (re := re_opt) {
            if (!re.isMatch(entry.name)) continue;
        }
        const line = std.fmt.allocPrint(alloc, "{s} {s}", .{ entry.name, entry.version })?;
        formatted.append(alloc, line)?;
    }

    sortStringSlices(formatted.items);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < formatted.items.len) : (i += 1) {
        if (i > 0) out.append(alloc, ',')?;
        out.appendSlice(alloc, formatted.items[i])?;
    }
    return out.toOwnedSlice(alloc);
}

/// In-place insertion sort for byte slices (deterministic lexicographical order).
fn sortStringSlices(items: [][]u8) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, items[j - 1], key) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}
