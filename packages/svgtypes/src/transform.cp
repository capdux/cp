// Copyright 2021-2023 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/transform.rs` + `src/transform_origin.rs`).

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream } from "./stream.cp";
import { Length, LengthUnit, parseLength, DirectionalPosition, parseDirectionalPosition } from "./geometry.cp";

// ============================================================================
// Transform (`transform.rs`)
// ============================================================================

/// Representation of the `<transform>` 2D affine matrix `[a c e; b d f; 0 0 1]`.
pub struct Transform {
    a: f64;
    b: f64;
    c: f64;
    d: f64;
    e: f64;
    f: f64;

    /// Constructs a new `Transform`.
    pub static fn new(a: f64, b: f64, c: f64, d: f64, e: f64, f: f64): Transform {
        return Transform { a: a, b: b, c: c, d: d, e: e, f: f };
    }

    /// Returns the identity transform `(1, 0, 0, 1, 0, 0)`.
    pub static fn default(): Transform {
        return Transform.new(1.0, 0.0, 0.0, 1.0, 0.0, 0.0);
    }

    /// Multiplies `self * rhs`.
    pub fn multiply(rhs: Transform): Transform {
        return Transform {
            a: _.a * rhs.a + _.c * rhs.b,
            b: _.b * rhs.a + _.d * rhs.b,
            c: _.a * rhs.c + _.c * rhs.d,
            d: _.b * rhs.c + _.d * rhs.d,
            e: _.a * rhs.e + _.c * rhs.f + _.e,
            f: _.b * rhs.e + _.d * rhs.f + _.f,
        };
    }

    /// Parses a `<transform-list>` and multiplies all operations into a single `Transform`.
    pub static fn fromStr(text: []const u8): Transform! {
        let tokens = TransformListParser.from(text);
        let ts = Transform.default();

        while (tok := try tokens.next()) {
            switch (tok) {
                .Matrix m => {
                    ts = ts.multiply(Transform.new(m.a, m.b, m.c, m.d, m.e, m.f));
                },
                .Translate t => {
                    ts = ts.multiply(Transform.new(1.0, 0.0, 0.0, 1.0, t.tx, t.ty));
                },
                .Scale sc => {
                    ts = ts.multiply(Transform.new(sc.sx, 0.0, 0.0, sc.sy, 0.0, 0.0));
                },
                .Rotate r => {
                    const rad = r.angle * (std.math.pi / 180.0);
                    const ca = @cos(rad);
                    const sa = @sin(rad);
                    ts = ts.multiply(Transform.new(ca, sa, -sa, ca, 0.0, 0.0));
                },
                .SkewX sk => {
                    const rad = sk.angle * (std.math.pi / 180.0);
                    ts = ts.multiply(Transform.new(1.0, 0.0, @tan(rad), 1.0, 0.0, 0.0));
                },
                .SkewY sk => {
                    const rad = sk.angle * (std.math.pi / 180.0);
                    ts = ts.multiply(Transform.new(1.0, @tan(rad), 0.0, 1.0, 0.0, 0.0));
                },
            }
        }
        return ts;
    }

    /// Compares two `Transform` values for exact equality.
    pub fn eql(other: Transform): bool {
        return _.a == other.a && _.b == other.b && _.c == other.c
            && _.d == other.d && _.e == other.e && _.f == other.f;
    }
}

/// Payload structs for `TransformListToken`.
pub struct MatrixToken { a: f64; b: f64; c: f64; d: f64; e: f64; f: f64; }
pub struct TranslateToken { tx: f64; ty: f64; }
pub struct ScaleToken { sx: f64; sy: f64; }
pub struct AngleToken { angle: f64; }

/// Transform list token matching `svgtypes::TransformListToken`.
pub enum TransformListToken {
    Matrix: MatrixToken,
    Translate: TranslateToken,
    Scale: ScaleToken,
    Rotate: AngleToken,
    SkewX: AngleToken,
    SkewY: AngleToken,
}

struct RotatePivot {
    cx: f64;
    cy: f64;
}

