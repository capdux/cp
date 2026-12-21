// `Data` and `Format` providers: `Json`, `Toml`, `Yaml`, `YamlExtended`.
// Directly reuses CP builtin `cap:json`, `cap:toml`, `cap:yaml`, and `cap:fs`!
// Mirrors `figment::providers::data`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { JSON, JsonValue, JsonTag } from "cap:json";
import { TomlParser, TomlDoc, TomlValue, TomlKind, TomlTable } from "cap:toml";
import { YamlParser, YamlDoc, YamlValue, YamlKind } from "cap:yaml";
import { fsReadFileAlloc, fsExists, fsIsDir } from "../fs_util.cp";
import { Profile } from "../profile.cp";
import { Metadata, Source } from "../metadata.cp";
import { Value, FigmentDict, ProfileMap } from "../value/value.cp";
import { FigmentDiagnostic } from "../error.cp";
import { ProviderData, ProviderBundle } from "../provider.cp";

/// Supported built-in data formats.
pub enum FormatKind {
    Json,
    Toml,
    Yaml,
    YamlExtended,

    /// Returns the human-readable format name (matching `Format::NAME`).
    fn name(): []const u8 {
        return switch (_) {
            .Json => "JSON",
            .Toml => "TOML",
            .Yaml => "YAML",
            .YamlExtended => "YAML Extended",
        };
    }
}

/// Source kind for a `Data` provider.
pub enum DataSourceKind {
    FileFound,
    FileMissing,
    StringSource,
}

// ============================================================================
// Converters from cap:json / cap:toml / cap:yaml DOMs into Figment `Value`
// ============================================================================

/// Converts a `JsonValue` (from `cap:json`) into an owned Figment `Value`.
pub fn jsonToFigmentValue(alloc: std.mem.Allocator, jv: JsonValue): Value! {
    return switch (jv.tag) {
        .Null => Value.none(),
        .Bool => Value.fromBool(jv.bool_val),
        .Number => blk: {
            const f = jv.num_val;
            // Preserve integer representation when exact
            const trunc = @trunc(f);
            if (f == trunc && f >= 0.0 && f <= 9007199254740991.0) {
                break :blk Value.fromU64(f as u64);
            }
            if (f == trunc && f < 0.0 && f >= -9007199254740991.0) {
                break :blk Value.fromI64(f as i64);
            }
            break :blk Value.fromF64(f);
        },
        .String => Value.fromStrOwned(alloc, jv.str_val),
        .Array => blk: {
            let arr = ManagedVec<Value>.init(alloc);
            errdefer {
                for (*item of arr.items) item.deinit(alloc);
                arr.deinit();
            }
            for (elem of jv.arr_val) {
                const converted = jsonToFigmentValue(alloc, elem)?;
                arr.push(converted)?;
            }
            break :blk Value.fromArray(arr);
        },
        .Object => blk: {
            let dict = FigmentDict.init();
            errdefer dict.deinit(alloc);
            for (field of jv.obj_val) {
                const converted = jsonToFigmentValue(alloc, field.value)?;
                dict.insert(alloc, field.key, converted)?;
            }
            break :blk Value.fromDict(dict);
        },
    };
}

/// Converts a `TomlTable` (from `cap:toml`) into an owned Figment `FigmentDict`.
pub fn tomlTableToDict(alloc: std.mem.Allocator, tbl: TomlTable): FigmentDict! {
    let dict = FigmentDict.init();
    errdefer dict.deinit(alloc);
    for (entry of tbl.entries.items) {
        const converted = tomlToFigmentValue(alloc, entry.value)?;
        dict.insert(alloc, entry.key, converted)?;
    }
    return dict;
}

/// Converts a `TomlValue` (from `cap:toml`) into an owned Figment `Value`.
pub fn tomlToFigmentValue(alloc: std.mem.Allocator, tv: TomlValue): Value! {
    return switch (tv.kind) {
        .String => Value.fromStrOwned(alloc, tv.str_val),
        .DateTime => Value.fromStrOwned(alloc, tv.str_val),
        .Integer => blk: {
            if (tv.int_val >= 0) {
                break :blk Value.fromU64(tv.int_val as u64);
            }
            break :blk Value.fromI64(tv.int_val);
        },
        .Float => Value.fromF64(tv.float_val),
        .Boolean => Value.fromBool(tv.bool_val),
        .Array => blk: {
            let arr = ManagedVec<Value>.init(alloc);
            errdefer {
                for (*item of arr.items) item.deinit(alloc);
                arr.deinit();
            }
            for (elem of tv.arr_val.items.items) {
                const converted = tomlToFigmentValue(alloc, elem)?;
                arr.push(converted)?;
            }
            break :blk Value.fromArray(arr);
        },
        .Table => Value.fromDict(tomlTableToDict(alloc, tv.table_val)?),
    };
}

