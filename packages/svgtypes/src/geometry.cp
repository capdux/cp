// Copyright 2018-2023 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2:
// `angle.rs`, `length.rs`, `aspect_ratio.rs`, `viewbox.rs`, `points.rs`, `directional_position.rs`.

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream } from "./stream.cp";

// ============================================================================
// Angle (`angle.rs`)
// ============================================================================

/// List of all SVG angle units.
pub enum AngleUnit {
    Degrees,
    Gradians,
    Radians,
    Turns,
}

/// Representation of the `<angle>` type.
pub struct Angle {
    number: f64;
    unit: AngleUnit;

    /// Constructs a new angle.
    pub static fn new(number: f64, unit: AngleUnit): Angle {
        return Angle { number: number, unit: unit };
    }

    /// Converts angle to degrees.
    pub fn toDegrees(): f64 {
        switch (_.unit) {
            .Degrees => return _.number,
            .Gradians => return _.number * 180.0 / 200.0,
            .Radians => return _.number * (180.0 / std.math.pi),
            .Turns => return _.number * 360.0,
        }
    }

    /// Parses an `<angle>` from `text`.
    pub static fn fromStr(text: []const u8): Angle! {
        let s = Stream.from(text);
        const a = try parseAngle(*s);
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return a;
    }

    /// Compares two `Angle` values for equality.
    pub fn eql(other: Angle): bool {
        return _.number == other.number && _.unit == other.unit;
    }
}

/// Parses an `<angle>` from `s`. Suffix must be lowercase.
pub fn parseAngle(s: *Stream): Angle! {
    s.skipSpaces();
    const n = try s.parseNumber();
    if (s.atEnd()) {
        return Angle.new(n, .Degrees);
    }
    let u: AngleUnit = .Degrees;
    if (std.mem.startsWith(u8, s.sliceTail(), "deg")) {
        s.advance(3);
        u = .Degrees;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "grad")) {
        s.advance(4);
        u = .Gradians;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "rad")) {
        s.advance(3);
        u = .Radians;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "turn")) {
        s.advance(4);
        u = .Turns;
    }
    return Angle.new(n, u);
}

/// Parses an angle from a list of angles.
pub fn parseListAngle(s: *Stream): Angle! {
    if (s.atEnd()) {
        return SvgError.UnexpectedEndOfStream;
    }
    const a = try parseAngle(s);
    s.skipSpaces();
    s.parseListSeparator();
    return a;
}

// ============================================================================
// Length (`length.rs`)
// ============================================================================

/// List of all SVG length units.
pub enum LengthUnit {
    None,
    Em,
    Ex,
    Px,
    In,
    Cm,
    Mm,
    Pt,
    Pc,
    Percent,
}

/// Representation of the `<length>` type.
pub struct Length {
    number: f64;
    unit: LengthUnit;

    /// Constructs a new length.
    pub static fn new(number: f64, unit: LengthUnit): Length {
        return Length { number: number, unit: unit };
    }

    /// Constructs a new length with `LengthUnit.None`.
    pub static fn newNumber(number: f64): Length {
        return Length { number: number, unit: .None };
    }

    /// Constructs a new length with a zero number (`Length.new(0.0, .None)`).
    pub static fn zero(): Length {
        return Length { number: 0.0, unit: .None };
    }

    /// Returns the default length (`Length.zero()`).
    pub static fn default(): Length {
        return Length.zero();
    }

    /// Parses a `<length>` from `text`.
    pub static fn fromStr(text: []const u8): Length! {
        let s = Stream.from(text);
        const l = try parseLength(*s);
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return l;
    }

    /// Compares two `Length` values for equality.
    pub fn eql(other: Length): bool {
        return _.number == other.number && _.unit == other.unit;
    }
}

/// Parses a `<length>` from `s`. Suffix must be lowercase.
pub fn parseLength(s: *Stream): Length! {
    s.skipSpaces();
    const n = try s.parseNumber();
    if (s.atEnd()) {
        return Length.new(n, .None);
    }
    let u: LengthUnit = .None;
    if (std.mem.startsWith(u8, s.sliceTail(), "%")) {
        u = .Percent;
        s.advance(1);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "em")) {
        u = .Em;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "ex")) {
        u = .Ex;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "px")) {
        u = .Px;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "in")) {
        u = .In;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "cm")) {
        u = .Cm;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "mm")) {
        u = .Mm;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "pt")) {
        u = .Pt;
        s.advance(2);
    } else if (std.mem.startsWith(u8, s.sliceTail(), "pc")) {
        u = .Pc;
        s.advance(2);
    }
    return Length.new(n, u);
}

