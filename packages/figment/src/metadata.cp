// Metadata, Source, SourceLocation, and key path interpolation for Figment providers.
// Mirrors `figment::Metadata` and `figment::Source`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { toUpperByte } from "cap:ascii";
import { Profile } from "./profile.cp";

/// Source code location (file, line, column) analogous to `std::panic::Location`.
pub struct SourceLocation {
    file: []const u8 = "",
    line: u32 = 0,
    column: u32 = 0,
    owned: bool = false,

    /// Constructs a borrowed `SourceLocation`.
    static fn init(file: []const u8, line: u32, column: u32): SourceLocation {
        return SourceLocation{ file: file, line: line, column: column, owned: false };
    }

    /// Constructs an owned `SourceLocation` duplicating `file`.
    static fn initOwned(alloc: std.mem.Allocator, file: []const u8, line: u32, column: u32): SourceLocation! {
        const dup = unsafe { alloc.dupe(u8, file) }?;
        return SourceLocation{ file: dup, line: line, column: column, owned: true };
    }

    fn eq(other: SourceLocation): bool {
        return _.line == other.line && _.column == other.column && std.mem.eql(u8, _.file, other.file);
    }

    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}:{d}:{d}", .{ _.file, _.line, _.column });
    }

    fn clone(alloc: std.mem.Allocator): SourceLocation! {
        if (_.owned) {
            return SourceLocation.initOwned(alloc, _.file, _.line, _.column);
        }
        return SourceLocation{ file: _.file, line: _.line, column: _.column, owned: false };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.file.len > 0) {
            unsafe { alloc.free(_.file); }
        }
        _.file = "";
        _.owned = false;
    }
}

/// Discriminant for `Source`.
pub enum SourceKind {
    File,
    Code,
    Custom,
}

/// The source for a configuration value (`File`, `Code`, or `Custom`).
pub struct Source {
    kind: SourceKind = .Custom,
    path_str: []const u8 = "",
    code_loc: SourceLocation = .{},
    custom_str: []const u8 = "",
    owned: bool = false,

    /// Constructs a `Source.File` from a borrowed path string.
    static fn file(path: []const u8): Source {
        return Source{ kind: .File, path_str: path, owned: false };
    }

    /// Constructs an owned `Source.File` by duplicating `path`.
    static fn fileOwned(alloc: std.mem.Allocator, path: []const u8): Source! {
        const dup = unsafe { alloc.dupe(u8, path) }?;
        return Source{ kind: .File, path_str: dup, owned: true };
    }

    /// Constructs a `Source.Code` from a `SourceLocation`.
    static fn code(loc: SourceLocation): Source {
        return Source{ kind: .Code, code_loc: loc, owned: false };
    }

    /// Constructs a `Source.Custom` from a borrowed string.
    static fn custom(text: []const u8): Source {
        return Source{ kind: .Custom, custom_str: text, owned: false };
    }

    /// Constructs an owned `Source.Custom` by duplicating `text`.
    static fn customOwned(alloc: std.mem.Allocator, text: []const u8): Source! {
        const dup = unsafe { alloc.dupe(u8, text) }?;
        return Source{ kind: .Custom, custom_str: dup, owned: true };
    }

    /// Returns the file path if `self` is `Source.File`.
    fn filePath(): ([]const u8)? {
        if (_.kind == .File) return _.path_str;
        return null;
    }

    /// Returns the code location if `self` is `Source.Code`.
    fn codeLocation(): SourceLocation? {
        if (_.kind == .Code) return _.code_loc;
        return null;
    }

    /// Returns the custom source string if `self` is `Source.Custom`.
    fn customStr(): ([]const u8)? {
        if (_.kind == .Custom) return _.custom_str;
        return null;
    }

