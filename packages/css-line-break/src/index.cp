// Source: npm/css-line-break@2.1.0 (https://github.com/niklasvh/css-line-break, MIT) | Upstream LOC: 640 -> CP LOC: 695 (108.6%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { encodeCodepoint } from "cap:utf8";
import {
    LETTER_NUMBER_MODIFIER,
    BK, CR, LF, CM, NL, SG, WJ, ZW, GL, SP, ZWJ,
    B2, BA, BB, HY, CB,
    CL, CP, EX, IN, NS, OP, QU,
    IS, NU, PO, PR, SY,
    AI, AL, CJ, EB, EM, H2, H3, HL, ID, JL, JV, JT, RI, SA, XX,
    toCodePoints, fromCodePoint, lookupClassWithCategory
} from "./util.cp";

pub {
    LETTER_NUMBER_MODIFIER,
    BK, CR, LF, CM, NL, SG, WJ, ZW, GL, SP, ZWJ,
    B2, BA, BB, HY, CB,
    CL, CP, EX, IN, NS, OP, QU,
    IS, NU, PO, PR, SY,
    AI, AL, CJ, EB, EM, H2, H3, HL, ID, JL, JV, JT, RI, SA, XX,
    toCodePoints, fromCodePoint
};

pub const BREAK_MANDATORY: []const u8 = "!";
pub const BREAK_NOT_ALLOWED: []const u8 = "×";
pub const BREAK_ALLOWED: []const u8 = "÷";

pub enum BreakDecision {
    mandatory,
    not_allowed,
    allowed,

    pub fn symbol(): []const u8 {
        return switch (_) {
            .mandatory => BREAK_MANDATORY,
            .not_allowed => BREAK_NOT_ALLOWED,
            .allowed => BREAK_ALLOWED,
        };
    }
}

pub enum LineBreakStyle {
    strict,
    normal,
    auto,
    loose,
}

pub enum WordBreakStyle {
    normal,
    break_all,
    break_word,
    keep_all,
}

pub struct Options {
    lineBreak: LineBreakStyle = .normal,
    wordBreak: WordBreakStyle = .normal,
}

pub struct CharacterClasses {
    indices: []usize,
    types: []u8,
    categories: []bool,

    pub fn deinit(allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.indices); }
        unsafe { allocator.free(_.types); }
        unsafe { allocator.free(_.categories); }
    }
}

fn isAlphabetic(c: u8): bool {
    return c == AL || c == HL;
}

fn isHardLineBreak(c: u8): bool {
    return c == BK || c == CR || c == LF || c == NL;
}

fn isSpace(c: u8): bool {
    return c == SP || c == ZW;
}

fn isPrefixPostfix(c: u8): bool {
    return c == PR || c == PO;
}

fn isLineBreak(c: u8): bool {
    return isHardLineBreak(c) || isSpace(c);
}

fn isKoreanSyllableBlock(c: u8): bool {
    return c == JL || c == JV || c == JT || c == H2 || c == H3;
}

fn isHyphen(c: u8): bool {
    return c == HY || c == BA;
}

fn isEastAsianOp(cp: u32): bool {
    return cp == 0x2329 || cp == 0xFF08;
}

pub fn codePointsToCharacterClasses(
    allocator: std.mem.Allocator,
    codePoints: []const u32,
    lineBreak: LineBreakStyle
): !CharacterClasses {
    let indices = try unsafe { allocator.alloc(usize, codePoints.len) };
    errdefer { unsafe { allocator.free(indices); } }
    let types = try unsafe { allocator.alloc(u8, codePoints.len) };
    errdefer { unsafe { allocator.free(types); } }
    let categories = try unsafe { allocator.alloc(bool, codePoints.len) };
    errdefer { unsafe { allocator.free(categories); } }

    for (index of 0..codePoints.len) {
        const codePoint = codePoints[index];
        let classType = lookupClassWithCategory(codePoint);
        if (classType > LETTER_NUMBER_MODIFIER) {
            categories[index] = true;
            classType -= LETTER_NUMBER_MODIFIER;
        } else {
            categories[index] = false;
        }

        if (lineBreak == .normal || lineBreak == .auto || lineBreak == .loose) {
            if (codePoint == 0x2010 || codePoint == 0x2013 || codePoint == 0x301C || codePoint == 0x30A0) {
                indices[index] = index;
                types[index] = CB;
                continue;
            }
        }

        if (classType == CM || classType == ZWJ) {
            if (index == 0) {
                indices[index] = index;
                types[index] = AL;
                continue;
            }
            const prev = types[index - 1];
            if (!isLineBreak(prev)) {
                indices[index] = indices[index - 1];
                types[index] = prev;
                continue;
            }
            indices[index] = index;
            types[index] = AL;
            continue;
        }

        indices[index] = index;
        if (classType == CJ) {
            types[index] = if (lineBreak == .strict) NS else ID;
            continue;
        }
        if (classType == SA || classType == AI) {
            types[index] = AL;
            continue;
        }
        if (classType == XX) {
            if ((codePoint >= 0x20000 && codePoint <= 0x2FFFD) || (codePoint >= 0x30000 && codePoint <= 0x3FFFD)) {
                types[index] = ID;
            } else {
                types[index] = AL;
            }
            continue;
        }
        types[index] = classType;
    }

    return CharacterClasses{
        indices: indices,
        types: types,
        categories: categories,
    };
}

