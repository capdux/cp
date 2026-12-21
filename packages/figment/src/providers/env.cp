// `Env` provider: sources configuration values from environment variables
// with case-insensitive filtering, prefix stripping, key splitting, mapping,
// and structured value parsing.
// Mirrors `figment::providers::Env`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, trim } from "cap:ascii";
import { Uncased, UncasedStr, uncasedStartsWith, toLowerAlloc, toUpperAlloc } from "../uncased.cp";
import { Profile } from "../profile.cp";
import { Metadata } from "../metadata.cp";
import { Value, FigmentDict, ProfileMap } from "../value/value.cp";
import { parseValue } from "../value/parse.cp";
import { coalesceDict } from "../coalesce.cp";
import { nest } from "../util.cp";
import { ProviderData, ProviderBundle } from "../provider.cp";

/// A `(key, value)` environment variable pair yielded by `Env.iter()`.
pub struct EnvEntry {
    key: Uncased = Uncased.empty(),
    value: []const u8 = "",
    value_owned: bool = false,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        if (_.value_owned && _.value.len > 0) {
            unsafe { alloc.free(_.value); }
        }
        _.value = "";
        _.value_owned = false;
    }
}

/// An in-memory environment overlay used by `Jail` for deterministic, isolated
/// environment variable testing without mutating global OS state unpredictably.
pub struct EnvOverlayEntry {
    key: []const u8 = "",
    value: []const u8 = "",
}

let g_env_overlay_active: bool = false;
let g_env_overlay_keys: [256][]const u8 = [""; 256];
let g_env_overlay_vals: [256][]const u8 = [""; 256];
let g_env_overlay_count: usize = 0;

/// Activates the in-memory environment overlay (used by `Jail`).
pub fn activateEnvOverlay() {
    g_env_overlay_active = true;
    g_env_overlay_count = 0;
}

/// Deactivates the in-memory environment overlay and clears its entries.
pub fn deactivateEnvOverlay() {
    g_env_overlay_active = false;
    g_env_overlay_count = 0;
}

/// Clears all entries in the active environment overlay.
pub fn clearEnvOverlay() {
    g_env_overlay_count = 0;
}

/// Sets a key/value pair in the active environment overlay.
pub fn setEnvOverlay(key: []const u8, val: []const u8) {
    let i: usize = 0;
    while (i < g_env_overlay_count) : (i += 1) {
        if (std.mem.eql(u8, g_env_overlay_keys[i], key)) {
            g_env_overlay_vals[i] = val;
            return;
        }
    }
    if (g_env_overlay_count < 256) {
        g_env_overlay_keys[g_env_overlay_count] = key;
        g_env_overlay_vals[g_env_overlay_count] = val;
        g_env_overlay_count += 1;
    }
}

/// Removes a key from the active environment overlay.
pub fn removeEnvOverlay(key: []const u8) {
    let i: usize = 0;
    while (i < g_env_overlay_count) : (i += 1) {
        if (std.mem.eql(u8, g_env_overlay_keys[i], key)) {
            let j = i;
            while (j + 1 < g_env_overlay_count) : (j += 1) {
                g_env_overlay_keys[j] = g_env_overlay_keys[j + 1];
                g_env_overlay_vals[j] = g_env_overlay_vals[j + 1];
            }
            g_env_overlay_count -= 1;
            return;
        }
    }
}

/// Returns `true` if the in-memory environment overlay is currently active.
pub fn isEnvOverlayActive(): bool {
    return g_env_overlay_active;
}

/// Returns the number of variables currently in the environment overlay.
pub fn envOverlayCount(): usize {
    return g_env_overlay_count;
}

/// Callback types for custom `Env.filter`, `Env.map`, and `Env.filterMap`.
pub type EnvFilterFn = *const fn (UncasedStr) bool;
pub type EnvMapFn = *const fn (std.mem.Allocator, UncasedStr) anyerror!Uncased;
pub type EnvFilterMapFn = *const fn (std.mem.Allocator, UncasedStr) anyerror!Uncased?;

/// Internal transformation step chained on an `Env` provider.
pub enum EnvStepKind {
    Prefix,
    Split,
    Ignore,
    Only,
    FilterFn,
    MapFn,
    FilterMapFn,
}

pub struct EnvStep {
    kind: EnvStepKind = .Prefix,
    pattern: []const u8 = "",
    keys: []const []const u8 = [],
    filter_fn: EnvFilterFn? = null,
    map_fn: EnvMapFn? = null,
    filter_map_fn: EnvFilterMapFn? = null,
}

