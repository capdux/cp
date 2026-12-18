// Copyright 2018-2022 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2:
// `funciri.rs`, `paint.rs`, `paint_order.rs`, `enable_background.rs`.

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream } from "./stream.cp";
import { Color } from "./color.cp";

// ============================================================================
// IRI & FuncIRI (`funciri.rs`)
// ============================================================================

/// Representation of the `<IRI>` type (`#id`).
pub struct IRI {
    id: []const u8;

    /// Parses an `IRI` from `text`.
    pub static fn fromStr(text: []const u8): IRI! {
        let s = Stream.from(text);
        const link = try parseIri(*s);
        s.skipSpaces();
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return IRI { id: link };
    }

    /// Compares two `IRI` values for equality.
    pub fn eql(other: IRI): bool {
        return std.mem.eql(u8, _.id, other.id);
    }
}

/// Representation of the `<FuncIRI>` type (`url(#id)`).
pub struct FuncIRI {
    id: []const u8;

    /// Parses a `FuncIRI` from `text`.
    pub static fn fromStr(text: []const u8): FuncIRI! {
        let s = Stream.from(text);
        const link = try parseFuncIri(*s);
        s.skipSpaces();
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return FuncIRI { id: link };
    }

    /// Compares two `FuncIRI` values for equality.
    pub fn eql(other: FuncIRI): bool {
        return std.mem.eql(u8, _.id, other.id);
    }
}

/// Parses an `<IRI>` (`#link`) from `s`.
pub fn parseIri(s: *Stream): ([]const u8)! {
    s.skipSpaces();
    try s.consumeByte('#');
    const link = s.consumeUntilByte(' ');
    if (link.len == 0) {
        return SvgError.InvalidValue;
    }
    return link;
}

/// Parses a `<FuncIRI>` (`url(#link)`, with optional single/double quotes) from `s`.
pub fn parseFuncIri(s: *Stream): ([]const u8)! {
    s.skipSpaces();
    try s.consumeString("url(");
    s.skipSpaces();

    let quote: u8? = null;
    if (!s.atEnd()) {
        const b = s.currByteUnchecked();
        if (b == '\'' || b == '"') {
            quote = b;
            s.advance(1);
            s.skipSpaces();
        }
    }

    try s.consumeByte('#');
    let link: []const u8 = "";
    if (q := quote) {
        link = std.mem.trimEnd(u8, s.consumeUntilByte(q), " \t\n\r");
    } else {
        link = s.consumeUntilSpaceOrRParen();
    }

    if (link.len == 0) {
        return SvgError.InvalidValue;
    }
    for (ch of link) {
        if (ch == '\'' || ch == '"') {
            return SvgError.InvalidValue;
        }
    }

    s.skipSpaces();
    if (q := quote) {
        try s.consumeByte(q);
        s.skipSpaces();
    }
    try s.consumeByte(')');
    return link;
}

// ============================================================================
// Paint (`paint.rs`)
// ============================================================================

/// Representation of the fallback part of the `<paint>` type.
pub enum PaintFallback {
    /// The `none` value.
    None,
    /// The `currentColor` value.
    CurrentColor,
    /// A `<color>` fallback value.
    Color: Color,
}

/// Payload for `Paint.FuncIRI`.
pub struct PaintFuncIri {
    link: []const u8;
    fallback: PaintFallback?;
}

/// Representation of the `<paint>` type.
pub enum Paint {
    /// The `none` value.
    None,
    /// The `inherit` value.
    Inherit,
    /// The `currentColor` value.
    CurrentColor,
    /// `<color>` value.
    Color: Color,
    /// `<FuncIRI>` value with an optional fallback.
    FuncIRI: PaintFuncIri,
    /// The `context-fill` value.
    ContextFill,
    /// The `context-stroke` value.
    ContextStroke,

    /// Parses a `Paint` from `text`.
    static fn fromStr(text: []const u8): Paint! {
        const trimmed = std.mem.trim(u8, text, " \t\n\r");
        if (std.mem.eql(u8, trimmed, "none")) { return .None; }
        if (std.mem.eql(u8, trimmed, "inherit")) { return .Inherit; }
        if (std.mem.eql(u8, trimmed, "currentColor")) { return .CurrentColor; }
        if (std.mem.eql(u8, trimmed, "context-fill")) { return .ContextFill; }
        if (std.mem.eql(u8, trimmed, "context-stroke")) { return .ContextStroke; }

        let s = Stream.from(trimmed);
        if (std.mem.startsWith(u8, s.sliceTail(), "url(")) {
            const link = parseFuncIri(*s) catch return SvgError.InvalidValue;
            s.skipSpaces();
            if (!s.atEnd()) {
                const fb = s.sliceTail();
                if (std.mem.eql(u8, fb, "none")) {
                    return .FuncIRI(PaintFuncIri { link: link, fallback: .None });
                } else if (std.mem.eql(u8, fb, "currentColor")) {
                    return .FuncIRI(PaintFuncIri { link: link, fallback: .CurrentColor });
                } else {
                    const color = try Color.fromStr(fb);
                    return .FuncIRI(PaintFuncIri { link: link, fallback: .Color(color) });
                }
            }
            return .FuncIRI(PaintFuncIri { link: link, fallback: null });
        }

        const c = Color.fromStr(trimmed) catch return SvgError.InvalidValue;
        return .Color(c);
    }
}

