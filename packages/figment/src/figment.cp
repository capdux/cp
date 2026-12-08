// Core `Figment` configuration combiner: hierarchical profiles, conflict resolution
// (`merge`, `join`, `admerge`, `adjoin`), provenance tracking, focusing, and extraction.
// Mirrors `figment::Figment`.

const std = @import("std");
import { Profile } from "./profile.cp";
import { Metadata, SourceLocation } from "./metadata.cp";
import { Tag, TagMap } from "./value/tag.cp";
import { Value, FigmentDict, ProfileMap } from "./value/value.cp";
import { RelativePathBuf, Tagged, SelectedProfile } from "./value/magic.cp";
import { InterpreterMode, ExtractResult, ConfiguredValueDe, TaggedValue } from "./value/de.cp";
import { FigmentDiagnostic, Kind } from "./error.cp";
import { Order, coalesceProfile, coalesceDict, coalesceProfileMap } from "./coalesce.cp";
import { ProviderData, ProviderBundle, PairProvider } from "./provider.cp";
import { Serialized } from "./providers/serialized.cp";
import { Env } from "./providers/env.cp";
import { Data } from "./providers/data.cp";

/// Entry pairing a key path with its `Value` and optional `Metadata`,
/// returned by `Figment.zipValue()`.
pub struct ZippedValue {
    value: Value = .{},
    metadata: Metadata? = null,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
        if (m := _.metadata) {
            let mut_m = m;
            mut_m.deinit(alloc);
            _.metadata = null;
        }
    }
}

/// Combiner of `Provider`s for hierarchical, provenance-tracked configuration extraction.
pub struct Figment {
    /// Currently selected profile (defaults to `Profile.Default()`).
    selected_profile: Profile = Profile.Default(),
    /// Ordered provenance metadata map (`Tag -> Metadata`).
    metadata_map: TagMap<Metadata> = TagMap<Metadata>.init(),
    /// Combined profile data (`Profile -> FigmentDict`) or accumulated `FigmentDiagnostic` chain.
    value_ok: bool = true,
    profiles_map: ProfileMap = ProfileMap.init(),
    err_val: FigmentDiagnostic = .{},

    // ========================================================================
    // Constructors
    // ========================================================================

    /// Creates a new empty `Figment` with `Profile.Default()` selected and no providers.
    static fn new(): Figment {
        return Figment{
            selected_profile: Profile.Default(),
            metadata_map: TagMap<Metadata>.init(),
            value_ok: true,
            profiles_map: ProfileMap.init(),
            err_val: .{},
        };
    }

    /// Creates a new raw `Figment` initialized with an explicit `ProfileMap` and no metadata.
    static fn raw(pm: ProfileMap): Figment {
        return Figment{
            selected_profile: Profile.Default(),
            metadata_map: TagMap<Metadata>.init(),
            value_ok: true,
            profiles_map: pm,
            err_val: .{},
        };
    }

    /// Creates a new `Figment` from a `ProviderBundle`.
    static fn fromBundle(alloc: std.mem.Allocator, bundle: ProviderBundle): Figment! {
        let f = Figment.new();
        errdefer f.deinit(alloc);
        f.provideBundle(alloc, bundle, .Merge)?;
        return f;
    }

    /// Creates a new `Figment` from a `Serialized` provider.
    static fn fromSerialized(alloc: std.mem.Allocator, provider: Serialized): Figment! {
        let f = Figment.new();
        errdefer f.deinit(alloc);
        f.mergeSerialized(alloc, provider)?;
        return f;
    }

    /// Creates a new `Figment` from an `Env` provider.
    static fn fromEnv(alloc: std.mem.Allocator, provider: Env): Figment! {
        let f = Figment.new();
        errdefer f.deinit(alloc);
        f.mergeEnv(alloc, provider)?;
        return f;
    }