    /// Structural equality.
    fn eq(other: Source): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .File => std.mem.eql(u8, _.path_str, other.path_str),
            .Code => _.code_loc.eq(other.code_loc),
            .Custom => std.mem.eql(u8, _.custom_str, other.custom_str),
        };
    }

    /// Formats the source for display.
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_.kind) {
            .File => unsafe { alloc.dupe(u8, _.path_str) },
            .Code => _.code_loc.formatAlloc(alloc),
            .Custom => unsafe { alloc.dupe(u8, _.custom_str) },
        };
    }

    /// Clones this `Source`.
    fn clone(alloc: std.mem.Allocator): Source! {
        return switch (_.kind) {
            .File => if (_.owned) Source.fileOwned(alloc, _.path_str) else Source.file(_.path_str),
            .Code => Source.code(_.code_loc.clone(alloc)?),
            .Custom => if (_.owned) Source.customOwned(alloc, _.custom_str) else Source.custom(_.custom_str),
        };
    }

    /// Frees any owned buffers.
    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            if (_.kind == .File && _.path_str.len > 0) {
                unsafe { alloc.free(_.path_str); }
            } else if (_.kind == .Custom && _.custom_str.len > 0) {
                unsafe { alloc.free(_.custom_str); }
            }
        }
        if (_.kind == .Code) {
            _.code_loc.deinit(alloc);
        }
        _.path_str = "";
        _.custom_str = "";
        _.owned = false;
    }
}

/// Function pointer type for custom key path interpolation.
pub type InterpolaterFn = *const fn (std.mem.Allocator, Profile, []const []const u8) anyerror![]u8;

/// Built-in interpolater mode or custom function pointer.
pub enum InterpolaterKind {
    Default,
    Env,
    Custom,
}

/// Default interpolater: `"{profile}.{k0}.{k1}..."`.
pub fn defaultInterpolater(alloc: std.mem.Allocator, profile: Profile, keys: []const []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);

    out.appendSlice(profile.asStr())?;
    out.appendByte('.')?;
    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        if (i > 0) out.appendByte('.')?;
        out.appendSlice(keys[i])?;
    }
    return out.toOwnedSlice();
}

/// Environment variable interpolater: uppercases all key segments and joins with `.`.
pub fn envInterpolater(alloc: std.mem.Allocator, profile: Profile, keys: []const []const u8): ([]u8)! {
    * = profile;
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < keys.len) : (i += 1) {
        if (i > 0) out.appendByte('.')?;
        for (b of keys[i]) {
            out.appendByte(toUpperByte(b))?;
        }
    }
    return out.toOwnedSlice();
}

/// Metadata about a configuration value: its source's name, location,
/// provide location, and key path interpolater.
pub struct Metadata {
    /// The name of the configuration source (e.g. `"TOML file"`, `"JSON source string"`).
    name: []const u8 = "Default",
    name_owned: bool = false,
    /// The source of the configuration value, if known.
    source: Source? = null,
    /// The source location where this provider was added to the Figment, if known.
    provide_location: SourceLocation? = null,
    /// Interpolater kind.
    interp_kind: InterpolaterKind = .Default,
    /// Custom interpolater callback when `interp_kind == .Custom`.
    custom_interp: InterpolaterFn? = null,

    /// Default metadata with name `"Default"` and no source.
    static fn Default(): Metadata {
        return Metadata{
            name: "Default",
            name_owned: false,
            source: null,
            provide_location: null,
            interp_kind: .Default,
            custom_interp: null,
        };
    }

    /// Creates a new `Metadata` with the given borrowed `name` and no source.
    static fn named(name: []const u8): Metadata {
        return Metadata{
            name: name,
            name_owned: false,
            source: null,
            provide_location: null,
            interp_kind: .Default,
            custom_interp: null,
        };
    }

    /// Creates a new `Metadata` with an owned copy of `name`.
    static fn namedOwned(alloc: std.mem.Allocator, name: []const u8): Metadata! {
        const dup = unsafe { alloc.dupe(u8, name) }?;
        return Metadata{
            name: dup,
            name_owned: true,
            source: null,
            provide_location: null,
            interp_kind: .Default,
            custom_interp: null,
        };
    }