/// Converts a `YamlValue` (from `cap:yaml`) into an owned Figment `Value`.
/// If `apply_merge` is true, applies YAML 1.1 merge key (`<<`) expansion (`YamlExtended`).
pub fn yamlToFigmentValue(alloc: std.mem.Allocator, yv: YamlValue, apply_merge: bool): Value! {
    return switch (yv.kind) {
        .Null => Value.none(),
        .Bool => Value.fromBool(yv.bool_val),
        .Int => blk: {
            if (yv.int_val >= 0) {
                break :blk Value.fromU64(yv.int_val as u64);
            }
            break :blk Value.fromI64(yv.int_val);
        },
        .Float => Value.fromF64(yv.float_val),
        .String => Value.fromStrOwned(alloc, yv.str_val),
        .Sequence => blk: {
            let arr = ManagedVec<Value>.init(alloc);
            errdefer {
                for (*item of arr.items) item.deinit(alloc);
                arr.deinit();
            }
            for (elem of yv.seq_val) {
                const converted = yamlToFigmentValue(alloc, elem, apply_merge)?;
                arr.push(converted)?;
            }
            break :blk Value.fromArray(arr);
        },
        .Mapping => blk: {
            let dict = FigmentDict.init();
            errdefer dict.deinit(alloc);

            // First pass: if `apply_merge` is enabled, expand `<<` merge keys as defaults
            if (apply_merge) {
                for (entry of yv.map_val) {
                    if (std.mem.eql(u8, entry.key, "<<")) {
                        if (entry.value.kind == .Mapping) {
                            let merged = yamlToFigmentValue(alloc, entry.value, true)?;
                            if (merged.kind == .Dict) {
                                for (me of merged.dict_val.items()) {
                                    if (!dict.containsKey(me.key)) {
                                        const cloned = me.value.clone(alloc)?;
                                        dict.insert(alloc, me.key, cloned)?;
                                    }
                                }
                            }
                            merged.deinit(alloc);
                        } else if (entry.value.kind == .Sequence) {
                            for (seq_item of entry.value.seq_val) {
                                if (seq_item.kind == .Mapping) {
                                    let merged = yamlToFigmentValue(alloc, seq_item, true)?;
                                    if (merged.kind == .Dict) {
                                        for (me of merged.dict_val.items()) {
                                            if (!dict.containsKey(me.key)) {
                                                const cloned = me.value.clone(alloc)?;
                                                dict.insert(alloc, me.key, cloned)?;
                                            }
                                        }
                                    }
                                    merged.deinit(alloc);
                                }
                            }
                        }
                    }
                }
            }

            // Second pass: insert explicit keys (overriding any merged defaults)
            for (entry of yv.map_val) {
                if (apply_merge && std.mem.eql(u8, entry.key, "<<")) continue;
                const converted = yamlToFigmentValue(alloc, entry.value, apply_merge)?;
                dict.insert(alloc, entry.key, converted)?;
            }
            break :blk Value.fromDict(dict);
        },
    };
}

// ============================================================================
// File upward search helper (matching `Data::file` parent-directory search)
// ============================================================================

fn isAbsPath(p: []const u8): bool {
    return p.len > 0 && (p[0] == '/' || p[0] == '\\');
}

fn parentDir(p: []const u8): ([]const u8)? {
    if (p.len == 0) return null;
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') {
        end -= 1;
    }
    if (end <= 1 && p[0] == '/') return null;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (p[i] == '/') {
            if (i == 0) return p[0..1];
            return p[0..i];
        }
    }
    return null;
}

/// Searches for `rel_path` starting from `start_dir` and walking upward to the filesystem root.
/// Returns the first existing regular file path found, or `null`.
pub fn searchFileUpward(alloc: std.mem.Allocator, start_dir: []const u8, rel_path: []const u8): ([]u8)?! {
    if (isAbsPath(rel_path)) {
        if (fsExists(rel_path) && !fsIsDir(rel_path)) {
            return unsafe { alloc.dupe(u8, rel_path) }?;
        }
        return null;
    }

    let cur_dir: []const u8 = start_dir;
    while (true) {
        const candidate = if (cur_dir.len == 1 && cur_dir[0] == '/')
            std.fmt.allocPrint(alloc, "/{s}", .{ rel_path })?
        else
            std.fmt.allocPrint(alloc, "{s}/{s}", .{ cur_dir, rel_path })?;

        if (fsExists(candidate) && !fsIsDir(candidate)) {
            return candidate;
        }
        unsafe { alloc.free(candidate); }

        cur_dir = parentDir(cur_dir) orelse break;
    }
    return null;
}