    /// Creates a new `Figment` from a `Data` (`Json`/`Toml`/`Yaml`/`YamlExtended`) provider.
    static fn fromData(alloc: std.mem.Allocator, provider: Data): Figment! {
        let f = Figment.new();
        errdefer f.deinit(alloc);
        f.mergeData(alloc, provider)?;
        return f;
    }

    /// Creates a new `Figment` from a single `(key, value)` global pair (like `Figment::from(("k", v))`).
    static fn fromPair(alloc: std.mem.Allocator, key: []const u8, value: Value): Figment! {
        let f = Figment.new();
        errdefer f.deinit(alloc);
        f.mergePair(alloc, key, value)?;
        return f;
    }

    // ========================================================================
    // Core ingestion (`provideBundle`) and conflict resolution strategies
    // ========================================================================

    /// Ingests a `ProviderBundle` into `self` using the given coalescing `order`.
    /// Takes ownership of `bundle` and frees/transfers its contents.
    fn provideBundle(*_, alloc: std.mem.Allocator, bundle: ProviderBundle, order: Order): ! {
        let mut_bundle = ProviderBundle{
            metadata: bundle.metadata,
            data: bundle.data,
            selected_profile: bundle.selected_profile,
            metadata_map: bundle.metadata_map,
        };

        // 1. Merge any nested metadata map (e.g., when combining two `Figment`s)
        if (mm := mut_bundle.metadata_map) {
            let mut_mm = mm;
            for (entry of mut_mm.items()) {
                const md_clone = entry.value.clone(alloc)?;
                if (prev := _.metadata_map.insert(alloc, entry.tag, md_clone)?) {
                    let mut_prev = prev;
                    mut_prev.deinit(alloc);
                }
            }
            for (*entry of mut_mm.entries.items) {
                entry.value.deinit(alloc);
            }
            mut_mm.deinit(alloc);
            mut_bundle.metadata_map = null;
        }

        // 2. Coalesce selected profile if provider specifies one
        if (prov_prof := mut_bundle.selected_profile) {
            let mut_pp = prov_prof;
            const next_prof = coalesceProfile(alloc, _.selected_profile, mut_pp, order)?;
            _.selected_profile.deinit(alloc);
            mut_pp.deinit(alloc);
            _.selected_profile = next_prof;
            mut_bundle.selected_profile = null;
        }

        // 3. Allocate a globally unique provenance Tag and record provider Metadata
        const tag = Tag.next();
        if (prev_md := _.metadata_map.insert(alloc, tag, mut_bundle.metadata)?) {
            let mut_prev = prev_md;
            mut_prev.deinit(alloc);
        }
        mut_bundle.metadata = Metadata.Default();

        // 4. Combine data or accumulate errors
        if (mut_bundle.data.isOk()) {
            if (!_.value_ok) {
                // Existing Figment already errored; discard incoming ok data
                mut_bundle.data.deinit(alloc);
                return;
            }
            // Tag all incoming untagged values with `tag.forProfile(p)`
            mut_bundle.data.profiles.tagAll(tag);
            const combined = coalesceProfileMap(alloc, _.profiles_map, mut_bundle.data.profiles, order)?;
            _.profiles_map.deinit(alloc);
            mut_bundle.data.deinit(alloc);
            _.profiles_map = combined;
        } else {
            let incoming_err = mut_bundle.data.err;
            mut_bundle.data.err = .{};
            incoming_err.retag(tag);
            if (_.value_ok) {
                _.profiles_map.deinit(alloc);
                _.profiles_map = ProfileMap.init();
                _.value_ok = false;
                _.err_val = incoming_err;
            } else {
                const prev_err = _.err_val;
                _.err_val = .{};
                // Upstream: `e.retagged(tag).chain(prev)` -> prev is head, e is chained onto prev
                _.err_val = incoming_err.chain(alloc, prev_err)?;
            }
        }
    }

    // --- Merge (prefer incoming, replace arrays) ---