/// Parses a length from a list of lengths.
pub fn parseListLength(s: *Stream): Length! {
    if (s.atEnd()) {
        return SvgError.UnexpectedEndOfStream;
    }
    const l = try parseLength(s);
    s.skipSpaces();
    s.parseListSeparator();
    return l;
}

/// A pull-based `<list-of-length>` parser.
pub struct LengthListParser {
    stream: Stream;

    /// Creates a new `LengthListParser` from `text`.
    pub static fn from(text: []const u8): LengthListParser {
        return LengthListParser {
            stream: Stream.from(text),
        };
    }

    /// Returns the next `Length`, or `null` when exhausted.
    pub fn next(*_): (Length?)! {
        if (_.stream.atEnd()) {
            return null;
        }
        const v = parseListLength(*_.stream) catch |e| {
            _.stream.jumpToEnd();
            return e;
        };
        return v;
    }
}

// ============================================================================
// AspectRatio (`aspect_ratio.rs`)
// ============================================================================

/// Representation of the `align` value of the `preserveAspectRatio` attribute.
pub enum Align {
    None,
    XMinYMin,
    XMidYMin,
    XMaxYMin,
    XMinYMid,
    XMidYMid,
    XMaxYMid,
    XMinYMax,
    XMidYMax,
    XMaxYMax,
}

/// Representation of the `preserveAspectRatio` attribute.
/// SVG 2 removed the `defer` keyword, but we still support it.
pub struct AspectRatio {
    /// `<defer>` value (`true` when `defer` keyword is present).
    defer_flag: bool;
    /// `<align>` value.
    alignment: Align;
    /// `<meetOrSlice>` value (`true` for `slice`, `false` for `meet` or omitted).
    slice: bool;

    /// Returns the default `AspectRatio` (`defer: false, alignment: XMidYMid, slice: false`).
    pub static fn default(): AspectRatio {
        return AspectRatio {
            defer_flag: false,
            alignment: .XMidYMid,
            slice: false,
        };
    }

    /// Parses a `preserveAspectRatio` attribute value.
    pub static fn fromStr(text: []const u8): AspectRatio! {
        let s = Stream.from(text);
        s.skipSpaces();

        const has_defer = std.mem.startsWith(u8, s.sliceTail(), "defer");
        if (has_defer) {
            s.advance(5);
            try s.consumeByte(' ');
            s.skipSpaces();
        }

        const align_str = s.consumeAsciiIdent();
        let alignment: Align = .None;
        if (std.mem.eql(u8, align_str, "none")) {
            alignment = .None;
        } else if (std.mem.eql(u8, align_str, "xMinYMin")) {
            alignment = .XMinYMin;
        } else if (std.mem.eql(u8, align_str, "xMidYMin")) {
            alignment = .XMidYMin;
        } else if (std.mem.eql(u8, align_str, "xMaxYMin")) {
            alignment = .XMaxYMin;
        } else if (std.mem.eql(u8, align_str, "xMinYMid")) {
            alignment = .XMinYMid;
        } else if (std.mem.eql(u8, align_str, "xMidYMid")) {
            alignment = .XMidYMid;
        } else if (std.mem.eql(u8, align_str, "xMaxYMid")) {
            alignment = .XMaxYMid;
        } else if (std.mem.eql(u8, align_str, "xMinYMax")) {
            alignment = .XMinYMax;
        } else if (std.mem.eql(u8, align_str, "xMidYMax")) {
            alignment = .XMidYMax;
        } else if (std.mem.eql(u8, align_str, "xMaxYMax")) {
            alignment = .XMaxYMax;
        } else {
            return SvgError.UnexpectedData;
        }

        s.skipSpaces();
        let is_slice = false;
        if (!s.atEnd()) {
            const v = s.consumeAsciiIdent();
            if (std.mem.eql(u8, v, "meet") || v.len == 0) {
                is_slice = false;
            } else if (std.mem.eql(u8, v, "slice")) {
                is_slice = true;
            } else {
                return SvgError.UnexpectedData;
            }
        }

        return AspectRatio {
            defer_flag: has_defer,
            alignment: alignment,
            slice: is_slice,
        };
    }