fn matchesPair(c: u8, a1: u8, a2: u8): bool {
    return c == a1 || (a2 != 0 && c == a2);
}

fn isAdjacentWithSpaceIgnored(a1: u8, a2: u8, b: u8, currentIndex: usize, classTypes: []const u8): bool {
    const current = classTypes[currentIndex];
    if (matchesPair(current, a1, a2)) {
        let i = currentIndex + 1;
        while (i < classTypes.len) {
            const next = classTypes[i];
            if (next == b) return true;
            if (next != SP) break;
            i += 1;
        }
    }
    if (current == SP) {
        let i = currentIndex;
        while (i > 0) {
            i -= 1;
            const prev = classTypes[i];
            if (matchesPair(prev, a1, a2)) {
                let n = currentIndex + 1;
                while (n < classTypes.len) {
                    const next = classTypes[n];
                    if (next == b) return true;
                    if (next != SP) break;
                    n += 1;
                }
            }
            if (prev != SP) break;
        }
    }
    return false;
}

fn previousNonSpaceClassType(currentIndex: usize, classTypes: []const u8): u8 {
    let i: isize = @intCast(currentIndex);
    while (i >= 0) {
        const t = classTypes[@as(usize, @intCast(i))];
        if (t == SP) {
            i -= 1;
        } else {
            return t;
        }
    }
    return 0;
}

