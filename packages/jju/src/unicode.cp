// jju/src/unicode.cp — ECMAScript 5.1 / Unicode whitespace, line terminator, and identifier classification
import { isAlpha, isDigit } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

pub struct Range {
    lo: u32;
    hi: u32;
}

/// ECMAScript 5.1 section 7.2, table 2 whitespace code points.
pub fn isWhiteSpace(cp: u32): bool {
    if (cp == 0x0020 || (cp >= 0x0009 && cp <= 0x000D)) return true;
    if (cp < 0x80) return false;
    return cp == 0x00A0
        || cp == 0xFEFF
        || cp == 0x1680
        || (cp >= 0x2000 && cp <= 0x200A)
        || cp == 0x2028
        || cp == 0x2029
        || cp == 0x202F
        || cp == 0x205F
        || cp == 0x3000;
}

/// RFC 8259 JSON whitespace: space, tab, LF, CR.
pub fn isWhiteSpaceJSON(cp: u32): bool {
    return cp == 0x0020 || cp == 0x0009 || cp == 0x000A || cp == 0x000D;
}

/// ECMAScript 5.1 section 7.3, table 3 line terminators.
pub fn isLineTerminator(cp: u32): bool {
    return cp == 0x000A || cp == 0x000D || cp == 0x2028 || cp == 0x2029;
}

/// RFC 8259 JSON line terminators: LF, CR.
pub fn isLineTerminatorJSON(cp: u32): bool {
    return cp == 0x000A || cp == 0x000D;
}

const NON_ASCII_ID_START: [48]Range = [
    Range{ lo: 0x00AA, hi: 0x00AA }, Range{ lo: 0x00B5, hi: 0x00B5 },
    Range{ lo: 0x00BA, hi: 0x00BA }, Range{ lo: 0x00C0, hi: 0x00D6 },
    Range{ lo: 0x00D8, hi: 0x00F6 }, Range{ lo: 0x00F8, hi: 0x02C1 },
    Range{ lo: 0x02C6, hi: 0x02D1 }, Range{ lo: 0x02E0, hi: 0x02E4 },
    Range{ lo: 0x0370, hi: 0x0374 }, Range{ lo: 0x037A, hi: 0x037D },
    Range{ lo: 0x0386, hi: 0x038A }, Range{ lo: 0x038C, hi: 0x038C },
    Range{ lo: 0x038E, hi: 0x03A1 }, Range{ lo: 0x03A3, hi: 0x03F5 },
    Range{ lo: 0x03F7, hi: 0x0481 }, Range{ lo: 0x048A, hi: 0x0527 },
    Range{ lo: 0x0531, hi: 0x0556 }, Range{ lo: 0x0561, hi: 0x0587 },
    Range{ lo: 0x05D0, hi: 0x05EA }, Range{ lo: 0x0620, hi: 0x064A },
    Range{ lo: 0x0671, hi: 0x06D3 }, Range{ lo: 0x0904, hi: 0x0939 },
    Range{ lo: 0x0985, hi: 0x09B9 }, Range{ lo: 0x0A05, hi: 0x0A39 },
    Range{ lo: 0x0E01, hi: 0x0E30 }, Range{ lo: 0x10A0, hi: 0x10C5 },
    Range{ lo: 0x10D0, hi: 0x10FA }, Range{ lo: 0x1100, hi: 0x1248 },
    Range{ lo: 0x1D00, hi: 0x1DBF }, Range{ lo: 0x1E00, hi: 0x1F15 },
    Range{ lo: 0x1F18, hi: 0x1F1D }, Range{ lo: 0x1F20, hi: 0x1F45 },
    Range{ lo: 0x1F48, hi: 0x1F4D }, Range{ lo: 0x1F50, hi: 0x1F57 },
    Range{ lo: 0x1F80, hi: 0x1FB4 }, Range{ lo: 0x1FB6, hi: 0x1FBC },
    Range{ lo: 0x2102, hi: 0x213F }, Range{ lo: 0x2160, hi: 0x2188 },
    Range{ lo: 0x3005, hi: 0x3007 }, Range{ lo: 0x3041, hi: 0x3096 },
    Range{ lo: 0x30A1, hi: 0x30FA }, Range{ lo: 0x3105, hi: 0x312D },
    Range{ lo: 0x3131, hi: 0x318E }, Range{ lo: 0x3400, hi: 0x4DB5 },
    Range{ lo: 0x4E00, hi: 0x9FCC }, Range{ lo: 0xAC00, hi: 0xD7A3 },
    Range{ lo: 0xF900, hi: 0xFAD9 }, Range{ lo: 0xFF21, hi: 0xFF5A },
];

const NON_ASCII_ID_PART_EXTRA: [16]Range = [
    Range{ lo: 0x0300, hi: 0x036F }, Range{ lo: 0x0483, hi: 0x0487 },
    Range{ lo: 0x0591, hi: 0x05BD }, Range{ lo: 0x064B, hi: 0x0669 },
    Range{ lo: 0x0900, hi: 0x0903 }, Range{ lo: 0x0966, hi: 0x096F },
    Range{ lo: 0x0E31, hi: 0x0E3A }, Range{ lo: 0x0E50, hi: 0x0E59 },
    Range{ lo: 0x200C, hi: 0x200D }, Range{ lo: 0x203F, hi: 0x2040 },
    Range{ lo: 0x2054, hi: 0x2054 }, Range{ lo: 0x20D0, hi: 0x20DC },
    Range{ lo: 0xFE00, hi: 0xFE0F }, Range{ lo: 0xFE20, hi: 0xFE26 },
    Range{ lo: 0xFE33, hi: 0xFE34 }, Range{ lo: 0xFF10, hi: 0xFF19 },
];

fn inRanges(cp: u32, ranges: []const Range): bool {
    let lo: usize = 0;
    let hi: usize = ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (cp < ranges[mid].lo) {
            hi = mid;
        } else if (cp > ranges[mid].hi) {
            lo = mid + 1;
        } else {
            return true;
        }
    }
    return false;
}

pub fn isIdentifierStart(cp: u32): bool {
    if (cp < 0x80) {
        const b: u8 = @intCast(cp);
        return b == '$' || b == '_' || isAlpha(b);
    }
    return inRanges(cp, &NON_ASCII_ID_START);
}

pub fn isIdentifierPart(cp: u32): bool {
    if (cp < 0x80) {
        const b: u8 = @intCast(cp);
        return b == '$' || b == '_' || isAlpha(b) || isDigit(b);
    }
    return inRanges(cp, &NON_ASCII_ID_START) || inRanges(cp, &NON_ASCII_ID_PART_EXTRA);
}

pub fn decodeAt(input: string, pos: usize): struct { cp: u32, len: usize } {
    if (pos >= input.len) return .{ .cp = 0, .len = 0 };
    if (input[pos] < 0x80) return .{ .cp = u32(input[pos]), .len = 1 };
    const d = decodeCodepoint(input, pos);
    if (d.valid) return .{ .cp = d.codepoint, .len = d.len };
    return .{ .cp = u32(input[pos]), .len = 1 };
}
