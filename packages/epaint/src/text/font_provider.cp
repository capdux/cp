// packages/epaint/src/text/font_provider.cp — FontProvider callback & FontProviders coordinator (epaint::text::font_provider)
const std = @import("std");
import { FontFamily } from "./font_id.cp";
import { FontDefinitions, FontInsert } from "./font_definitions.cp";
import { FaceStore, FontFaceKey } from "./face_store.cp";
import { OwnedList } from "../util.cp";

/// Callback for on-demand font discovery for a grapheme cluster.
pub type DiscoverFontFn = fn (alloc: std.mem.Allocator, family: FontFamily, cluster: []const u8) FontInsert?;

/// Custom dynamic font provider (e.g. OS font discovery).
pub struct FontProvider {
    name: []const u8,
    discover_fn: DiscoverFontFn,

    pub static fn new(provider_name: []const u8, discover_fn: DiscoverFontFn): FontProvider {
        return FontProvider{
            name: provider_name,
            discover_fn: discover_fn,
        };
    }

    pub fn discover(alloc: std.mem.Allocator, family: FontFamily, cluster: []const u8): FontInsert? {
        return _.discover_fn(alloc, family, cluster);
    }
}

/// Manages configured `FontDefinitions` and optional dynamic `FontProvider`s.
pub struct FontProviders {
    providers: OwnedList<FontProvider> = OwnedList<FontProvider>.init(),
    discovered: OwnedList<FontInsert> = OwnedList<FontInsert>.init(),

    pub static fn default(): FontProviders {
        return FontProviders{
            providers: OwnedList<FontProvider>.init(),
            discovered: OwnedList<FontInsert>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.providers.deinit(alloc);
        for (*ins of _.discovered.items) {
            ins.deinit(alloc);
        }
        _.discovered.deinit(alloc);
    }

    pub fn addProvider(*_, alloc: std.mem.Allocator, provider: FontProvider): ! {
        _.providers.append(alloc, provider)?;
    }

    pub fn discoveredFonts(): []const FontInsert {
        return _.discovered.items;
    }

    /// Collect configured fonts for `family` from `definitions` and install them into `faces`.
    pub fn installForFamily(
        alloc: std.mem.Allocator,
        definitions: *const FontDefinitions,
        family: FontFamily,
        faces: *FaceStore,
        chain_out: *OwnedList<FontFaceKey>,
    ): ! {
        const names = definitions.familyFonts(family);
        for (font_name of names) {
            if (data := definitions.getFontData(font_name)) {
                const key = faces.install(alloc, font_name, data)?;
                let exists = false;
                for (k of chain_out.items) {
                    if (k.eq(key)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    chain_out.append(alloc, key)?;
                }
            }
        }
    }

    /// Ask registered providers to discover a font for `cluster` and install it into `faces`.
    pub fn discover(
        *_,
        alloc: std.mem.Allocator,
        faces: *FaceStore,
        family: FontFamily,
        cluster: []const u8,
    ): (FontFaceKey?)! {
        for (prov of _.providers.items) {
            if (ins := prov.discover(alloc, family, cluster)) {
                const key = faces.install(alloc, ins.name, ins.data)?;
                _.discovered.append(alloc, ins)?;
                return key;
            }
        }
        return null;
    }
}