    /// Creates a new `Metadata` with the given `name` and `source`.
    static fn from(name: []const u8, source: Source): Metadata {
        return Metadata{
            name: name,
            name_owned: false,
            source: source,
            provide_location: null,
            interp_kind: .Default,
            custom_interp: null,
        };
    }

    /// Creates a new `Metadata` with an owned `name` and `source`.
    static fn fromOwned(alloc: std.mem.Allocator, name: []const u8, source: Source): Metadata! {
        const dup = unsafe { alloc.dupe(u8, name) }?;
        return Metadata{
            name: dup,
            name_owned: true,
            source: source,
            provide_location: null,
            interp_kind: .Default,
            custom_interp: null,
        };
    }

    fn copySelf(): Metadata {
        return Metadata{
            name: _.name,
            name_owned: _.name_owned,
            source: _.source,
            provide_location: _.provide_location,
            interp_kind: _.interp_kind,
            custom_interp: _.custom_interp,
        };
    }

    /// Returns a copy of `self` with `source` set.
    fn withSource(source: Source): Metadata {
        let copy = _.copySelf();
        copy.source = source;
        return copy;
    }

    /// Returns a copy of `self` with `provide_location` set.
    fn withProvideLocation(loc: SourceLocation): Metadata {
        let copy = _.copySelf();
        copy.provide_location = loc;
        return copy;
    }

    /// Returns a copy of `self` configured to use the Env uppercase interpolater.
    fn withEnvInterpolater(): Metadata {
        let copy = _.copySelf();
        copy.interp_kind = .Env;
        copy.custom_interp = null;
        return copy;
    }

    /// Returns a copy of `self` configured to use a custom interpolater function.
    fn withInterpolater(f: InterpolaterFn): Metadata {
        let copy = _.copySelf();
        copy.interp_kind = .Custom;
        copy.custom_interp = f;
        return copy;
    }

    /// Runs the interpolater on `profile` and `keys`.
    fn interpolate(alloc: std.mem.Allocator, profile: Profile, keys: []const []const u8): ([]u8)! {
        return switch (_.interp_kind) {
            .Default => defaultInterpolater(alloc, profile, keys),
            .Env => envInterpolater(alloc, profile, keys),
            .Custom => blk: {
                if (f := _.custom_interp) {
                    break :blk f(alloc, profile, keys);
                }
                break :blk defaultInterpolater(alloc, profile, keys);
            },
        };
    }

    /// Equality compares `name` and `source` (matching upstream `PartialEq for Metadata`).
    fn eq(other: Metadata): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (s1 := _.source) {
            if (s2 := other.source) {
                return s1.eq(s2);
            }
            return false;
        }
        return other.source == null;
    }

    /// Clones this `Metadata`.
    fn clone(alloc: std.mem.Allocator): Metadata! {
        const cloned_name: []const u8 = if (_.name_owned) unsafe { alloc.dupe(u8, _.name) }? else _.name;
        errdefer if (_.name_owned) unsafe { alloc.free(cloned_name); }

        let cloned_source: Source? = null;
        if (s := _.source) {
            cloned_source = s.clone(alloc)?;
        }
        errdefer if (cs := cloned_source) {
            let mut_cs = cs;
            mut_cs.deinit(alloc);
        }

        let cloned_loc: SourceLocation? = null;
        if (loc := _.provide_location) {
            cloned_loc = loc.clone(alloc)?;
        }

        return Metadata{
            name: cloned_name,
            name_owned: _.name_owned,
            source: cloned_source,
            provide_location: cloned_loc,
            interp_kind: _.interp_kind,
            custom_interp: _.custom_interp,
        };
    }

    /// Frees any owned memory.
    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name_owned && _.name.len > 0) {
            unsafe { alloc.free(_.name); }
        }
        if (s := _.source) {
            let mut_s = s;
            mut_s.deinit(alloc);
        }
        if (loc := _.provide_location) {
            let mut_loc = loc;
            mut_loc.deinit(alloc);
        }
        _.name = "";
        _.name_owned = false;
        _.source = null;
        _.provide_location = null;
    }
}
