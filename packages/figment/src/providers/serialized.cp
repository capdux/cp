// `Serialized` provider: sources configuration directly from in-memory values or dictionaries.
// Mirrors `figment::providers::Serialized`.

const std = @import("std");
import { Profile } from "../profile.cp";
import { Metadata, Source, SourceLocation } from "../metadata.cp";
import { Value, FigmentDict, ProfileMap } from "../value/value.cp";
import { FigmentDiagnostic } from "../error.cp";
import { ProviderData, ProviderBundle } from "../provider.cp";
import { nest } from "../util.cp";

/// A `Provider` that sources values directly from an in-memory `Value` or `FigmentDict`.
///
/// - Unkeyed (`defaults`, `globals`, `from`): value must be a `Value.Dict` and is emitted
///   directly into `profile`.
/// - Keyed (`default`, `global`, `.key("a.b.c")`): value can be any `Value` and is nested
///   along `.` segments into `profile`.
pub struct Serialized {
    /// The value to emit.
    value: Value = .{},
    /// Optional dot-delimited key path (`a.b.c`) to nest `value` under.
    key_path: ([]const u8)? = null,
    key_owned: bool = false,
    /// Target profile (defaults to `Profile.Default()`).
    target_profile: Profile = Profile.Default(),
    /// Optional type name used in `Metadata.name`.
    type_name: []const u8 = "Serialized",
    /// Optional source code location.
    loc: SourceLocation? = null,

    /// Constructs an unkeyed `Serialized` provider emitting `value` to `prof`.
    static fn from(value: Value, prof: Profile): Serialized {
        return Serialized{
            value: value,
            key_path: null,
            key_owned: false,
            target_profile: prof,
            type_name: "Value",
            loc: null,
        };
    }

    /// Emits `dict` (unkeyed) into `Profile.Default()`.
    static fn defaults(dict: FigmentDict): Serialized {
        return Serialized.from(Value.fromDict(dict), Profile.Default());
    }

    /// Emits `dict` (unkeyed) into `Profile.Global()`.
    static fn globals(dict: FigmentDict): Serialized {
        return Serialized.from(Value.fromDict(dict), Profile.Global());
    }

    /// Emits `value` under dot-path `k` into `Profile.Default()`.
    static fn default(k: []const u8, value: Value): Serialized {
        return Serialized{
            value: value,
            key_path: k,
            key_owned: false,
            target_profile: Profile.Default(),
            type_name: "Value",
            loc: null,
        };
    }

    /// Emits `value` under dot-path `k` into `Profile.Global()`.
    static fn global(k: []const u8, value: Value): Serialized {
        return Serialized{
            value: value,
            key_path: k,
            key_owned: false,
            target_profile: Profile.Global(),
            type_name: "Value",
            loc: null,
        };
    }

    // --- Typed convenience constructors ---

    static fn defaultStr(k: []const u8, s: []const u8): Serialized {
        return Serialized.default(k, Value.fromStr(s)).withTypeName("string");
    }

    static fn defaultInt(k: []const u8, n: i64): Serialized {
        return Serialized.default(k, Value.fromI64(n)).withTypeName("i64");
    }

    static fn defaultUint(k: []const u8, n: u64): Serialized {
        return Serialized.default(k, Value.fromU64(n)).withTypeName("u64");
    }

    static fn defaultFloat(k: []const u8, f: f64): Serialized {
        return Serialized.default(k, Value.fromF64(f)).withTypeName("f64");
    }

    static fn defaultBool(k: []const u8, b: bool): Serialized {
        return Serialized.default(k, Value.fromBool(b)).withTypeName("bool");
    }

    static fn globalStr(k: []const u8, s: []const u8): Serialized {
        return Serialized.global(k, Value.fromStr(s)).withTypeName("string");
    }

    static fn globalInt(k: []const u8, n: i64): Serialized {
        return Serialized.global(k, Value.fromI64(n)).withTypeName("i64");
    }

    static fn globalUint(k: []const u8, n: u64): Serialized {
        return Serialized.global(k, Value.fromU64(n)).withTypeName("u64");
    }

    static fn globalFloat(k: []const u8, f: f64): Serialized {
        return Serialized.global(k, Value.fromF64(f)).withTypeName("f64");
    }

    static fn globalBool(k: []const u8, b: bool): Serialized {
        return Serialized.global(k, Value.fromBool(b)).withTypeName("bool");
    }

    // --- Builder methods ---

    fn copySelf(): Serialized {
        return Serialized{
            value: _.value,
            key_path: _.key_path,
            key_owned: _.key_owned,
            target_profile: _.target_profile,
            type_name: _.type_name,
            loc: _.loc,
        };
    }

    /// Sets the target profile to emit the serialized value to.
    fn profile(p: Profile): Serialized {
        let copy = _.copySelf();
        copy.target_profile = p;
        return copy;
    }

    /// Sets the target profile by string name.
    fn profileName(name: []const u8): Serialized {
        return _.profile(Profile.constNew(name));
    }

    /// Sets the dot-delimited key path to emit the serialized value to.
    fn key(k: []const u8): Serialized {
        let copy = _.copySelf();
        copy.key_path = k;
        copy.key_owned = false;
        return copy;
    }

    /// Sets the type name reported in `Metadata`.
    fn withTypeName(name: []const u8): Serialized {
        let copy = _.copySelf();
        copy.type_name = name;
        return copy;
    }

    /// Sets the source code location reported in `Metadata.source`.
    fn withLocation(loc: SourceLocation): Serialized {
        let copy = _.copySelf();
        copy.loc = loc;
        return copy;
    }

    // --- Provider implementation ---

    fn metadata(alloc: std.mem.Allocator): Metadata! {
        let md = Metadata.namedOwned(alloc, _.type_name)?;
        if (l := _.loc) {
            md.source = Source.code(l.clone(alloc)?);
        }
        return md;
    }

    fn data(alloc: std.mem.Allocator): ProviderData! {
        const val_clone = _.value.clone(alloc)?;
        if (k := _.key_path) {
            const nested = nest(alloc, k, val_clone)?;
            if (nested.kind != .Dict) {
                let mut_nested = nested;
                const act = mut_nested.toActual();
                mut_nested.deinit(alloc);
                return ProviderData.fromErr(FigmentDiagnostic.invalidType(act, "map"));
            }
            const pm = ProfileMap.single(alloc, _.target_profile, nested.dict_val)?;
            return ProviderData.fromOk(pm);
        }
        if (val_clone.kind != .Dict) {
            let mut_val = val_clone;
            const act = mut_val.toActual();
            mut_val.deinit(alloc);
            return ProviderData.fromErr(FigmentDiagnostic.invalidType(act, "map"));
        }
        const pm = ProfileMap.single(alloc, _.target_profile, val_clone.dict_val)?;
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
        if (_.key_owned) {
            if (k := _.key_path) {
                if (k.len > 0) unsafe { alloc.free(k); }
            }
        }
        _.target_profile.deinit(alloc);
        if (l := _.loc) {
            let mut_l = l;
            mut_l.deinit(alloc);
        }
    }
}