/// A pull-based `<transform-list>` parser.
/// Automatically splits `rotate(angle cx cy)` into `translate(cx cy)`, `rotate(angle)`, `translate(-cx -cy)`.
pub struct TransformListParser {
    stream: Stream;
    rotate_ts: RotatePivot?;
    last_angle: f64?;

    /// Creates a new `TransformListParser` from `text`.
    pub static fn from(text: []const u8): TransformListParser {
        return TransformListParser {
            stream: Stream.from(text),
            rotate_ts: null,
            last_angle: null,
        };
    }

    /// Returns the next `TransformListToken`, or `null` when finished.
    pub fn next(*_): (TransformListToken?)! {
        if (a := _.last_angle) {
            _.last_angle = null;
            return .Rotate(AngleToken { angle: a });
        }
        if (p := _.rotate_ts) {
            _.rotate_ts = null;
            return .Translate(TranslateToken { tx: -p.cx, ty: -p.cy });
        }

        _.stream.skipSpaces();
        if (_.stream.atEnd()) {
            return null;
        }

        const tok = _.parseNext() catch |e| {
            _.stream.jumpToEnd();
            return e;
        };
        return tok;
    }

    fn parseNext(*_): TransformListToken! {
        const name = _.stream.consumeAsciiIdent();
        _.stream.skipSpaces();
        try _.stream.consumeByte('(');

        let token: TransformListToken = .Translate(TranslateToken { tx: 0.0, ty: 0.0 });
        if (std.mem.eql(u8, name, "matrix")) {
            token = .Matrix(MatrixToken {
                a: try _.stream.parseListNumber(),
                b: try _.stream.parseListNumber(),
                c: try _.stream.parseListNumber(),
                d: try _.stream.parseListNumber(),
                e: try _.stream.parseListNumber(),
                f: try _.stream.parseListNumber(),
            });
        } else if (std.mem.eql(u8, name, "translate")) {
            const x = try _.stream.parseListNumber();
            _.stream.skipSpaces();
            const y = if (_.stream.isCurrByteEq(')')) 0.0 else try _.stream.parseListNumber();
            token = .Translate(TranslateToken { tx: x, ty: y });
        } else if (std.mem.eql(u8, name, "scale")) {
            const x = try _.stream.parseListNumber();
            _.stream.skipSpaces();
            const y = if (_.stream.isCurrByteEq(')')) x else try _.stream.parseListNumber();
            token = .Scale(ScaleToken { sx: x, sy: y });
        } else if (std.mem.eql(u8, name, "rotate")) {
            const a = try _.stream.parseListNumber();
            _.stream.skipSpaces();
            if (!_.stream.isCurrByteEq(')')) {
                const cx = try _.stream.parseListNumber();
                const cy = try _.stream.parseListNumber();
                _.rotate_ts = RotatePivot { cx: cx, cy: cy };
                _.last_angle = a;
                token = .Translate(TranslateToken { tx: cx, ty: cy });
            } else {
                token = .Rotate(AngleToken { angle: a });
            }
        } else if (std.mem.eql(u8, name, "skewX")) {
            token = .SkewX(AngleToken { angle: try _.stream.parseListNumber() });
        } else if (std.mem.eql(u8, name, "skewY")) {
            token = .SkewY(AngleToken { angle: try _.stream.parseListNumber() });
        } else {
            return SvgError.UnexpectedData;
        }

        _.stream.skipSpaces();
        try _.stream.consumeByte(')');
        _.stream.skipSpaces();
        if (_.stream.isCurrByteEq(',')) {
            _.stream.advance(1);
        }
        return token;
    }
}

// ============================================================================
// TransformOrigin (`transform_origin.rs`)
// ============================================================================

enum OriginPosition {
    LengthVal: Length,
    DirPos: DirectionalPosition,

    fn isVertical(): bool {
        switch (_) {
            .LengthVal => return true,
            .DirPos dp => return dp.isVertical(),
        }
    }