/// Replaces all occurrences of `needle` in `haystack` with `replacement`.
fn replaceAllAlloc(alloc: std.mem.Allocator, haystack: []const u8, needle: []const u8, replacement: []const u8): ([]u8)! {
    if (needle.len == 0) {
        return unsafe { alloc.dupe(u8, haystack) };
    }
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < haystack.len) {
        if (i + needle.len <= haystack.len && std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            out.appendSlice(replacement)?;
            i += needle.len;
        } else {
            out.appendByte(haystack[i])?;
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Checks if a key has any empty dot-separated segment (e.g. `""`, `".a"`, `"a."`, `"a..b"`).
fn hasEmptyDotSegment(key: []const u8): bool {
    if (key.len == 0) return true;
    let it = std.mem.splitScalar(u8, key, '.');
    while (seg := it.next()) {
        if (seg.len == 0) return true;
    }
    return false;
}

/// A `Provider` that sources its values from environment variables.
pub struct Env {
    /// Chain of filter/map/split/prefix/only/ignore steps (up to 16 chained operations).
    steps: [16]EnvStep = [EnvStep{}; 16],
    step_count: usize = 0,
    /// Target profile (defaults to `Profile.Default()`).
    target_profile: Profile = Profile.Default(),
    /// Prefix recorded for metadata naming.
    prefix_name: ([]const u8)? = null,
    /// Whether to lowercase emitted keys (defaults to `true`).
    do_lowercase: bool = true,
    /// Optional explicit custom environment source (overrides OS env & overlay when set).
    custom_entries: ([]const EnvOverlayEntry)? = null,

    /// Constructs an `Env` provider that does not filter or map any environment variables.
    static fn raw(): Env {
        return Env{};
    }

    /// Constructs an `Env` provider that filters to variables starting with `prefix`
    /// (case-insensitive) and strips the prefix.
    static fn prefixed(prefix: []const u8): Env {
        let e = Env.raw();
        e.prefix_name = prefix;
        return e.pushStep(EnvStep{ kind: .Prefix, pattern: prefix });
    }

    fn copySelf(): Env {
        return Env{
            steps: _.steps,
            step_count: _.step_count,
            target_profile: _.target_profile,
            prefix_name: _.prefix_name,
            do_lowercase: _.do_lowercase,
            custom_entries: _.custom_entries,
        };
    }

    fn pushStep(step: EnvStep): Env {
        let copy = _.copySelf();
        if (copy.step_count < 16) {
            copy.steps[copy.step_count] = step;
            copy.step_count += 1;
        }
        return copy;
    }

    /// Chains a custom filter predicate on keys.
    fn filter(f: EnvFilterFn): Env {
        return _.pushStep(EnvStep{ kind: .FilterFn, filter_fn: f });
    }

    /// Chains a custom mapping function on keys.
    fn map(f: EnvMapFn): Env {
        return _.pushStep(EnvStep{ kind: .MapFn, map_fn: f });
    }

    /// Chains a custom filter-map function on keys.
    fn filterMap(f: EnvFilterMapFn): Env {
        return _.pushStep(EnvStep{ kind: .FilterMapFn, filter_map_fn: f });
    }

    /// Splits each key at `pattern` by replacing `pattern` with `"."` for nesting.
    fn split(pattern: []const u8): Env {
        return _.pushStep(EnvStep{ kind: .Split, pattern: pattern });
    }

    /// Filters out all environment variable keys matching any entry in `keys` (case-insensitive).
    fn ignore(keys: []const []const u8): Env {
        return _.pushStep(EnvStep{ kind: .Ignore, keys: keys });
    }

    /// Retains only environment variable keys matching an entry in `keys` (case-insensitive).
    fn only(keys: []const []const u8): Env {
        return _.pushStep(EnvStep{ kind: .Only, keys: keys });
    }

    /// Sets whether emitted keys are lowercased (defaults to `true`).
    fn lowercase(enabled: bool): Env {
        let copy = _.copySelf();
        copy.do_lowercase = enabled;
        return copy;
    }

    /// Sets the target profile to emit configuration data into.
    fn profile(p: Profile): Env {
        let copy = _.copySelf();
        copy.target_profile = p;
        return copy;
    }

    /// Sets the target profile by name.
    fn profileName(name: []const u8): Env {
        return _.profile(Profile.constNew(name));
    }

    /// Emits configuration data into `Profile.Global()`.
    fn global(): Env {
        return _.profile(Profile.Global());
    }

    /// Attaches an explicit slice of environment entries instead of reading OS env.
    fn withEntries(entries: []const EnvOverlayEntry): Env {
        let copy = _.copySelf();
        copy.custom_entries = entries;
        return copy;
    }

    /// Applies the transformation pipeline to a single raw key.
    fn transformKey(alloc: std.mem.Allocator, raw_key: []const u8): Uncased?! {
        const trimmed_raw = trim(raw_key);
        if (trimmed_raw.len == 0) return null;

        let cur = Uncased.fromOwned(alloc, trimmed_raw)?;
        errdefer cur.deinit(alloc);

        let i: usize = 0;
        while (i < _.step_count) : (i += 1) {
            const step = _.steps[i];
            switch (step.kind) {
                .Prefix => {
                    if (!uncasedStartsWith(cur.asStr(), step.pattern)) {
                        cur.deinit(alloc);
                        return null;
                    }
                    const rest = cur.asStr()[step.pattern.len..cur.asStr().len];
                    const next_u = Uncased.fromOwned(alloc, rest)?;
                    cur.deinit(alloc);
                    cur = next_u;
                },
                .Split => {
                    const replaced = replaceAllAlloc(alloc, cur.asStr(), step.pattern, ".")?;
                    cur.deinit(alloc);
                    cur = Uncased.adopt(replaced);
                },
                .Ignore => {
                    let matched: bool = false;
                    for (k of step.keys) {
                        if (eqIgnoreCase(cur.asStr(), k)) {
                            matched = true;
                            break;
                        }
                    }
                    if (matched) {
                        cur.deinit(alloc);
                        return null;
                    }
                },
                .Only => {
                    let matched: bool = false;
                    for (k of step.keys) {
                        if (eqIgnoreCase(cur.asStr(), k)) {
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) {
                        cur.deinit(alloc);
                        return null;
                    }
                },
                .FilterFn => {
                    if (f := step.filter_fn) {
                        if (!f(cur.asUncasedStr())) {
                            cur.deinit(alloc);
                            return null;
                        }
                    }
                },
                .MapFn => {
                    if (f := step.map_fn) {
                        const mapped = f(alloc, cur.asUncasedStr())?;
                        cur.deinit(alloc);
                        cur = mapped;
                    }
                },
                .FilterMapFn => {
                    if (f := step.filter_map_fn) {
                        const mapped_opt = f(alloc, cur.asUncasedStr())?;
                        cur.deinit(alloc);
                        if (m := mapped_opt) {
                            cur = m;
                        } else {
                            return null;
                        }
                    }
                },
            }
        }

        const final_trimmed = trim(cur.asStr());
        if (hasEmptyDotSegment(final_trimmed)) {
            cur.deinit(alloc);
            return null;
        }

        if (_.do_lowercase) {
            const lower = toLowerAlloc(alloc, final_trimmed)?;
            cur.deinit(alloc);
            return Uncased.adopt(lower);
        }
        const exact = unsafe { alloc.dupe(u8, final_trimmed) }?;
        cur.deinit(alloc);
        return Uncased.adopt(exact);
    }

    /// Collects all matching `(key, value)` pairs from the active environment source.
    fn iter(alloc: std.mem.Allocator): std.ArrayList(EnvEntry)! {
        let out = std.ArrayList(EnvEntry).empty;
        errdefer {
            for (*e of out.items) e.deinit(alloc);
            out.deinit(alloc);
        }

        if (custom := _.custom_entries) {
            for (entry of custom) {
                if (entry.key.len == 0) continue;
                const k_opt = _.transformKey(alloc, entry.key)?;
                if (k := k_opt) {
                    const v = unsafe { alloc.dupe(u8, entry.value) }?;
                    out.append(alloc, EnvEntry{ key: k, value: v, value_owned: true })?;
                }
            }
            return out;
        }

        if (g_env_overlay_active) {
            let idx: usize = 0;
            while (idx < g_env_overlay_count) : (idx += 1) {
                const raw_k = g_env_overlay_keys[idx];
                const raw_v = g_env_overlay_vals[idx];
                if (raw_k.len == 0) continue;
                const k_opt = _.transformKey(alloc, raw_k)?;
                if (k := k_opt) {
                    const v = unsafe { alloc.dupe(u8, raw_v) }?;
                    out.append(alloc, EnvEntry{ key: k, value: v, value_owned: true })?;
                }
            }
            return out;
        }

        // Fallback: read live POSIX process environment via `std.c.environ`
        let idx: usize = 0;
        const envp = std.c.environ;
        while (true) : (idx += 1) {
            const entry_opt = unsafe { envp[idx] };
            const entry = entry_opt orelse break;
            const span = std.mem.span(entry);
            const eq_pos = std.mem.indexOfScalar(u8, span, '=') orelse continue;
            const raw_k = span[0..eq_pos];
            if (raw_k.len == 0) continue;
            const raw_v = span[eq_pos + 1 .. span.len];
            const k_opt = _.transformKey(alloc, raw_k)?;
            if (k := k_opt) {
                const v = unsafe { alloc.dupe(u8, raw_v) }?;
                out.append(alloc, EnvEntry{ key: k, value: v, value_owned: true })?;
            }
        }
        return out;
    }

    /// Case-insensitive lookup of a single environment variable by `name`.
    static fn getVar(alloc: std.mem.Allocator, name: []const u8): ([]u8)?! {
        if (g_env_overlay_active) {
            let idx: usize = 0;
            while (idx < g_env_overlay_count) : (idx += 1) {
                if (eqIgnoreCase(trim(g_env_overlay_keys[idx]), name)) {
                    return unsafe { alloc.dupe(u8, trim(g_env_overlay_vals[idx])) }?;
                }
            }
            return null;
        }

        let idx: usize = 0;
        const envp = std.c.environ;
        while (true) : (idx += 1) {
            const entry_opt = unsafe { envp[idx] };
            const entry = entry_opt orelse break;
            const span = std.mem.span(entry);
            const eq_pos = std.mem.indexOfScalar(u8, span, '=') orelse continue;
            if (eqIgnoreCase(trim(span[0..eq_pos]), name)) {
                return unsafe { alloc.dupe(u8, trim(span[eq_pos + 1 .. span.len])) }?;
            }
        }
        return null;
    }

    /// Case-insensitive lookup of an environment variable with a default fallback.
    static fn getVarOr(alloc: std.mem.Allocator, name: []const u8, fallback: []const u8): ([]u8)! {
        const found = Env.getVar(alloc, name)?;
        if (v := found) return v;
        return unsafe { alloc.dupe(u8, fallback) };
    }

    // --- Provider implementation ---

    fn metadata(alloc: std.mem.Allocator): Metadata! {
        if (pfx := _.prefix_name) {
            const upper_pfx = toUpperAlloc(alloc, pfx)?;
            defer { unsafe { alloc.free(upper_pfx); } }
            const full_name = std.fmt.allocPrint(alloc, "`{s}` environment variable(s)", .{ upper_pfx })?;
            let md = Metadata{
                name: full_name,
                name_owned: true,
                source: null,
                provide_location: null,
                interp_kind: .Env,
                custom_interp: null,
            };
            return md;
        }
        const base_md = Metadata.namedOwned(alloc, "environment variable(s)")?;
        return base_md.withEnvInterpolater();
    }

    fn data(alloc: std.mem.Allocator): ProviderData! {
        let entries = _.iter(alloc)?;
        defer {
            for (*e of entries.items) e.deinit(alloc);
            entries.deinit(alloc);
        }

        let dict = FigmentDict.init();
        errdefer dict.deinit(alloc);

        for (entry of entries.items) {
            const parsed_val = parseValue(alloc, entry.value)?;
            const nested_val = nest(alloc, entry.key.asStr(), parsed_val)?;
            if (nested_val.kind == .Dict) {
                let mut_nested = nested_val;
                const merged = coalesceDict(alloc, dict, mut_nested.dict_val, .Merge)?;
                dict.deinit(alloc);
                mut_nested.deinit(alloc);
                dict = merged;
            } else {
                let mut_nested = nested_val;
                mut_nested.deinit(alloc);
            }
        }

        const pm = ProfileMap.single(alloc, _.target_profile, dict)?;
        return ProviderData.fromOk(pm);
    }

    fn toBundle(alloc: std.mem.Allocator): ProviderBundle! {
        return ProviderBundle{
            metadata: _.metadata(alloc)?,
            data: _.data(alloc)?,
            selected_profile: null,
            metadata_map: null,
        };
    }
}