fn evalLineBreakAtIndex(
    codePoints: []const u32,
    classTypes: []const u8,
    indices: []const usize,
    index: usize,
    forbiddenBreaks: ([]const bool)?
): BreakDecision {
    if (index >= codePoints.len) return .mandatory;
    if (indices[index] == 0) return .not_allowed;

    const currentIndex = index - 1;
    if (fb := forbiddenBreaks) {
        if (currentIndex < fb.len && fb[currentIndex]) return .not_allowed;
    }

    const afterIndex = currentIndex + 1;
    const current = classTypes[currentIndex];
    const before: u8 = if (currentIndex > 0) classTypes[currentIndex - 1] else 0;
    const next = classTypes[afterIndex];

    // LB4, LB5
    if (current == CR && next == LF) return .not_allowed;
    if (isHardLineBreak(current)) return .mandatory;
    // LB6
    if (isHardLineBreak(next)) return .not_allowed;
    // LB7
    if (isSpace(next)) return .not_allowed;
    // LB8
    if (previousNonSpaceClassType(currentIndex, classTypes) == ZW) return .allowed;
    // LB8a
    const rawCur = lookupClassWithCategory(codePoints[currentIndex]);
    const rawCurClass = if (rawCur > LETTER_NUMBER_MODIFIER) rawCur - LETTER_NUMBER_MODIFIER else rawCur;
    if (rawCurClass == ZWJ) return .not_allowed;
    const rawNext = lookupClassWithCategory(codePoints[afterIndex]);
    const rawNextClass = if (rawNext > LETTER_NUMBER_MODIFIER) rawNext - LETTER_NUMBER_MODIFIER else rawNext;
    if ((current == EB || current == EM) && rawNextClass == ZWJ) return .not_allowed;
    // LB11
    if (current == WJ || next == WJ) return .not_allowed;
    // LB12
    if (current == GL) return .not_allowed;
    // LB12a
    if (current != SP && current != BA && current != HY && next == GL) return .not_allowed;
    // LB13
    if (next == CL || next == CP || next == EX || next == IS || next == SY) return .not_allowed;
    // LB14
    if (previousNonSpaceClassType(currentIndex, classTypes) == OP) return .not_allowed;
    // LB15
    if (isAdjacentWithSpaceIgnored(QU, 0, OP, currentIndex, classTypes)) return .not_allowed;
    // LB16
    if (isAdjacentWithSpaceIgnored(CL, CP, NS, currentIndex, classTypes)) return .not_allowed;
    // LB17
    if (isAdjacentWithSpaceIgnored(B2, 0, B2, currentIndex, classTypes)) return .not_allowed;
    // LB18
    if (current == SP) return .allowed;
    // LB19
    if (current == QU || next == QU) return .not_allowed;
    // LB20
    if (next == CB || current == CB) return .allowed;
    // LB21
    if (next == BA || next == HY || next == NS || current == BB) return .not_allowed;
    // LB21a
    if (before == HL && isHyphen(current)) return .not_allowed;
    // LB21b
    if (current == SY && next == HL) return .not_allowed;
    // LB22
    if (next == IN) return .not_allowed;
    // LB23
    if ((isAlphabetic(next) && current == NU) || (isAlphabetic(current) && next == NU)) return .not_allowed;
    // LB23a
    if ((current == PR && (next == ID || next == EB || next == EM)) ||
        ((current == ID || current == EB || current == EM) && next == PO)) {
        return .not_allowed;
    }
    // LB24
    if ((isAlphabetic(current) && isPrefixPostfix(next)) ||
        (isPrefixPostfix(current) && isAlphabetic(next))) {
        return .not_allowed;
    }
    // LB25
    const nextNext: u8 = if (afterIndex + 1 < classTypes.len) classTypes[afterIndex + 1] else 0;
    if ((isPrefixPostfix(current) && (next == NU || ((next == OP || next == HY) && nextNext == NU))) ||
        ((current == OP || current == HY) && next == NU) ||
        (current == NU && (next == NU || next == SY || next == IS))) {
        return .not_allowed;
    }
    if (next == NU || next == SY || next == IS || next == CL || next == CP) {
        let prevIndex: isize = @intCast(currentIndex);
        while (prevIndex >= 0) {
            const t = classTypes[@as(usize, @intCast(prevIndex))];
            if (t == NU) return .not_allowed;
            if (t == SY || t == IS) {
                prevIndex -= 1;
            } else {
                break;
            }
        }
    }
    if (next == PR || next == PO) {
        let prevIndex: isize = if (current == CL || current == CP) @as(isize, @intCast(currentIndex)) - 1 else @as(isize, @intCast(currentIndex));
        while (prevIndex >= 0) {
            const t = classTypes[@as(usize, @intCast(prevIndex))];
            if (t == NU) return .not_allowed;
            if (t == SY || t == IS) {
                prevIndex -= 1;
            } else {
                break;
            }
        }
    }
    // LB26
    if ((current == JL && (next == JL || next == JV || next == H2 || next == H3)) ||
        ((current == JV || current == H2) && (next == JV || next == JT)) ||
        ((current == JT || current == H3) && next == JT)) {
        return .not_allowed;
    }
    // LB27
    if ((isKoreanSyllableBlock(current) && (next == IN || next == PO)) ||
        (isKoreanSyllableBlock(next) && current == PR)) {
        return .not_allowed;
    }
    // LB28
    if (isAlphabetic(current) && isAlphabetic(next)) return .not_allowed;
    // LB29
    if (current == IS && isAlphabetic(next)) return .not_allowed;
    // LB30
    if (((isAlphabetic(current) || current == NU) && next == OP && !isEastAsianOp(codePoints[afterIndex])) ||
        ((isAlphabetic(next) || next == NU) && current == CP)) {
        return .not_allowed;
    }
    // LB30a
    if (current == RI && next == RI) {
        let i = indices[currentIndex];
        let count: usize = 1;
        while (i > 0) {
            i -= 1;
            if (classTypes[i] == RI) {
                count += 1;
            } else {
                break;
            }
        }
        if (count % 2 != 0) return .not_allowed;
    }
    // LB30b
    if (current == EB && next == EM) return .not_allowed;

    return .allowed;
}

