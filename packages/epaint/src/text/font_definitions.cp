// packages/epaint/src/text/font_definitions.cp — FontDefinitions, FontInsert, InsertFontFamily, FontPriority (epaint::text::font_definitions)
const std = @import("std");
import { FontFamily } from "./font_id.cp";
import { FontData } from "./font_data.cp";
import { OwnedList } from "../util.cp";

/// Whether an inserted font goes before or after existing fonts of a family.
pub enum FontPriority {
    /// Prefer this font before all existing ones.
    Highest,
    /// Use this font as a fallback after all existing ones.
    Lowest,

    pub fn eq(other: FontPriority): bool {
        return _ == other;
    }
}

/// Where in the fallback chain of a `FontFamily` a `FontInsert` goes.
pub struct InsertFontFamily {
    family: FontFamily,
    priority: FontPriority = .Highest,

    pub static fn new(family: FontFamily, priority: FontPriority): InsertFontFamily {
        return InsertFontFamily{ family: family, priority: priority };
    }
}

/// A font to add to `FontDefinitions`, and which families to add it to.
pub struct FontInsert {
    name: []const u8,
    data: FontData,
    families: OwnedList<InsertFontFamily> = OwnedList<InsertFontFamily>.init(),

    pub static fn new(name: []const u8, data: FontData): FontInsert {
        return FontInsert{
            name: name,
            data: data,
            families: OwnedList<InsertFontFamily>.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        _.families.deinit(alloc);
    }
}

/// Named font entry inside `FontDefinitions`.
pub struct NamedFontData {
    name: []const u8,
    data: FontData,
}

/// Family fallback list entry inside `FontDefinitions`.
pub struct FamilyFontList {
    family: FontFamily,
    font_names: OwnedList<[]const u8> = OwnedList<[]const u8>.init(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.font_names.deinit(alloc);
    }
}

/// Describes a set of pre-configured fonts and per-family fallback chains.
pub struct FontDefinitions {
    /// Registered font names and their definitions.
    font_data: OwnedList<NamedFontData> = OwnedList<NamedFontData>.init(),
    /// Which font names (in priority order) to use for each `FontFamily`.
    families: OwnedList<FamilyFontList> = OwnedList<FamilyFontList>.init(),

    /// Create an empty `FontDefinitions` with empty Proportional and Monospace families.
    pub static fn empty(alloc: std.mem.Allocator): FontDefinitions! {
        let defs = FontDefinitions{
            font_data: OwnedList<NamedFontData>.init(),
            families: OwnedList<FamilyFontList>.init(),
        };
        errdefer defs.deinit(alloc);
        defs.families.append(alloc, FamilyFontList{ family: .Proportional, font_names: OwnedList<[]const u8>.init() })?;
        defs.families.append(alloc, FamilyFontList{ family: .Monospace, font_names: OwnedList<[]const u8>.init() })?;
        return defs;
    }

    /// Create default `FontDefinitions` with built-in builtin proportional & monospace entries.
    pub static fn default(alloc: std.mem.Allocator): FontDefinitions! {
        let defs = FontDefinitions.empty(alloc)?;
        errdefer defs.deinit(alloc);
        defs.insertFontData(alloc, "Ubuntu-Light", FontData.fromStatic(""))?;
        defs.insertFontData(alloc, "Hack", FontData.fromStatic(""))?;
        defs.addFontToFamily(alloc, .Proportional, "Ubuntu-Light", .Lowest)?;
        defs.addFontToFamily(alloc, .Monospace, "Hack", .Lowest)?;
        defs.addFontToFamily(alloc, .Monospace, "Ubuntu-Light", .Lowest)?;
        return defs;
    }

    /// Free all allocated lists and owned font data.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*entry of _.font_data.items) {
            entry.data.deinit(alloc);
        }
        _.font_data.deinit(alloc);
        for (*fam of _.families.items) {
            fam.deinit(alloc);
        }
        _.families.deinit(alloc);
    }

    /// Insert or replace named `FontData`.
    pub fn insertFontData(*_, alloc: std.mem.Allocator, name: []const u8, data: FontData): ! {
        for (*entry of _.font_data.items) {
            if (std.mem.eql(u8, entry.name, name)) {
                entry.data.deinit(alloc);
                entry.data = data;
                return;
            }
        }
        _.font_data.append(alloc, NamedFontData{ name: name, data: data })?;
    }

    /// Look up `FontData` by name.
    pub fn getFontData(name: []const u8): FontData? {
        for (entry of _.font_data.items) {
            if (std.mem.eql(u8, entry.name, name)) {
                return entry.data;
            }
        }
        return null;
    }

    /// Add a font name to a family's fallback chain with the given priority.
    pub fn addFontToFamily(*_, alloc: std.mem.Allocator, family: FontFamily, font_name: []const u8, priority: FontPriority): ! {
        for (*fam of _.families.items) {
            if (fam.family.eq(family)) {
                switch (priority) {
                    .Highest => fam.font_names.insert(alloc, 0, font_name)?,
                    .Lowest => fam.font_names.append(alloc, font_name)?,
                }
                return;
            }
        }
        let new_list = FamilyFontList{ family: family, font_names: OwnedList<[]const u8>.init() };
        errdefer new_list.deinit(alloc);
        new_list.font_names.append(alloc, font_name)?;
        _.families.append(alloc, new_list)?;
    }

    /// Return the ordered list of font names configured for `family`.
    pub fn familyFonts(family: FontFamily): []const []const u8 {
        for (fam of _.families.items) {
            if (fam.family.eq(family)) {
                return fam.font_names.items;
            }
        }
        return [];
    }

    /// Built-in font names used by epaint.
    pub static fn builtinFontNames(): [2][]const u8 {
        return ["Ubuntu-Light", "Hack"];
    }
}
