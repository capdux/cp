// Copyright 2021 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/filter_functions.rs`).

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream } from "./stream.cp";
import { Angle, AngleUnit, Length, LengthUnit, parseLength } from "./geometry.cp";
import { Color, tryParseColor } from "./color.cp";

/// Payload for `FilterValue.DropShadow`.
pub struct DropShadowValue {
    /// `currentColor` is resolved as `null`.
    color: Color?;
    /// Cannot have percentage units.
    dx: Length;
    /// Cannot have percentage units.
    dy: Length;
    /// Cannot be negative and/or have percentage units.
    std_dev: Length;
}

/// Representation of the `<filter-function> | <url>` type.
pub enum FilterValue {
    /// Cannot be negative and/or have percentage units.
    Blur: Length,
    /// `drop-shadow(...)` filter function.
    DropShadow: DropShadowValue,
    /// Normalized value. Cannot be negative.
    Brightness: f64,
    /// Normalized value. Cannot be negative.
    Contrast: f64,
    /// Normalized value. Cannot be negative.
    Grayscale: f64,
    /// `hue-rotate(...)` filter function.
    HueRotate: Angle,
    /// Normalized value. Cannot be negative.
    Invert: f64,
    /// Normalized value. Cannot be negative.
    Opacity: f64,
    /// Normalized value. Cannot be negative.
    Sepia: f64,
    /// Normalized value. Cannot be negative.
    Saturate: f64,
    /// `url(#id)` reference. Cannot be empty.
    Url: []const u8,
}

/// List of possible `FilterValueListParser` errors.
pub err FilterValueListParserError {
    /// Lengths with percentage values are not allowed.
    PercentageValue,
    /// Some values cannot be negative.
    NegativeValue,
    /// An invalid angle value (non-zero without unit).
    InvalidAngle,
    /// Drop shadow offset values must be set.
    MissingDropShadowOffset,
    /// Usually indicates an empty url.
    InvalidUrl,
}

/// A pull-based `<filter-value-list>` parser.
/// When value is set to `none`, returns `null` immediately.
pub struct FilterValueListParser {
    stream: Stream;

    /// Creates a new `FilterValueListParser` from `text`.
    pub static fn from(text: []const u8): FilterValueListParser {
        return FilterValueListParser {
            stream: Stream.from(text),
        };
    }

    /// Returns the next `FilterValue`, or `null` when finished.
    pub fn next(*_): (FilterValue?)! {
        _.stream.skipSpaces();
        if (_.stream.atEnd()) {
            return null;
        }
        if (std.mem.startsWith(u8, _.stream.sliceTail(), "none")) {
            _.stream.advance(4);
            _.stream.skipSpaces();
            if (_.stream.atEnd()) {
                return null;
            }
            _.stream.jumpToEnd();
            return SvgError.InvalidValue;
        }
        const val = _.parseNext() catch |e| {
            _.stream.jumpToEnd();
            return e;
        };
        return val;
    }

    fn parseNext(*_): FilterValue! {
        const name = _.stream.consumeAsciiIdent();
        _.stream.skipSpaces();
        try _.stream.consumeByte('(');
        _.stream.skipSpaces();

        let value: FilterValue = .Blur(Length.zero());
        if (std.mem.eql(u8, name, "blur")) {
            if (_.stream.isCurrByteEq(')')) {
                value = .Blur(Length.zero());
            } else {
                value = .Blur(try parseFilterPositiveLength(*_.stream));
            }
        } else if (std.mem.eql(u8, name, "drop-shadow")) {
            value = try parseDropShadowFunc(*_.stream);
        } else if (std.mem.eql(u8, name, "hue-rotate")) {
            if (_.stream.isCurrByteEq(')')) {
                value = .HueRotate(Angle.new(0.0, .Degrees));
            } else {
                value = .HueRotate(try parseFilterAngle(*_.stream));
            }
        } else if (std.mem.eql(u8, name, "brightness")) {
            value = .Brightness(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "contrast")) {
            value = .Contrast(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "grayscale")) {
            value = .Grayscale(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "invert")) {
            value = .Invert(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "opacity")) {
            value = .Opacity(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "saturate")) {
            value = .Saturate(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "sepia")) {
            value = .Sepia(try parseGenericColorFunc(*_.stream));
        } else if (std.mem.eql(u8, name, "url")) {
            try _.stream.consumeByte('#');
            const link = _.stream.consumeUntilSpaceOrRParen();
            if (link.len > 0) {
                value = .Url(link);
            } else {
                return FilterValueListParserError.InvalidUrl;
            }
        } else {
            return SvgError.UnexpectedData;
        }

        _.stream.skipSpaces();
        try _.stream.consumeByte(')');
        _.stream.skipSpaces();
        return value;
    }
}

fn parseDropShadowFunc(s: *Stream): FilterValue! {
    if (s.isCurrByteEq(')')) {
        return FilterValueListParserError.MissingDropShadowOffset;
    }

    let color: Color? = null;
    let is_current_color = false;
    if (c := tryParseColor(s)) {
        color = c;
        s.skipSpaces();
    } else if (std.mem.startsWith(u8, s.sliceTail(), "currentColor")) {
        is_current_color = true;
        s.advance(12);
        s.skipSpaces();
    }

    const dx = try parseFilterLength(s);
    s.skipSpaces();
    const dy = try parseFilterLength(s);
    s.skipSpaces();

    let std_dev = Length.zero();
    let copy = Stream { text: s.text, cursor: s.cursor };
    if (v := parseFilterPositiveLength(*copy) catch null) {
        s.cursor = copy.cursor;
        std_dev = v;
        s.skipSpaces();
    }

    if (color == null && !is_current_color) {
        if (c := tryParseColor(s)) {
            color = c;
            s.skipSpaces();
        } else if (std.mem.startsWith(u8, s.sliceTail(), "currentColor")) {
            s.advance(12);
        }
    }

    return .DropShadow(DropShadowValue {
        color: color,
        dx: dx,
        dy: dy,
        std_dev: std_dev,
    });
}

fn parseGenericColorFunc(s: *Stream): f64! {
    if (s.isCurrByteEq(')')) {
        return 1.0;
    }
    const value = try s.parseNumberOrPercent();
    if (std.math.signbit(value)) {
        return FilterValueListParserError.NegativeValue;
    }
    return value;
}

fn parseFilterLength(s: *Stream): Length! {
    const value = try parseLength(s);
    if (value.unit == .Percent) {
        return FilterValueListParserError.PercentageValue;
    }
    return value;
}

fn parseFilterPositiveLength(s: *Stream): Length! {
    const value = try parseLength(s);
    if (std.math.signbit(value.number)) {
        return FilterValueListParserError.NegativeValue;
    }
    if (value.unit == .Percent) {
        return FilterValueListParserError.PercentageValue;
    }
    return value;
}

fn parseFilterAngle(s: *Stream): Angle! {
    s.skipSpaces();
    const n = try s.parseNumber();
    if (std.mem.startsWith(u8, s.sliceTail(), "deg")) {
        s.advance(3);
        return Angle.new(n, .Degrees);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "grad")) {
        s.advance(4);
        return Angle.new(n, .Gradians);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "rad")) {
        s.advance(3);
        return Angle.new(n, .Radians);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "turn")) {
        s.advance(4);
        return Angle.new(n, .Turns);
    }
    // Only zero value is allowed to be unit-less.
    if (n == 0.0) {
        return Angle.new(n, .Degrees);
    }
    return FilterValueListParserError.InvalidAngle;
}
