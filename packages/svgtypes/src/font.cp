// Copyright 2024 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/font.rs`).

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream, isDigit } from "./stream.cp";
import { parseLength } from "./geometry.cp";

/// A type of font family.
pub enum FontFamily {
    /// A serif font.
    Serif,
    /// A sans-serif font.
    SansSerif,
    /// A cursive font.
    Cursive,
    /// A fantasy font.
    Fantasy,
    /// A monospace font.
    Monospace,
    /// A custom named font (owned slice when parsed via `parseFontFamilies`).
    Named: []const u8,

    /// Frees the owned name slice if this variant is `Named`.
    fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_) {
            .Named s => unsafe { alloc.free(s) },
            else => {},
        }
    }

    /// Formats the font family matching upstream `Display`.
    fn toDisplayString(alloc: std.mem.Allocator): []u8! {
        switch (_) {
            .Monospace => return try unsafe { alloc.dupe(u8, "monospace") },
            .Serif => return try unsafe { alloc.dupe(u8, "serif") },
            .SansSerif => return try unsafe { alloc.dupe(u8, "sans-serif") },
            .Cursive => return try unsafe { alloc.dupe(u8, "cursive") },
            .Fantasy => return try unsafe { alloc.dupe(u8, "fantasy") },
            .Named s => return try std.fmt.allocPrint(alloc, "\"{s}\"", .{s}),
        }
    }
}

/// Frees a slice of `FontFamily` returned by `parseFontFamilies`.
pub fn freeFontFamilies(alloc: std.mem.Allocator, families: []FontFamily) {
    let i: usize = 0;
    while (i < families.len) : (i += 1) {
        let f = families[i];
        f.deinit(alloc);
    }
    unsafe { alloc.free(families); }
}

/// Parses a list of font families and generic families from `text`.
pub fn parseFontFamilies(alloc: std.mem.Allocator, text: []const u8): ([]FontFamily)! {
    let s = Stream.from(text);
    const families = try parseFontFamiliesStream(alloc, *s);
    errdefer freeFontFamilies(alloc, families);
    s.skipSpaces();
    if (!s.atEnd()) {
        return SvgError.UnexpectedData;
    }
    return families;
}

/// Parses a comma-separated list of font families from `s`.
pub fn parseFontFamiliesStream(alloc: std.mem.Allocator, s: *Stream): ([]FontFamily)! {
    let families = std.ArrayList(FontFamily).empty;
    errdefer {
        for (*fam of families.items) {
            fam.deinit(alloc);
        }
        families.deinit(alloc);
    }

    while (!s.atEnd()) {
        s.skipSpaces();
        const ch = try s.currByte();
        if (ch == '\'' || ch == '"') {
            const res = try s.parseQuotedString();
            if (res.len > 0) {
                const owned = try unsafe { alloc.dupe(u8, res) };
                try families.append(alloc, .Named(owned));
            }
        } else {
            let joined = std.ArrayList(u8).empty;
            defer joined.deinit(alloc);
            let first_ident = true;

            while (!s.atEnd() && s.currByteUnchecked() != ',') {
                const ident = try s.parseIdent();
                if (!first_ident) {
                    try joined.append(alloc, ' ');
                }
                try joined.appendSlice(alloc, ident);
                first_ident = false;
                s.skipSpaces();
            }

            if (joined.items.len > 0) {
                if (std.mem.eql(u8, joined.items, "serif")) {
                    try families.append(alloc, .Serif);
                } else if (std.mem.eql(u8, joined.items, "sans-serif")) {
                    try families.append(alloc, .SansSerif);
                } else if (std.mem.eql(u8, joined.items, "cursive")) {
                    try families.append(alloc, .Cursive);
                } else if (std.mem.eql(u8, joined.items, "fantasy")) {
                    try families.append(alloc, .Fantasy);
                } else if (std.mem.eql(u8, joined.items, "monospace")) {
                    try families.append(alloc, .Monospace);
                } else {
                    const owned = try unsafe { alloc.dupe(u8, joined.items) };
                    try families.append(alloc, .Named(owned));
                }
            }
        }

        if (!s.atEnd()) {
            if (s.currByteUnchecked() == ',') {
                s.advance(1);
            } else {
                break;
            }
        }
    }

    return try families.toOwnedSlice(alloc);
}