// ============================================================================
// PaintOrder (`paint_order.rs`)
// ============================================================================

/// `paint-order` property variants.
pub enum PaintOrderKind {
    Fill,
    Stroke,
    Markers,
}

/// Representation of the `paint-order` property (guaranteed no duplicates).
pub struct PaintOrder {
    order: [3]PaintOrderKind;

    /// Returns the default paint order `[Fill, Stroke, Markers]`.
    pub static fn default(): PaintOrder {
        return PaintOrder {
            order: [.Fill, .Stroke, .Markers],
        };
    }

    /// Creates a `PaintOrder` from an explicit 3-element order array.
    pub static fn from(order: [3]PaintOrderKind): PaintOrder {
        return PaintOrder { order: order };
    }

    /// Parses `PaintOrder` from `text`. Never fails; falls back to `default()` on invalid input.
    pub static fn fromStr(text: []const u8): PaintOrder {
        let order: [3]PaintOrderKind = [.Fill, .Stroke, .Markers];
        let s = Stream.from(text);
        let count: usize = 0;

        while (!s.atEnd() && count < 3) {
            s.skipSpaces();
            const name = s.consumeAsciiIdent();
            s.skipSpaces();

            let kind: PaintOrderKind = .Fill;
            if (std.mem.eql(u8, name, "normal")) {
                return PaintOrder.default();
            } else if (std.mem.eql(u8, name, "fill")) {
                kind = .Fill;
            } else if (std.mem.eql(u8, name, "stroke")) {
                kind = .Stroke;
            } else if (std.mem.eql(u8, name, "markers")) {
                kind = .Markers;
            } else {
                return PaintOrder.default();
            }

            let found_idx: usize? = null;
            let k: usize = count;
            while (k < 3) {
                if (order[k] == kind) {
                    found_idx = k;
                    break;
                }
                k += 1;
            }
            const idx = found_idx ?? return PaintOrder.default();
            // Rotate right `order[count..=idx]` by 1 so `order[idx]` moves to `order[count]`.
            const picked = order[idx];
            let j = idx;
            while (j > count) {
                order[j] = order[j - 1];
                j -= 1;
            }
            order[count] = picked;
            count += 1;
        }

        s.skipSpaces();
        if (!s.atEnd()) {
            return PaintOrder.default();
        }
        return PaintOrder { order: order };
    }

    /// Compares two `PaintOrder` values for equality.
    pub fn eql(other: PaintOrder): bool {
        return _.order[0] == other.order[0]
            && _.order[1] == other.order[1]
            && _.order[2] == other.order[2];
    }
}

// ============================================================================
// EnableBackground (`enable_background.rs`)
// ============================================================================

/// Region payload for `EnableBackground.NewWithRegion`.
pub struct BackgroundRegion {
    x: f64;
    y: f64;
    width: f64;
    height: f64;
}

/// Representation of the `enable-background` attribute.
pub enum EnableBackground {
    Accumulate,
    New,
    NewWithRegion: BackgroundRegion,

    /// Parses an `enable-background` attribute value from `text`.
    static fn fromStr(text: []const u8): EnableBackground! {
        let s = Stream.from(text);
        s.skipSpaces();
        if (std.mem.startsWith(u8, s.sliceTail(), "accumulate")) {
            s.advance(10);
            s.skipSpaces();
            if (!s.atEnd()) {
                return SvgError.UnexpectedData;
            }
            return .Accumulate;
        } else if (std.mem.startsWith(u8, s.sliceTail(), "new")) {
            s.advance(3);
            s.skipSpaces();
            if (s.atEnd()) {
                return .New;
            }
            const x = try s.parseListNumber();
            const y = try s.parseListNumber();
            const width = try s.parseListNumber();
            const height = try s.parseListNumber();

            s.skipSpaces();
            if (!s.atEnd()) {
                return SvgError.UnexpectedData;
            }
            if (!(width > 0.0 && height > 0.0)) {
                return SvgError.InvalidValue;
            }
            return .NewWithRegion(BackgroundRegion {
                x: x,
                y: y,
                width: width,
                height: height,
            });
        }
        return SvgError.InvalidValue;
    }
}
