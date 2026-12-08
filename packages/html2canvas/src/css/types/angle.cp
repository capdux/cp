// CSS Angle type & parser (port of css/types/angle.ts)
const std = @import("std");
import { CSSValue, CSSValueKind, isDimensionToken, isIdentToken } from "../syntax/parser.cp";
import { TokenType, asciiEqualsIgnoreCase } from "../syntax/tokenizer.cp";

pub const PI: f64 = 3.14159265358979323846;

pub fn deg(value: f64): f64 {
    return (PI * value) / 180.0;
}

pub fn grad(value: f64): f64 {
    return (PI * value) / 200.0;
}

pub fn rad(value: f64): f64 {
    return value;
}

pub fn turn(value: f64): f64 {
    return value * 2.0 * PI;
}

pub fn isAngle(val: CSSValue): bool {
    if (!isDimensionToken(val)) return false;
    const u = val.token.unit;
    return asciiEqualsIgnoreCase(u, "deg") ||
        asciiEqualsIgnoreCase(u, "grad") ||
        asciiEqualsIgnoreCase(u, "rad") ||
        asciiEqualsIgnoreCase(u, "turn");
}

pub fn parseAngle(val: CSSValue): f64 {
    if (isDimensionToken(val)) {
        const u = val.token.unit;
        if (asciiEqualsIgnoreCase(u, "deg")) return deg(val.token.number);
        if (asciiEqualsIgnoreCase(u, "grad")) return grad(val.token.number);
        if (asciiEqualsIgnoreCase(u, "rad")) return rad(val.token.number);
        if (asciiEqualsIgnoreCase(u, "turn")) return turn(val.token.number);
    }
    return 0.0;
}

pub fn parseNamedSide(tokens: []const CSSValue): f64? {
    let side_or_corner: u32 = 0;
    const TOP: u32 = 1;
    const RIGHT: u32 = 2;
    const BOTTOM: u32 = 4;
    const LEFT: u32 = 8;

    for (tok of tokens) {
        if (!isIdentToken(tok)) continue;
        if (asciiEqualsIgnoreCase(tok.token.value, "top")) {
            side_or_corner |= TOP;
        } else if (asciiEqualsIgnoreCase(tok.token.value, "right")) {
            side_or_corner |= RIGHT;
        } else if (asciiEqualsIgnoreCase(tok.token.value, "bottom")) {
            side_or_corner |= BOTTOM;
        } else if (asciiEqualsIgnoreCase(tok.token.value, "left")) {
            side_or_corner |= LEFT;
        }
    }

    if (side_or_corner == TOP) return deg(0.0);
    if (side_or_corner == RIGHT) return deg(90.0);
    if (side_or_corner == BOTTOM) return deg(180.0);
    if (side_or_corner == LEFT) return deg(270.0);
    if (side_or_corner == (TOP | RIGHT)) return deg(45.0);
    if (side_or_corner == (BOTTOM | RIGHT)) return deg(135.0);
    if (side_or_corner == (BOTTOM | LEFT)) return deg(225.0);
    if (side_or_corner == (TOP | LEFT)) return deg(315.0);
    return null;
}

pub fn parseAngleOrNamedSide(tokens: []const CSSValue): f64? {
    if (tokens.len == 0) return null;
    if (tokens.len == 1 && isAngle(tokens[0])) {
        return parseAngle(tokens[0]);
    }
    if (tokens.len >= 2 && isIdentToken(tokens[0]) && asciiEqualsIgnoreCase(tokens[0].token.value, "to")) {
        return parseNamedSide(tokens[1..]);
    }
    return null;
}