/// Searches for `path` from the current working directory upward (mirrors `Data::file`).
pub fn searchFileFromCwd(alloc: std.mem.Allocator, path: []const u8): ([]u8)?! {
    if (isAbsPath(path)) {
        if (fsExists(path) && !fsIsDir(path)) {
            return unsafe { alloc.dupe(u8, path) }?;
        }
        return null;
    }
    let cwd_buf: [4096]u8 = undefined;
    const ptr = std.c.getcwd(&cwd_buf, cwd_buf.len);
    if (ptr == null) {
        if (fsExists(path) && !fsIsDir(path)) {
            return unsafe { alloc.dupe(u8, path) }?;
        }
        return null;
    }
    const c_ptr: [*:0]const u8 = unsafe { @ptrCast(&cwd_buf) };
    const cwd = std.mem.span(c_ptr);
    return searchFileUpward(alloc, cwd, path);
}

// ============================================================================
// Core `Data` provider
// ============================================================================

/// A `Provider` that sources configuration from a file or string in a given `FormatKind`.
/// Mirrors `figment::providers::Data<F>`.
pub struct Data {
    format: FormatKind = .Json,
    source_kind: DataSourceKind = .StringSource,
    /// File path (when `source_kind == .FileFound`) or source text (when `.StringSource`).
    payload: []const u8 = "",
    payload_owned: bool = false,
    /// Target profile when nesting is disabled (`null` means `.nested()` is enabled).
    target_profile: Profile? = Profile.Default(),
    /// Whether `fileExact` was used (errors if file is missing on read) vs `file` (missing -> empty).
    exact_file: bool = false,

    /// Constructs a `Data` provider from a string in `format`.
    static fn string(format: FormatKind, src: []const u8): Data {
        return Data{
            format: format,
            source_kind: .StringSource,
            payload: src,
            payload_owned: false,
            target_profile: Profile.Default(),
            exact_file: false,
        };
    }

    /// Constructs a `Data` provider searching for `path` in CWD and parent directories.
    /// If not found, emits an empty dictionary (matching upstream `Data::file`).
    static fn file(alloc: std.mem.Allocator, format: FormatKind, path: []const u8): Data! {
        const found = searchFileFromCwd(alloc, path)?;
        if (p := found) {
            return Data{
                format: format,
                source_kind: .FileFound,
                payload: p,
                payload_owned: true,
                target_profile: Profile.Default(),
                exact_file: false,
            };
        }
        return Data{
            format: format,
            source_kind: .FileMissing,
            payload: "",
            payload_owned: false,
            target_profile: Profile.Default(),
            exact_file: false,
        };
    }

    /// Constructs a `Data` provider reading `path` at its exact location without parent search.
    static fn fileExact(format: FormatKind, path: []const u8): Data {
        return Data{
            format: format,
            source_kind: .FileFound,
            payload: path,
            payload_owned: false,
            target_profile: Profile.Default(),
            exact_file: true,
        };
    }

    fn copySelf(): Data {
        return Data{
            format: _.format,
            source_kind: _.source_kind,
            payload: _.payload,
            payload_owned: _.payload_owned,
            target_profile: _.target_profile,
            exact_file: _.exact_file,
        };
    }

    /// Enables nesting: top-level keys of the parsed document are treated as `Profile` names.
    fn nested(): Data {
        let copy = _.copySelf();
        copy.target_profile = null;
        return copy;
    }

    /// Sets the target profile when nesting is disabled.
    fn profile(p: Profile): Data {
        let copy = _.copySelf();
        copy.target_profile = p;
        return copy;
    }

    /// Sets the target profile by string name.
    fn profileName(name: []const u8): Data {
        return _.profile(Profile.constNew(name));
    }

    /// Returns `true` if nesting is enabled.
    fn isNested(): bool {
        return _.target_profile == null;
    }

