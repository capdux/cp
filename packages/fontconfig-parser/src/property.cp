// packages/fontconfig-parser/src/property.cp — Fontconfig property kinds (`PropertyKind`, `Property`)
// 1:1 port of crates.io/fontconfig-parser@0.5.9 `src/types/property.rs`

const std = @import("std");

/// Built-in Fontconfig pattern/font property identifiers plus `Dynamic` for custom properties.
pub enum PropertyKindTag {
    Family,
    FamilyLang,
    Style,
    StyleLang,
    FullName,
    FullNameLang,
    Slant,
    Weight,
    Size,
    Width,
    Aspect,
    PixelSize,
    Spacing,
    Foundry,
    Antialias,
    Hinting,
    HintStyle,
    VerticalLayout,
    AutoHint,
    GlobalAdvance,
    File,
    Index,
    Rasterizer,
    Outline,
    Scalable,
    Color,
    Scale,
    Dpi,
    Rgba,
    Lcdfilter,
    Minspace,
    Charset,
    Lang,
    Fontversion,
    Capability,
    Fontformat,
    Embolden,
    Embeddedbitmap,
    Decorative,
    Fontfeatures,
    Namelang,
    Prgname,
    Postscriptname,
    Fonthashint,
    Order,
    Matrix,
    PixelSizeFixupFactor,
    ScalingNotNeeded,
    Dynamic,
}

/// A Fontconfig property name, either one of the 48 known properties or a `Dynamic` custom string.
pub struct PropertyKind {
    tag: PropertyKindTag = PropertyKindTag.Family;
    dynamic_name: []const u8 = "";

    pub static fn default(): PropertyKind {
        return PropertyKind{ tag: PropertyKindTag.Family, dynamic_name: "" };
    }

    pub static fn fromTag(t: PropertyKindTag): PropertyKind {
        return PropertyKind{ tag: t, dynamic_name: "" };
    }

    pub static fn dynamic(name: []const u8): PropertyKind {
        return PropertyKind{ tag: PropertyKindTag.Dynamic, dynamic_name: name };
    }

    /// Parses any property name string into a known `PropertyKindTag` or `Dynamic(s)`.
    pub static fn fromStr(s: []const u8): PropertyKind {
        if (std.mem.eql(u8, s, "family")) return PropertyKind.fromTag(PropertyKindTag.Family);
        if (std.mem.eql(u8, s, "familylang")) return PropertyKind.fromTag(PropertyKindTag.FamilyLang);
        if (std.mem.eql(u8, s, "style")) return PropertyKind.fromTag(PropertyKindTag.Style);
        if (std.mem.eql(u8, s, "stylelang")) return PropertyKind.fromTag(PropertyKindTag.StyleLang);
        if (std.mem.eql(u8, s, "fullname")) return PropertyKind.fromTag(PropertyKindTag.FullName);
        if (std.mem.eql(u8, s, "fullnamelang")) return PropertyKind.fromTag(PropertyKindTag.FullNameLang);
        if (std.mem.eql(u8, s, "slant")) return PropertyKind.fromTag(PropertyKindTag.Slant);
        if (std.mem.eql(u8, s, "weight")) return PropertyKind.fromTag(PropertyKindTag.Weight);
        if (std.mem.eql(u8, s, "size")) return PropertyKind.fromTag(PropertyKindTag.Size);
        if (std.mem.eql(u8, s, "width")) return PropertyKind.fromTag(PropertyKindTag.Width);
        if (std.mem.eql(u8, s, "aspect")) return PropertyKind.fromTag(PropertyKindTag.Aspect);
        if (std.mem.eql(u8, s, "pixelsize")) return PropertyKind.fromTag(PropertyKindTag.PixelSize);
        if (std.mem.eql(u8, s, "spacing")) return PropertyKind.fromTag(PropertyKindTag.Spacing);
        if (std.mem.eql(u8, s, "foundry")) return PropertyKind.fromTag(PropertyKindTag.Foundry);
        if (std.mem.eql(u8, s, "antialias")) return PropertyKind.fromTag(PropertyKindTag.Antialias);
        if (std.mem.eql(u8, s, "hinting")) return PropertyKind.fromTag(PropertyKindTag.Hinting);
        if (std.mem.eql(u8, s, "hintstyle")) return PropertyKind.fromTag(PropertyKindTag.HintStyle);
        if (std.mem.eql(u8, s, "verticallayout")) return PropertyKind.fromTag(PropertyKindTag.VerticalLayout);
        if (std.mem.eql(u8, s, "autohint")) return PropertyKind.fromTag(PropertyKindTag.AutoHint);
        if (std.mem.eql(u8, s, "globaladvance")) return PropertyKind.fromTag(PropertyKindTag.GlobalAdvance);
        if (std.mem.eql(u8, s, "file")) return PropertyKind.fromTag(PropertyKindTag.File);
        if (std.mem.eql(u8, s, "index")) return PropertyKind.fromTag(PropertyKindTag.Index);
        if (std.mem.eql(u8, s, "rasterizer")) return PropertyKind.fromTag(PropertyKindTag.Rasterizer);
        if (std.mem.eql(u8, s, "outline")) return PropertyKind.fromTag(PropertyKindTag.Outline);
        if (std.mem.eql(u8, s, "scalable")) return PropertyKind.fromTag(PropertyKindTag.Scalable);
        if (std.mem.eql(u8, s, "color")) return PropertyKind.fromTag(PropertyKindTag.Color);
        if (std.mem.eql(u8, s, "scale")) return PropertyKind.fromTag(PropertyKindTag.Scale);
        if (std.mem.eql(u8, s, "dpi")) return PropertyKind.fromTag(PropertyKindTag.Dpi);
        if (std.mem.eql(u8, s, "rgba")) return PropertyKind.fromTag(PropertyKindTag.Rgba);
        if (std.mem.eql(u8, s, "lcdfilter")) return PropertyKind.fromTag(PropertyKindTag.Lcdfilter);
        if (std.mem.eql(u8, s, "minspace")) return PropertyKind.fromTag(PropertyKindTag.Minspace);
        if (std.mem.eql(u8, s, "charset")) return PropertyKind.fromTag(PropertyKindTag.Charset);
        if (std.mem.eql(u8, s, "lang")) return PropertyKind.fromTag(PropertyKindTag.Lang);
        if (std.mem.eql(u8, s, "fontversion")) return PropertyKind.fromTag(PropertyKindTag.Fontversion);
        if (std.mem.eql(u8, s, "capability")) return PropertyKind.fromTag(PropertyKindTag.Capability);
        if (std.mem.eql(u8, s, "fontformat")) return PropertyKind.fromTag(PropertyKindTag.Fontformat);
        if (std.mem.eql(u8, s, "embolden")) return PropertyKind.fromTag(PropertyKindTag.Embolden);
        if (std.mem.eql(u8, s, "embeddedbitmap")) return PropertyKind.fromTag(PropertyKindTag.Embeddedbitmap);
        if (std.mem.eql(u8, s, "decorative")) return PropertyKind.fromTag(PropertyKindTag.Decorative);
        if (std.mem.eql(u8, s, "fontfeatures")) return PropertyKind.fromTag(PropertyKindTag.Fontfeatures);
        if (std.mem.eql(u8, s, "namelang")) return PropertyKind.fromTag(PropertyKindTag.Namelang);
        if (std.mem.eql(u8, s, "prgname")) return PropertyKind.fromTag(PropertyKindTag.Prgname);
        if (std.mem.eql(u8, s, "postscriptname")) return PropertyKind.fromTag(PropertyKindTag.Postscriptname);
        if (std.mem.eql(u8, s, "fonthashint")) return PropertyKind.fromTag(PropertyKindTag.Fonthashint);
        if (std.mem.eql(u8, s, "order")) return PropertyKind.fromTag(PropertyKindTag.Order);
        if (std.mem.eql(u8, s, "matrix")) return PropertyKind.fromTag(PropertyKindTag.Matrix);
        if (std.mem.eql(u8, s, "pixelsizefixupfactor")) return PropertyKind.fromTag(PropertyKindTag.PixelSizeFixupFactor);
        if (std.mem.eql(u8, s, "scalingnotneeded")) return PropertyKind.fromTag(PropertyKindTag.ScalingNotNeeded);
        return PropertyKind.dynamic(s);
    }