/// The values of a CSS `font` shorthand property.
pub struct FontShorthand {
    /// The font style (`italic`, `oblique`).
    font_style: ([]const u8)?;
    /// The font variant (`small-caps`).
    font_variant: ([]const u8)?;
    /// The font weight (`bold`, `bolder`, `lighter`, `100`..`900`).
    font_weight: ([]const u8)?;
    /// The font stretch (`condensed`, `expanded`, etc.).
    font_stretch: ([]const u8)?;
    /// The font size slice.
    font_size: []const u8;
    /// The remaining font family slice.
    font_family: []const u8;

    /// Parses the `font` shorthand from `text`.
    pub static fn fromStr(text: []const u8): FontShorthand! {
        let stream = Stream.from(text);
        stream.skipSpaces();

        let prev_pos = stream.pos();
        let font_style: ([]const u8)? = null;
        let font_variant: ([]const u8)? = null;
        let font_weight: ([]const u8)? = null;
        let font_stretch: ([]const u8)? = null;

        let iter: usize = 0;
        while (iter < 4) {
            const ident = stream.consumeAsciiIdent();
            if (std.mem.eql(u8, ident, "normal")) {
                // Ignore `normal` since it's ambiguous across the 4 optional properties.
            } else if (std.mem.eql(u8, ident, "small-caps")) {
                font_variant = ident;
            } else if (std.mem.eql(u8, ident, "italic") || std.mem.eql(u8, ident, "oblique")) {
                font_style = ident;
            } else if (isFontWeightKeyword(ident)) {
                font_weight = ident;
            } else if (isFontStretchKeyword(ident)) {
                font_stretch = ident;
            } else {
                // Backtrack and parse font-size and font-family.
                stream = Stream.from(text);
                stream.advance(prev_pos);
                break;
            }
            stream.skipSpaces();
            prev_pos = stream.pos();
            iter += 1;
        }

        prev_pos = stream.pos();
        const curr = try stream.currByte();
        if (isDigit(curr)) {
            * = try parseLength(*stream);
        } else {
            const size = stream.consumeAsciiIdent();
            if (!isFontSizeKeyword(size)) {
                return SvgError.UnexpectedData;
            }
        }

        const font_size = stream.sliceBack(prev_pos);
        stream.skipSpaces();

        if (!stream.atEnd() && stream.currByteUnchecked() == '/') {
            // Ignore line height since it has no effect in SVG.
            stream.advance(1);
            stream.skipSpaces();
            * = try parseLength(*stream);
            stream.skipSpaces();
        }

        if (stream.atEnd()) {
            return SvgError.UnexpectedEndOfStream;
        }

        const font_family = stream.sliceTail();
        return FontShorthand {
            font_style: font_style,
            font_variant: font_variant,
            font_weight: font_weight,
            font_stretch: font_stretch,
            font_size: font_size,
            font_family: font_family,
        };
    }
}

fn isFontWeightKeyword(s: []const u8): bool {
    return std.mem.eql(u8, s, "bold")
        || std.mem.eql(u8, s, "bolder")
        || std.mem.eql(u8, s, "lighter")
        || std.mem.eql(u8, s, "100")
        || std.mem.eql(u8, s, "200")
        || std.mem.eql(u8, s, "300")
        || std.mem.eql(u8, s, "400")
        || std.mem.eql(u8, s, "500")
        || std.mem.eql(u8, s, "600")
        || std.mem.eql(u8, s, "700")
        || std.mem.eql(u8, s, "800")
        || std.mem.eql(u8, s, "900");
}

fn isFontStretchKeyword(s: []const u8): bool {
    return std.mem.eql(u8, s, "ultra-condensed")
        || std.mem.eql(u8, s, "extra-condensed")
        || std.mem.eql(u8, s, "condensed")
        || std.mem.eql(u8, s, "semi-condensed")
        || std.mem.eql(u8, s, "semi-expanded")
        || std.mem.eql(u8, s, "expanded")
        || std.mem.eql(u8, s, "extra-expanded")
        || std.mem.eql(u8, s, "ultra-expanded");
}

fn isFontSizeKeyword(s: []const u8): bool {
    return std.mem.eql(u8, s, "xx-small")
        || std.mem.eql(u8, s, "x-small")
        || std.mem.eql(u8, s, "small")
        || std.mem.eql(u8, s, "medium")
        || std.mem.eql(u8, s, "large")
        || std.mem.eql(u8, s, "x-large")
        || std.mem.eql(u8, s, "xx-large")
        || std.mem.eql(u8, s, "larger")
        || std.mem.eql(u8, s, "smaller");
}