    /// Parses raw source text into a root `FigmentDict` using the configured `FormatKind`.
    fn parseSourceDict(alloc: std.mem.Allocator, src: []const u8): ProviderData! {
        let root_val: Value = Value.none();
        switch (_.format) {
            .Json => {
                let arena = std.heap.ArenaAllocator.init(alloc);
                defer arena.deinit();
                const jv = JSON.parse(arena.allocator(), src) catch {
                    const msg = std.fmt.allocPrint(alloc, "JSON parse error", .{})?;
                    defer { unsafe { alloc.free(msg); } }
                    return ProviderData.fromErr(FigmentDiagnostic.fromMessageOwned(alloc, msg)?);
                };
                root_val = jsonToFigmentValue(alloc, jv)?;
            },
            .Toml => {
                let doc = TomlParser.parse(alloc, src) catch {
                    const msg = std.fmt.allocPrint(alloc, "TOML parse error", .{})?;
                    defer { unsafe { alloc.free(msg); } }
                    return ProviderData.fromErr(FigmentDiagnostic.fromMessageOwned(alloc, msg)?);
                };
                defer doc.deinit();
                const dict = tomlTableToDict(alloc, doc.root)?;
                root_val = Value.fromDict(dict);
            },
            .Yaml => {
                let doc = YamlParser.parse(alloc, src) catch {
                    const msg = std.fmt.allocPrint(alloc, "YAML parse error", .{})?;
                    defer { unsafe { alloc.free(msg); } }
                    return ProviderData.fromErr(FigmentDiagnostic.fromMessageOwned(alloc, msg)?);
                };
                defer doc.deinit();
                root_val = yamlToFigmentValue(alloc, doc.root, false)?;
            },
            .YamlExtended => {
                let doc = YamlParser.parse(alloc, src) catch {
                    const msg = std.fmt.allocPrint(alloc, "YAML Extended parse error", .{})?;
                    defer { unsafe { alloc.free(msg); } }
                    return ProviderData.fromErr(FigmentDiagnostic.fromMessageOwned(alloc, msg)?);
                };
                defer doc.deinit();
                root_val = yamlToFigmentValue(alloc, doc.root, true)?;
            },
        }

        if (root_val.kind != .Dict) {
            const act = root_val.toActual();
            root_val.deinit(alloc);
            return ProviderData.fromErr(FigmentDiagnostic.invalidType(act, "map"));
        }

        // Unnested: emit entire dict into `target_profile`
        if (prof := _.target_profile) {
            const pm = ProfileMap.single(alloc, prof, root_val.dict_val)?;
            return ProviderData.fromOk(pm);
        }

        // Nested: top-level keys are Profile names, each value must be a FigmentDict
        let pm = ProfileMap.init();
        errdefer pm.deinit(alloc);
        let root_dict = root_val.dict_val;
        defer root_dict.deinit(alloc);

        for (entry of root_dict.items()) {
            if (entry.value.kind != .Dict) {
                const act = entry.value.toActual();
                pm.deinit(alloc);
                let err = FigmentDiagnostic.invalidType(act, "map");
                err.appendPath(alloc, entry.key)?;
                return ProviderData.fromErr(err);
            }
            const prof = Profile.new(alloc, entry.key)?;
            const cloned_dict = entry.value.dict_val.clone(alloc)?;
            pm.insert(alloc, prof, cloned_dict)?;
            let mut_prof = prof;
            mut_prof.deinit(alloc);
        }
        return ProviderData.fromOk(pm);
    }

    // --- Provider implementation ---

    fn metadata(alloc: std.mem.Allocator): Metadata! {
        return switch (_.source_kind) {
            .StringSource => blk: {
                const n = std.fmt.allocPrint(alloc, "{s} source string", .{ _.format.name() })?;
                break :blk Metadata{
                    name: n,
                    name_owned: true,
                    source: null,
                    provide_location: null,
                    interp_kind: .Default,
                    custom_interp: null,
                };
            },
            .FileMissing => blk: {
                const n = std.fmt.allocPrint(alloc, "{s} file", .{ _.format.name() })?;
                break :blk Metadata{
                    name: n,
                    name_owned: true,
                    source: null,
                    provide_location: null,
                    interp_kind: .Default,
                    custom_interp: null,
                };
            },
            .FileFound => blk: {
                const n = std.fmt.allocPrint(alloc, "{s} file", .{ _.format.name() })?;
                errdefer { unsafe { alloc.free(n); } }
                const src = Source.fileOwned(alloc, _.payload)?;
                break :blk Metadata{
                    name: n,
                    name_owned: true,
                    source: src,
                    provide_location: null,
                    interp_kind: .Default,
                    custom_interp: null,
                };
            },
        };
    }