    fn isHorizontal(): bool {
        switch (_) {
            .LengthVal => return true,
            .DirPos dp => return dp.isHorizontal(),
        }
    }

    fn isLengthOrCenter(): bool {
        switch (_) {
            .LengthVal => return true,
            .DirPos dp => return dp == .Center,
        }
    }

    fn toLength(): Length {
        switch (_) {
            .LengthVal l => return l,
            .DirPos dp => return dp.toLength(),
        }
    }
}

fn parseOriginPart(s: *Stream): OriginPosition? {
    let copy1 = Stream { text: s.text, cursor: s.cursor };
    if (dp := parseDirectionalPosition(*copy1) catch null) {
        s.cursor = copy1.cursor;
        return .DirPos(dp);
    }
    let copy2 = Stream { text: s.text, cursor: s.cursor };
    if (l := parseLength(*copy2) catch null) {
        s.cursor = copy2.cursor;
        return .LengthVal(l);
    }
    return null;
}

/// List of possible `TransformOrigin` parsing errors.
pub err TransformOriginError {
    /// Not enough parameters were provided.
    MissingParameters,
    /// One of the parameters is invalid.
    InvalidParameters,
    /// z-index cannot be a percentage.
    ZIndexIsPercentage,
}

/// Representation of the `<transform-origin>` CSS property.
pub struct TransformOrigin {
    x_offset: Length;
    y_offset: Length;
    z_offset: Length;

    /// Constructs a new `TransformOrigin`.
    pub static fn new(x_offset: Length, y_offset: Length, z_offset: Length): TransformOrigin {
        return TransformOrigin {
            x_offset: x_offset,
            y_offset: y_offset,
            z_offset: z_offset,
        };
    }

    /// Parses `<transform-origin>` from `text`.
    pub static fn fromStr(text: []const u8): TransformOrigin! {
        let stream = Stream.from(text);
        stream.skipSpaces();
        if (stream.atEnd()) {
            return TransformOriginError.MissingParameters;
        }

        const p1 = parseOriginPart(*stream) ?? return TransformOriginError.InvalidParameters;
        let second_arg: OriginPosition? = null;
        let third_arg: Length? = null;

        if (!stream.atEnd()) {
            stream.skipSpaces();
            stream.parseListSeparator();
            second_arg = parseOriginPart(*stream) ?? return TransformOriginError.InvalidParameters;
        }

        if (!stream.atEnd()) {
            stream.skipSpaces();
            stream.parseListSeparator();
            third_arg = parseLength(*stream) catch return TransformOriginError.InvalidParameters;
        }

        stream.skipSpaces();
        if (!stream.atEnd()) {
            return TransformOriginError.InvalidParameters;
        }

        if (p2 := second_arg) {
            if (z_len := third_arg) {
                if (z_len.unit == .Percent) {
                    return TransformOriginError.ZIndexIsPercentage;
                }
            }
            const z_resolved = third_arg ?? Length.new(0.0, .Px);
            if (p1.isLengthOrCenter() && p2.isLengthOrCenter()) {
                return TransformOrigin.new(p1.toLength(), p2.toLength(), z_resolved);
            }
            if (p1.isHorizontal() && p2.isVertical()) {
                return TransformOrigin.new(p1.toLength(), p2.toLength(), z_resolved);
            }
            if (p1.isVertical() && p2.isHorizontal()) {
                return TransformOrigin.new(p2.toLength(), p1.toLength(), z_resolved);
            }
            return TransformOriginError.InvalidParameters;
        }

        const center_len = DirectionalPosition.Center.toLength();
        if (p1.isHorizontal()) {
            return TransformOrigin.new(p1.toLength(), center_len, Length.new(0.0, .Px));
        }
        return TransformOrigin.new(center_len, p1.toLength(), Length.new(0.0, .Px));
    }

    /// Compares two `TransformOrigin` values for equality.
    pub fn eql(other: TransformOrigin): bool {
        return _.x_offset.eql(other.x_offset)
            && _.y_offset.eql(other.y_offset)
            && _.z_offset.eql(other.z_offset);
    }
}