    fn mergeSerialized(*_, alloc: std.mem.Allocator, provider: Serialized): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Merge)?;
    }

    fn mergeEnv(*_, alloc: std.mem.Allocator, provider: Env): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Merge)?;
    }

    fn mergeData(*_, alloc: std.mem.Allocator, provider: Data): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Merge)?;
    }

    fn mergePair(*_, alloc: std.mem.Allocator, key: []const u8, value: Value): ! {
        const pp = PairProvider.init(key, value);
        const bundle = ProviderBundle{
            metadata: pp.metadata(alloc)?,
            data: pp.data(alloc)?,
            selected_profile: null,
            metadata_map: null,
        };
        _.provideBundle(alloc, bundle, .Merge)?;
    }

    fn mergeFigment(*_, alloc: std.mem.Allocator, other: Figment): ! {
        const bundle = other.toProviderBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Merge)?;
    }

    // --- Join (prefer existing, keep existing arrays) ---

    fn joinSerialized(*_, alloc: std.mem.Allocator, provider: Serialized): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Join)?;
    }

    fn joinEnv(*_, alloc: std.mem.Allocator, provider: Env): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Join)?;
    }

    fn joinData(*_, alloc: std.mem.Allocator, provider: Data): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Join)?;
    }

    fn joinPair(*_, alloc: std.mem.Allocator, key: []const u8, value: Value): ! {
        const pp = PairProvider.init(key, value);
        const bundle = ProviderBundle{
            metadata: pp.metadata(alloc)?,
            data: pp.data(alloc)?,
            selected_profile: null,
            metadata_map: null,
        };
        _.provideBundle(alloc, bundle, .Join)?;
    }

    fn joinFigment(*_, alloc: std.mem.Allocator, other: Figment): ! {
        const bundle = other.toProviderBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Join)?;
    }

    // --- Admerge (prefer incoming, concatenate arrays) ---

    fn admergeSerialized(*_, alloc: std.mem.Allocator, provider: Serialized): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Admerge)?;
    }

    fn admergeEnv(*_, alloc: std.mem.Allocator, provider: Env): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Admerge)?;
    }

    fn admergeData(*_, alloc: std.mem.Allocator, provider: Data): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Admerge)?;
    }

    fn admergePair(*_, alloc: std.mem.Allocator, key: []const u8, value: Value): ! {
        const pp = PairProvider.init(key, value);
        const bundle = ProviderBundle{
            metadata: pp.metadata(alloc)?,
            data: pp.data(alloc)?,
            selected_profile: null,
            metadata_map: null,
        };
        _.provideBundle(alloc, bundle, .Admerge)?;
    }

    fn admergeFigment(*_, alloc: std.mem.Allocator, other: Figment): ! {
        const bundle = other.toProviderBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Admerge)?;
    }

    // --- Adjoin (prefer existing, concatenate arrays) ---

    fn adjoinSerialized(*_, alloc: std.mem.Allocator, provider: Serialized): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Adjoin)?;
    }

    fn adjoinEnv(*_, alloc: std.mem.Allocator, provider: Env): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Adjoin)?;
    }

    fn adjoinData(*_, alloc: std.mem.Allocator, provider: Data): ! {
        const bundle = provider.toBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Adjoin)?;
    }

    fn adjoinPair(*_, alloc: std.mem.Allocator, key: []const u8, value: Value): ! {
        const pp = PairProvider.init(key, value);
        const bundle = ProviderBundle{
            metadata: pp.metadata(alloc)?,
            data: pp.data(alloc)?,
            selected_profile: null,
            metadata_map: null,
        };
        _.provideBundle(alloc, bundle, .Adjoin)?;
    }

    fn adjoinFigment(*_, alloc: std.mem.Allocator, other: Figment): ! {
        const bundle = other.toProviderBundle(alloc)?;
        _.provideBundle(alloc, bundle, .Adjoin)?;
    }

    // ========================================================================
    // Profile selection, focusing, and clearing
    // ========================================================================

    /// Sets the selected profile to extract from.
    fn select(*_, alloc: std.mem.Allocator, p: Profile): ! {
        const cloned = p.clone(alloc)?;
        _.selected_profile.deinit(alloc);
        _.selected_profile = cloned;
    }

    /// Sets the selected profile by string name.
    fn selectName(*_, alloc: std.mem.Allocator, name: []const u8): ! {
        const owned = Profile.new(alloc, name)?;
        _.selected_profile.deinit(alloc);
        _.selected_profile = owned;
    }

    /// Returns the currently selected `Profile`.
    fn profile(): Profile {
        return _.selected_profile;
    }

    /// Returns all profiles that have configuration data in this `Figment`.
    fn profiles(alloc: std.mem.Allocator): std.ArrayList(Profile)! {
        let out = std.ArrayList(Profile).empty;
        errdefer {
            for (*p of out.items) p.deinit(alloc);
            out.deinit(alloc);
        }
        if (!_.value_ok) return out;
        for (entry of _.profiles_map.items()) {
            out.append(alloc, entry.profile.clone(alloc)?)?;
        }
        return out;
    }

    /// Returns all recorded `Metadata` entries in insertion order.
    fn metadata(alloc: std.mem.Allocator): std.ArrayList(Metadata)! {
        let out = std.ArrayList(Metadata).empty;
        errdefer {
            for (*m of out.items) m.deinit(alloc);
            out.deinit(alloc);
        }
        for (entry of _.metadata_map.items()) {
            out.append(alloc, entry.value.clone(alloc)?)?;
        }
        return out;
    }

    /// Returns the number of metadata entries recorded in this `Figment`.
    fn metadataCount(): usize {
        return _.metadata_map.len();
    }

    /// Returns a new `Figment` focused on the sub-dictionary at `key` across all profiles.
    /// Mirrors `Figment::focus`.
    fn focus(alloc: std.mem.Allocator, key: []const u8): Figment! {
        let out = Figment.new();
        errdefer out.deinit(alloc);

        out.selected_profile.deinit(alloc);
        out.selected_profile = _.selected_profile.clone(alloc)?;

        for (entry of _.metadata_map.items()) {
            const md_c = entry.value.clone(alloc)?;
            * = out.metadata_map.insert(alloc, entry.tag, md_c)?;
        }

        if (!_.value_ok) {
            out.value_ok = false;
            out.err_val = _.resolvedError(alloc)?;
            return out;
        }

        for (entry of _.profiles_map.items()) {
            const root_val = Value.fromDict(entry.dict);
            if (found_ref := root_val.findRef(key)) {
                if (found_ref.kind == .Dict) {
                    const cloned_dict = found_ref.dict_val.clone(alloc)?;
                    out.profiles_map.insert(alloc, entry.profile, cloned_dict)?;
                }
            }
        }
        return out;
    }

    /// Clears all providers, profiles, metadata, and errors, resetting to `Profile.Default()`.
    fn clear(*_, alloc: std.mem.Allocator) {
        _.selected_profile.deinit(alloc);
        _.selected_profile = Profile.Default();
        for (*entry of _.metadata_map.entries.items) {
            entry.value.deinit(alloc);
        }
        _.metadata_map.clear();
        if (_.value_ok) {
            _.profiles_map.deinit(alloc);
            _.profiles_map = ProfileMap.init();
        } else {
            _.err_val.deinit(alloc);
            _.err_val = .{};
            _.value_ok = true;
        }
    }

    /// Returns `true` if any provider encountered an error.
    fn hasError(): bool {
        return !_.value_ok;
    }

    /// Returns a resolved clone of the accumulated error chain (with `metadata` and `profile` populated).
    fn resolvedError(alloc: std.mem.Allocator): FigmentDiagnostic! {
        let cloned = _.err_val.clone(alloc)?;
        errdefer cloned.deinit(alloc);
        cloned.resolve(alloc, _.metadata_map, _.selected_profile)?;
        return cloned;
    }

    // ========================================================================
    // Profile resolution (`merged`) and value/metadata lookup
    // ========================================================================

    /// Merges `Default` -> `selected_profile` (if custom) -> `Global` into a single `Value.Dict`.
    fn merged(alloc: std.mem.Allocator): ExtractResult<Value>! {
        if (!_.value_ok) {
            return ExtractResult<Value>.fromErr(_.resolvedError(alloc)?);
        }

        let acc = FigmentDict.init();
        errdefer acc.deinit(alloc);

        // 1. Default profile
        if (def_dict := _.profiles_map.get(Profile.Default())) {
            const m1 = coalesceDict(alloc, acc, def_dict, .Merge)?;
            acc.deinit(alloc);
            acc = m1;
        }

        // 2. Selected custom profile (if custom)
        if (_.selected_profile.isCustom()) {
            if (sel_dict := _.profiles_map.get(_.selected_profile)) {
                const m2 = coalesceDict(alloc, acc, sel_dict, .Merge)?;
                acc.deinit(alloc);
                acc = m2;
            }
        }

        // 3. Global profile (always highest precedence)
        if (glob_dict := _.profiles_map.get(Profile.Global())) {
            const m3 = coalesceDict(alloc, acc, glob_dict, .Merge)?;
            acc.deinit(alloc);
            acc = m3;
        }

        return ExtractResult<Value>.fromOk(Value.fromDict(acc));
    }

    /// Finds the `Value` at dot-delimited `path`, or returns `MissingField` / provider error.
    fn findValue(alloc: std.mem.Allocator, path: []const u8): ExtractResult<Value>! {
        let m = _.merged(alloc)?;
        if (!m.isOk()) {
            return m;
        }
        defer m.value.deinit(alloc);

        const found = m.value.find(alloc, path)?;
        if (v := found) {
            return ExtractResult<Value>.fromOk(v);
        }
        let err = FigmentDiagnostic.missingFieldOwned(alloc, path)?;
        err.resolve(alloc, _.metadata_map, _.selected_profile)?;
        return ExtractResult<Value>.fromErr(err);
    }

    /// Returns `true` if the combined figment evaluates cleanly and contains `path`.
    fn contains(alloc: std.mem.Allocator, path: []const u8): bool {
        let res = _.merged(alloc) catch return false;
        if (!res.isOk()) {
            res.deinitErr(alloc);
            return false;
        }
        defer res.value.deinit(alloc);
        return res.value.findRef(path) != null;
    }

    /// Looks up the `Metadata` associated with a `Tag`.
    fn getMetadata(tag: Tag): Metadata? {
        return _.metadata_map.get(tag);
    }

    /// Finds the `Metadata` for the value at `path`.
    fn findMetadata(alloc: std.mem.Allocator, path: []const u8): Metadata?! {
        let res = _.findValue(alloc, path)?;
        if (!res.isOk()) {
            res.deinitErr(alloc);
            return null;
        }
        const t = res.value.tag();
        res.value.deinit(alloc);
        if (md := _.metadata_map.get(t)) {
            return md.clone(alloc)?;
        }
        return null;
    }

    /// Returns both the `Value` and its `Metadata` at `path` (if present).
    fn zipValue(alloc: std.mem.Allocator, path: []const u8): ExtractResult<ZippedValue>! {
        let res = _.findValue(alloc, path)?;
        if (!res.isOk()) {
            return ExtractResult<ZippedValue>.fromErr(res.err);
        }
        let md: Metadata? = null;
        if (found_md := _.metadata_map.get(res.value.tag())) {
            md = found_md.clone(alloc)?;
        }
        return ExtractResult<ZippedValue>.fromOk(ZippedValue{ value: res.value, metadata: md });
    }

    // ========================================================================
    // Extraction APIs (`extract`, `extractInner`, `extractLossy`, `extractInnerLossy`)
    // ========================================================================

    /// Extracts the full merged configuration as a `Value.Dict`.
    fn extract(alloc: std.mem.Allocator): ExtractResult<Value>! {
        return _.merged(alloc);
    }

    /// Extracts the `Value` at `path`.
    fn extractInner(alloc: std.mem.Allocator, path: []const u8): ExtractResult<Value>! {
        return _.findValue(alloc, path);
    }

    fn deForPath(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<Value>! {
        * = mode;
        return _.findValue(alloc, path);
    }

    fn extractInnerBool(alloc: std.mem.Allocator, path: []const u8): ExtractResult<bool>! {
        return _.extractInnerBoolMode(alloc, path, .Default);
    }

    fn extractInnerBoolLossy(alloc: std.mem.Allocator, path: []const u8): ExtractResult<bool>! {
        return _.extractInnerBoolMode(alloc, path, .Lossy);
    }

    fn extractInnerBoolMode(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<bool>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<bool>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, mode, _.selected_profile, &_.metadata_map);
        let res = de.extractBool(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerI64(alloc: std.mem.Allocator, path: []const u8): ExtractResult<i64>! {
        return _.extractInnerI64Mode(alloc, path, .Default);
    }

    fn extractInnerI64Lossy(alloc: std.mem.Allocator, path: []const u8): ExtractResult<i64>! {
        return _.extractInnerI64Mode(alloc, path, .Lossy);
    }

    fn extractInnerI64Mode(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<i64>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<i64>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, mode, _.selected_profile, &_.metadata_map);
        let res = de.extractI64(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerU64(alloc: std.mem.Allocator, path: []const u8): ExtractResult<u64>! {
        return _.extractInnerU64Mode(alloc, path, .Default);
    }

    fn extractInnerU64Lossy(alloc: std.mem.Allocator, path: []const u8): ExtractResult<u64>! {
        return _.extractInnerU64Mode(alloc, path, .Lossy);
    }

    fn extractInnerU64Mode(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<u64>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<u64>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, mode, _.selected_profile, &_.metadata_map);
        let res = de.extractU64(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerUsize(alloc: std.mem.Allocator, path: []const u8): ExtractResult<usize>! {
        return _.extractInnerUsizeMode(alloc, path, .Default);
    }

    fn extractInnerUsizeLossy(alloc: std.mem.Allocator, path: []const u8): ExtractResult<usize>! {
        return _.extractInnerUsizeMode(alloc, path, .Lossy);
    }

    fn extractInnerUsizeMode(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<usize>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<usize>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, mode, _.selected_profile, &_.metadata_map);
        let res = de.extractUsize(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerF64(alloc: std.mem.Allocator, path: []const u8): ExtractResult<f64>! {
        return _.extractInnerF64Mode(alloc, path, .Default);
    }

    fn extractInnerF64Lossy(alloc: std.mem.Allocator, path: []const u8): ExtractResult<f64>! {
        return _.extractInnerF64Mode(alloc, path, .Lossy);
    }

    fn extractInnerF64Mode(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<f64>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<f64>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, mode, _.selected_profile, &_.metadata_map);
        let res = de.extractF64(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerString(alloc: std.mem.Allocator, path: []const u8): ExtractResult<[]u8>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<[]u8>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, .Default, _.selected_profile, &_.metadata_map);
        let res = de.extractString(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerDict(alloc: std.mem.Allocator, path: []const u8): ExtractResult<FigmentDict>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<FigmentDict>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, .Default, _.selected_profile, &_.metadata_map);
        let res = de.extractDict(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerUsizeList(alloc: std.mem.Allocator, path: []const u8): ExtractResult<std.ArrayList(usize)>! {
        return _.extractInnerUsizeListMode(alloc, path, .Default);
    }

    fn extractInnerUsizeListLossy(alloc: std.mem.Allocator, path: []const u8): ExtractResult<std.ArrayList(usize)>! {
        return _.extractInnerUsizeListMode(alloc, path, .Lossy);
    }

    fn extractInnerUsizeListMode(alloc: std.mem.Allocator, path: []const u8, mode: InterpreterMode): ExtractResult<std.ArrayList(usize)>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<std.ArrayList(usize)>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, mode, _.selected_profile, &_.metadata_map);
        let res = de.extractUsizeList(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    fn extractInnerStringList(alloc: std.mem.Allocator, path: []const u8): ExtractResult<std.ArrayList([]u8)>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<std.ArrayList([]u8)>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, .Default, _.selected_profile, &_.metadata_map);
        let res = de.extractStringList(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    /// Extracts a `RelativePathBuf` magic value at `path`, resolved against its source file.
    fn extractInnerRelativePath(alloc: std.mem.Allocator, path: []const u8): ExtractResult<RelativePathBuf>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<RelativePathBuf>.fromErr(found.err);
        defer found.value.deinit(alloc);
        const de = ConfiguredValueDe.init(found.value, .Default, _.selected_profile, &_.metadata_map);
        let res = de.extractRelativePath(alloc)?;
        if (!res.isOk()) res.err.appendPath(alloc, path)?;
        return res;
    }

    /// Extracts a `Tagged<Value>` magic value at `path`.
    fn extractInnerTagged(alloc: std.mem.Allocator, path: []const u8): ExtractResult<TaggedValue>! {
        let found = _.findValue(alloc, path)?;
        if (!found.isOk()) return ExtractResult<TaggedValue>.fromErr(found.err);
        const t = found.value.tag();
        return ExtractResult<TaggedValue>.fromOk(Tagged<Value>.init(t, found.value));
    }

    /// Extracts the currently selected `SelectedProfile` magic value.
    fn extractSelectedProfile(alloc: std.mem.Allocator): SelectedProfile! {
        return SelectedProfile.init(_.selected_profile.clone(alloc)?);
    }

    // ========================================================================
    // Provider conversion (Figment itself is a Provider) & lifecycle
    // ========================================================================

    /// Converts this `Figment` into a `ProviderBundle` so it can be merged/joined into another `Figment`.
    fn toProviderBundle(alloc: std.mem.Allocator): ProviderBundle! {
        let mm = TagMap<Metadata>.init();
        errdefer {
            for (*entry of mm.entries.items) entry.value.deinit(alloc);
            mm.deinit(alloc);
        }
        for (entry of _.metadata_map.items()) {
            const md_c = entry.value.clone(alloc)?;
            * = mm.insert(alloc, entry.tag, md_c)?;
        }

        const pdata = if (_.value_ok)
            ProviderData.fromOk(_.profiles_map.clone(alloc)?)
        else
            ProviderData.fromErr(_.err_val.clone(alloc)?);

        return ProviderBundle{
            metadata: Metadata.Default(),
            data: pdata,
            selected_profile: _.selected_profile.clone(alloc)?,
            metadata_map: mm,
        };
    }

    /// Deep-clones this `Figment`.
    fn clone(alloc: std.mem.Allocator): Figment! {
        let out = Figment.new();
        errdefer out.deinit(alloc);
        out.selected_profile.deinit(alloc);
        out.selected_profile = _.selected_profile.clone(alloc)?;
        for (entry of _.metadata_map.items()) {
            const md_c = entry.value.clone(alloc)?;
            * = out.metadata_map.insert(alloc, entry.tag, md_c)?;
        }
        if (_.value_ok) {
            out.profiles_map = _.profiles_map.clone(alloc)?;
            out.value_ok = true;
        } else {
            out.err_val = _.err_val.clone(alloc)?;
            out.value_ok = false;
        }
        return out;
    }

    /// Releases all owned memory.
    fn deinit(*_, alloc: std.mem.Allocator) {
        _.selected_profile.deinit(alloc);
        for (*entry of _.metadata_map.entries.items) {
            entry.value.deinit(alloc);
        }
        _.metadata_map.deinit(alloc);
        if (_.value_ok) {
            _.profiles_map.deinit(alloc);
        } else {
            _.err_val.deinit(alloc);
        }
    }
}