    pub fn asStr(): []const u8 {
        return switch (_.tag) {
            .Family => "family",
            .FamilyLang => "familylang",
            .Style => "style",
            .StyleLang => "stylelang",
            .FullName => "fullname",
            .FullNameLang => "fullnamelang",
            .Slant => "slant",
            .Weight => "weight",
            .Size => "size",
            .Width => "width",
            .Aspect => "aspect",
            .PixelSize => "pixelsize",
            .Spacing => "spacing",
            .Foundry => "foundry",
            .Antialias => "antialias",
            .Hinting => "hinting",
            .HintStyle => "hintstyle",
            .VerticalLayout => "verticallayout",
            .AutoHint => "autohint",
            .GlobalAdvance => "globaladvance",
            .File => "file",
            .Index => "index",
            .Rasterizer => "rasterizer",
            .Outline => "outline",
            .Scalable => "scalable",
            .Color => "color",
            .Scale => "scale",
            .Dpi => "dpi",
            .Rgba => "rgba",
            .Lcdfilter => "lcdfilter",
            .Minspace => "minspace",
            .Charset => "charset",
            .Lang => "lang",
            .Fontversion => "fontversion",
            .Capability => "capability",
            .Fontformat => "fontformat",
            .Embolden => "embolden",
            .Embeddedbitmap => "embeddedbitmap",
            .Decorative => "decorative",
            .Fontfeatures => "fontfeatures",
            .Namelang => "namelang",
            .Prgname => "prgname",
            .Postscriptname => "postscriptname",
            .Fonthashint => "fonthashint",
            .Order => "order",
            .Matrix => "matrix",
            .PixelSizeFixupFactor => "pixelsizefixupfactor",
            .ScalingNotNeeded => "scalingnotneeded",
            .Dynamic => _.dynamic_name,
        };
    }

    pub fn eq(other: PropertyKind): bool {
        if (_.tag != other.tag) return false;
        if (_.tag == PropertyKindTag.Dynamic) {
            return std.mem.eql(u8, _.dynamic_name, other.dynamic_name);
        }
        return true;
    }
}