pub fn lineBreakAtIndex(allocator: std.mem.Allocator, codePoints: []const u32, index: usize): !BreakDecision {
    if (index == 0) return .not_allowed;
    if (index >= codePoints.len) return .mandatory;
    const classes = try codePointsToCharacterClasses(allocator, codePoints, .strict);
    defer classes.deinit(allocator);
    return evalLineBreakAtIndex(codePoints, classes.types, classes.indices, index, null);
}

struct CssClasses {
    indices: []usize,
    types: []u8,
    forbidden: ([]bool)?,

    pub fn deinit(allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.indices); }
        unsafe { allocator.free(_.types); }
        if (fb := _.forbidden) unsafe { allocator.free(fb); }
    }
}

fn cssFormattedClasses(
    allocator: std.mem.Allocator,
    codePoints: []const u32,
    options: Options
): !CssClasses {
    let base = try codePointsToCharacterClasses(allocator, codePoints, options.lineBreak);
    defer { unsafe { allocator.free(base.categories); } }

    if (options.wordBreak == .break_all || options.wordBreak == .break_word) {
        for (i of 0..base.types.len) {
            const t = base.types[i];
            if (t == NU || t == AL || t == SA) {
                base.types[i] = ID;
            }
        }
    }

    let forbidden: ([]bool)? = null;
    if (options.wordBreak == .keep_all) {
        let fb = try unsafe { allocator.alloc(bool, codePoints.len) };
        for (i of 0..codePoints.len) {
            fb[i] = base.categories[i] && codePoints[i] >= 0x4E00 && codePoints[i] <= 0x9FFF;
        }
        forbidden = fb;
    }

    return CssClasses{
        indices: base.indices,
        types: base.types,
        forbidden: forbidden,
    };
}

pub fn inlineBreakOpportunities(allocator: std.mem.Allocator, str: []const u8, options: Options): ![]u8 {
    const codePoints = try toCodePoints(allocator, str);
    defer { unsafe { allocator.free(codePoints); } }
    const css = try cssFormattedClasses(allocator, codePoints, options);
    defer css.deinit(allocator);

    let out = OwnedBytes.init(allocator);
    try out.appendSlice(BREAK_NOT_ALLOWED);

    let buf: [4]u8 = undefined;
    for (i of 0..codePoints.len) {
        const n = encodeCodepoint(codePoints[i], &buf);
        if (n > 0) try out.appendSlice(buf[0..n]);
        const decision = if (i + 1 >= codePoints.len)
            BreakDecision.mandatory
        else
            evalLineBreakAtIndex(codePoints, css.types, css.indices, i + 1, css.forbidden);
        try out.appendSlice(decision.symbol());
    }
    return try out.toOwnedSlice();
}

pub struct Break {
    codePoints: []const u32,
    required: bool,
    start: usize,
    end: usize,

    pub fn slice(allocator: std.mem.Allocator): ![]u8 {
        return try fromCodePoint(allocator, _.codePoints[_.start.._.end]);
    }
}

pub struct LineBreaker {
    allocator: std.mem.Allocator,
    codePoints: []u32,
    css: CssClasses,
    lastEnd: usize = 0,
    nextIndex: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, str: []const u8, options: Options): !LineBreaker {
        const codePoints = try toCodePoints(allocator, str);
        errdefer { unsafe { allocator.free(codePoints); } }
        const css = try cssFormattedClasses(allocator, codePoints, options);
        return LineBreaker{
            allocator: allocator,
            codePoints: codePoints,
            css: css,
            lastEnd: 0,
            nextIndex: 0,
        };
    }

    pub fn deinit() {
        unsafe { _.allocator.free(_.codePoints); }
        _.css.deinit(_.allocator);
    }

    pub fn next(*_): Break? {
        if (_.nextIndex >= _.codePoints.len) return null;
        let decision = BreakDecision.not_allowed;
        while (_.nextIndex < _.codePoints.len) {
            _.nextIndex += 1;
            decision = evalLineBreakAtIndex(_.codePoints, _.css.types, _.css.indices, _.nextIndex, _.css.forbidden);
            if (decision != .not_allowed) break;
        }
        if (decision != .not_allowed || _.nextIndex == _.codePoints.len) {
            const val = Break{
                codePoints: _.codePoints,
                required: decision == .mandatory,
                start: _.lastEnd,
                end: _.nextIndex,
            };
            _.lastEnd = _.nextIndex;
            return val;
        }
        return null;
    }
}
