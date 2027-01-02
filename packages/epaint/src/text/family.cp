// packages/epaint/src/text/family.cp — Font family fallback chain & char-to-face cache (epaint::text::family)
const std = @import("std");
import { FontFamily } from "./font_id.cp";
import { FontDefinitions } from "./font_definitions.cp";
import { FaceStore, FontFaceKey } from "./face_store.cp";
import { FontProviders } from "./font_provider.cp";
import { nextCodepoint } from "./unicode.cp";
import { OwnedList } from "../util.cp";

/// Compact integer index of a `Family` inside `FontsImpl`.
pub struct FamilyKey {
    index: usize = 0,

    pub static fn new(idx: usize): FamilyKey {
        return FamilyKey{ index: idx };
    }

    pub fn eq(other: FamilyKey): bool {
        return _.index == other.index;
    }
}

struct CharFaceEntry {
    chr: u21,
    key: FontFaceKey,
}

/// Fallback chain of `FontFaceKey`s for a single `FontFamily`, with char resolution caching.
pub struct Family {
    family: FontFamily,
    chain: OwnedList<FontFaceKey> = OwnedList<FontFaceKey>.init(),
    face_cache: OwnedList<CharFaceEntry> = OwnedList<CharFaceEntry>.init(),

    pub static fn new(
        alloc: std.mem.Allocator,
        family: FontFamily,
        definitions: *const FontDefinitions,
        faces: *FaceStore,
        providers: *FontProviders,
    ): Family! {
        let fam = Family{
            family: family,
            chain: OwnedList<FontFaceKey>.init(),
            face_cache: OwnedList<CharFaceEntry>.init(),
        };
        errdefer fam.deinit(alloc);
        providers.installForFamily(alloc, definitions, family, faces, &fam.chain)?;
        return fam;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.chain.deinit(alloc);
        _.face_cache.deinit(alloc);
    }

    pub fn getFamily(): FontFamily {
        return _.family;
    }

    /// Primary face key for this family, if any.
    pub fn primary(): FontFaceKey? {
        if (_.chain.items.len == 0) return null;
        return _.chain.items[0];
    }

    fn notdefFace(): FontFaceKey {
        return _.primary() ?? FontFaceKey.INVALID;
    }

    /// Resolve which `FontFaceKey` in the fallback chain owns character `c`.
    pub fn resolve(*_, alloc: std.mem.Allocator, faces: *FaceStore, providers: *FontProviders, c: u21): FontFaceKey! {
        for (entry of _.face_cache.items) {
            if (entry.chr == c) return entry.key;
        }
        let buf: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(c, &buf) catch 0;
        return _.resolveSlow(alloc, faces, providers, buf[0..n], c);
    }

    /// Resolve which `FontFaceKey` owns the first character of `cluster`.
    pub fn resolveCluster(
        *_,
        alloc: std.mem.Allocator,
        faces: *FaceStore,
        providers: *FontProviders,
        cluster: []const u8,
    ): FontFaceKey! {
        let idx: usize = 0;
        const base_char = nextCodepoint(cluster, &idx) ?? return _.notdefFace();
        for (entry of _.face_cache.items) {
            if (entry.chr == base_char) return entry.key;
        }
        return _.resolveSlow(alloc, faces, providers, cluster, base_char);
    }

    fn resolveSlow(
        *_,
        alloc: std.mem.Allocator,
        faces: *FaceStore,
        providers: *FontProviders,
        cluster: []const u8,
        c: u21,
    ): FontFaceKey! {
        let found: FontFaceKey? = _.findFaceForChar(c, faces);
        if (found == null) {
            if (disc := providers.discover(alloc, faces, _.family, cluster)?) {
                let in_chain = false;
                for (k of _.chain.items) {
                    if (k.eq(disc)) {
                        in_chain = true;
                        break;
                    }
                }
                if (!in_chain) {
                    _.chain.append(alloc, disc)?;
                }
                found = disc;
            }
        }
        const resolved = found ?? _.notdefFace();
        _.face_cache.append(alloc, CharFaceEntry{ chr: c, key: resolved })?;
        return resolved;
    }

    fn findFaceForChar(c: u21, faces: *const FaceStore): FontFaceKey? {
        for (key of _.chain.items) {
            if (face := faces.get(key)) {
                if (face.glyphIdResolution(c) != null) {
                    return key;
                }
            }
        }
        return null;
    }

    /// Return the list of face names in priority order.
    pub fn faceNames(alloc: std.mem.Allocator, faces: *const FaceStore): OwnedList<[]const u8>! {
        let out = OwnedList<[]const u8>.init();
        errdefer out.deinit(alloc);
        for (key of _.chain.items) {
            if (face := faces.get(key)) {
                out.append(alloc, face.getName())?;
            }
        }
        return out;
    }
}
