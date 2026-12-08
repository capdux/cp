// Provider contract and ProviderOutput result container.
// Mirrors `figment::Provider`.

const std = @import("std");
import { Profile } from "./profile.cp";
import { Metadata } from "./metadata.cp";
import { Tag, TagMap } from "./value/tag.cp";
import { Value, FigmentDict, ProfileMap } from "./value/value.cp";
import { FigmentDiagnostic } from "./error.cp";

/// Result returned by a `Provider`'s `data()` method: either a `ProfileMap` or a `FigmentDiagnostic`.
pub struct ProviderData {
    ok: bool = true,
    profiles: ProfileMap = ProfileMap.init(),
    err: FigmentDiagnostic = .{},

    static fn fromOk(profiles: ProfileMap): ProviderData {
        return ProviderData{ ok: true, profiles: profiles, err: .{} };
    }

    static fn fromErr(err: FigmentDiagnostic): ProviderData {
        return ProviderData{ ok: false, profiles: ProfileMap.init(), err: err };
    }

    fn isOk(): bool {
        return _.ok;
    }

    fn isErr(): bool {
        return !_.ok;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ok) {
            _.profiles.deinit(alloc);
        } else {
            _.err.deinit(alloc);
        }
    }
}

/// Unified concrete provider output bundle returned by any provider adapter,
/// enabling uniform ingestion by `Figment.provide()`.
pub struct ProviderBundle {
    metadata: Metadata = Metadata.Default(),
    data: ProviderData = ProviderData.fromOk(ProfileMap.init()),
    selected_profile: Profile? = null,
    metadata_map: TagMap<Metadata>? = null,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.metadata.deinit(alloc);
        _.data.deinit(alloc);
        if (p := _.selected_profile) {
            let mut_p = p;
            mut_p.deinit(alloc);
            _.selected_profile = null;
        }
        if (mm := _.metadata_map) {
            let mut_mm = mm;
            for (*entry of mut_mm.entries.items) {
                entry.value.deinit(alloc);
            }
            mut_mm.deinit(alloc);
            _.metadata_map = null;
        }
    }
}

/// Trait implemented by configuration source providers.
pub trait Provider {
    fn metadata(alloc: std.mem.Allocator): Metadata!;
    fn data(alloc: std.mem.Allocator): ProviderData!;
    fn profile(): Profile?;
}

/// A simple inline key-value provider equivalent to Rust's `impl Provider for (K, V)`
/// (i.e. `Serialized.global(key, value)`).
pub struct PairProvider {
    key: []const u8 = "",
    value: Value = .{},

    static fn init(key: []const u8, value: Value): PairProvider {
        return PairProvider{ key: key, value: value };
    }

    fn metadata(alloc: std.mem.Allocator): Metadata! {
        return Metadata.namedOwned(alloc, "(string, Value)");
    }

    fn data(alloc: std.mem.Allocator): ProviderData! {
        const cloned = _.value.clone(alloc)?;
        let dict = FigmentDict.init();
        errdefer dict.deinit(alloc);
        dict.insert(alloc, _.key, cloned)?;
        const pm = ProfileMap.single(alloc, Profile.Global(), dict)?;
        return ProviderData.fromOk(pm);
    }

    fn profile(): Profile? {
        return null;
    }
}