    /// Compares two `AspectRatio` values for equality.
    pub fn eql(other: AspectRatio): bool {
        return _.defer_flag == other.defer_flag && _.alignment == other.alignment && _.slice == other.slice;
    }
}

// ============================================================================
// ViewBox (`viewbox.rs`)
// ============================================================================

/// List of possible `ViewBox` parsing errors.
pub err ViewBoxError {
    /// One of the numbers is invalid.
    InvalidNumber,
    /// `ViewBox` has a negative or zero size.
    InvalidSize,
}

/// Representation of the `<viewBox>` type.
pub struct ViewBox {
    x: f64;
    y: f64;
    w: f64;
    h: f64;

    /// Creates a new `ViewBox`.
    pub static fn new(x: f64, y: f64, w: f64, h: f64): ViewBox {
        return ViewBox { x: x, y: y, w: w, h: h };
    }

    /// Parses a `<viewBox>` from `text`.
    pub static fn fromStr(text: []const u8): ViewBox! {
        let s = Stream.from(text);
        const x = s.parseListNumber() catch return ViewBoxError.InvalidNumber;
        const y = s.parseListNumber() catch return ViewBoxError.InvalidNumber;
        const w = s.parseListNumber() catch return ViewBoxError.InvalidNumber;
        const h = s.parseListNumber() catch return ViewBoxError.InvalidNumber;
        if (w <= 0.0 || h <= 0.0) {
            return ViewBoxError.InvalidSize;
        }
        return ViewBox.new(x, y, w, h);
    }

    /// Compares two `ViewBox` values for equality.
    pub fn eql(other: ViewBox): bool {
        return _.x == other.x && _.y == other.y && _.w == other.w && _.h == other.h;
    }
}

// ============================================================================
// PointsParser (`points.rs`)
// ============================================================================

/// A 2D `(x, y)` coordinate pair produced by `PointsParser`.
pub struct Point {
    x: f64;
    y: f64;

    /// Compares two `Point` values for equality.
    pub fn eql(other: Point): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// A pull-based `<list-of-points>` parser for `polygon` and `polyline`.
pub struct PointsParser {
    stream: Stream;

    /// Creates a new `PointsParser` from `text`.
    pub static fn from(text: []const u8): PointsParser {
        return PointsParser {
            stream: Stream.from(text),
        };
    }

    /// Returns the next `(x, y)` point, or `null` at end or on invalid/odd coordinate.
    pub fn next(*_): Point? {
        if (_.stream.atEnd()) {
            return null;
        }
        const x = _.stream.parseListNumber() catch return null;
        const y = _.stream.parseListNumber() catch return null;
        return Point { x: x, y: y };
    }
}

// ============================================================================
// DirectionalPosition (`directional_position.rs`)
// ============================================================================

/// List of all SVG directional positions (`top`, `center`, `bottom`, `right`, `left`).
pub enum DirectionalPosition {
    Top,
    Center,
    Bottom,
    Right,
    Left,

    /// Checks whether the value can be a horizontal position.
    fn isHorizontal(): bool {
        return _ == .Center || _ == .Left || _ == .Right;
    }

    /// Checks whether the value can be a vertical position.
    fn isVertical(): bool {
        return _ == .Center || _ == .Top || _ == .Bottom;
    }

    /// Converts this `DirectionalPosition` into a percentage `Length` (`From<DirectionalPosition> for Length`).
    fn toLength(): Length {
        switch (_) {
            .Left | .Top => return Length.new(0.0, .Percent),
            .Right | .Bottom => return Length.new(100.0, .Percent),
            .Center => return Length.new(50.0, .Percent),
        }
    }

    /// Parses a `DirectionalPosition` from `text`.
    static fn fromStr(text: []const u8): DirectionalPosition! {
        let s = Stream.from(text);
        const dp = try parseDirectionalPosition(*s);
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return dp;
    }
}

/// Parses a directional position (`left`, `center`, `right`, `bottom`, `top`) from `s`.
pub fn parseDirectionalPosition(s: *Stream): DirectionalPosition! {
    s.skipSpaces();
    if (std.mem.startsWith(u8, s.sliceTail(), "left")) {
        s.advance(4);
        return .Left;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "right")) {
        s.advance(5);
        return .Right;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "top")) {
        s.advance(3);
        return .Top;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "bottom")) {
        s.advance(6);
        return .Bottom;
    } else if (std.mem.startsWith(u8, s.sliceTail(), "center")) {
        s.advance(6);
        return .Center;
    }
    return SvgError.InvalidString;
}