    fn data(alloc: std.mem.Allocator): ProviderData! {
        return switch (_.source_kind) {
            .FileMissing => ProviderData.fromOk(ProfileMap.init()),
            .StringSource => _.parseSourceDict(alloc, _.payload),
            .FileFound => blk: {
                if (!fsExists(_.payload) || fsIsDir(_.payload)) {
                    const msg = std.fmt.allocPrint(alloc, "file not found: {s}", .{ _.payload })?;
                    defer { unsafe { alloc.free(msg); } }
                    break :blk ProviderData.fromErr(FigmentDiagnostic.fromMessageOwned(alloc, msg)?);
                }
                const contents_opt = fsReadFileAlloc(alloc, _.payload)?;
                const contents = contents_opt orelse {
                    const msg = std.fmt.allocPrint(alloc, "failed to read file: {s}", .{ _.payload })?;
                    defer { unsafe { alloc.free(msg); } }
                    break :blk ProviderData.fromErr(FigmentDiagnostic.fromMessageOwned(alloc, msg)?);
                };
                defer { unsafe { alloc.free(contents); } }
                break :blk _.parseSourceDict(alloc, contents);
            },
        };
    }

    fn toBundle(alloc: std.mem.Allocator): ProviderBundle! {
        return ProviderBundle{
            metadata: _.metadata(alloc)?,
            data: _.data(alloc)?,
            selected_profile: null,
            metadata_map: null,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.payload_owned && _.payload.len > 0) {
            unsafe { alloc.free(_.payload); }
        }
        _.payload = "";
        _.payload_owned = false;
        if (p := _.target_profile) {
            let mut_p = p;
            mut_p.deinit(alloc);
            _.target_profile = null;
        }
    }
}

// ============================================================================
// Format facades: `Json`, `Toml`, `Yaml`, `YamlExtended`
// ============================================================================

/// JSON `Format` provider facade (`Json.file`, `Json.fileExact`, `Json.string`).
pub static class Json {
    pub const NAME: []const u8 = "JSON";

    pub fn file(alloc: std.mem.Allocator, path: []const u8): Data! {
        return Data.file(alloc, .Json, path);
    }

    pub fn fileExact(path: []const u8): Data {
        return Data.fileExact(.Json, path);
    }

    pub fn string(src: []const u8): Data {
        return Data.string(.Json, src);
    }

    pub fn parseValue(alloc: std.mem.Allocator, src: []const u8): Value! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const jv = JSON.parse(arena.allocator(), src)?;
        return jsonToFigmentValue(alloc, jv);
    }
}

/// TOML `Format` provider facade (`Toml.file`, `Toml.fileExact`, `Toml.string`).
pub static class Toml {
    pub const NAME: []const u8 = "TOML";

    pub fn file(alloc: std.mem.Allocator, path: []const u8): Data! {
        return Data.file(alloc, .Toml, path);
    }

    pub fn fileExact(path: []const u8): Data {
        return Data.fileExact(.Toml, path);
    }

    pub fn string(src: []const u8): Data {
        return Data.string(.Toml, src);
    }

    pub fn parseValue(alloc: std.mem.Allocator, src: []const u8): Value! {
        let doc = TomlParser.parse(alloc, src)?;
        defer doc.deinit();
        const dict = tomlTableToDict(alloc, doc.root)?;
        return Value.fromDict(dict);
    }
}

/// YAML `Format` provider facade (`Yaml.file`, `Yaml.fileExact`, `Yaml.string`).
pub static class Yaml {
    pub const NAME: []const u8 = "YAML";

    pub fn file(alloc: std.mem.Allocator, path: []const u8): Data! {
        return Data.file(alloc, .Yaml, path);
    }

    pub fn fileExact(path: []const u8): Data {
        return Data.fileExact(.Yaml, path);
    }

    pub fn string(src: []const u8): Data {
        return Data.string(.Yaml, src);
    }

    pub fn parseValue(alloc: std.mem.Allocator, src: []const u8): Value! {
        let doc = YamlParser.parse(alloc, src)?;
        defer doc.deinit();
        return yamlToFigmentValue(alloc, doc.root, false);
    }
}

/// YAML Extended `Format` provider facade with YAML 1.1 `<<` merge key support.
pub static class YamlExtended {
    pub const NAME: []const u8 = "YAML Extended";

    pub fn file(alloc: std.mem.Allocator, path: []const u8): Data! {
        return Data.file(alloc, .YamlExtended, path);
    }

    pub fn fileExact(path: []const u8): Data {
        return Data.fileExact(.YamlExtended, path);
    }

    pub fn string(src: []const u8): Data {
        return Data.string(.YamlExtended, src);
    }

    pub fn parseValue(alloc: std.mem.Allocator, src: []const u8): Value! {
        let doc = YamlParser.parse(alloc, src)?;
        defer doc.deinit();
        return yamlToFigmentValue(alloc, doc.root, true);
    }
}
