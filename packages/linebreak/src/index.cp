// Source: npm/linebreak@2.2.0 (https://github.com/devongovett/linebreaker, MIT) | Upstream LOC: 611 -> CP LOC: 681 (111.5%)
import { decodeCodepoint } from "cap:utf8";
import {
    UNICODE_VERSION,
    BK, CR, LF, NL, SG, WJ, SP, ZW, ZWJ, HY, NS, AI, AL, CJ, HL, RI, SA,
    OP, QU, GL, CL, CP, EX, IS, SY, CM, AK, AP, AS, VF, VI, XX, NU, CB, B2, HH,
    CLASS_MASK, INITIAL_PUNCTUATION, FINAL_PUNCTUATION, EAST_ASIAN,
    UNASSIGNED_EXTENDED_PICTOGRAPHIC, isAlphabetic
} from "./classes.cp";
import {
    BREAK, QUOTE_CONTEXT, HYPHEN_CONTEXT, NUMERIC_CONTEXT, AKSARA_CONTEXT,
    BRACKET_CONTEXT, RI_CONTEXT, EMOJI_CONTEXT, lookupPairDecision
} from "./pair_table.cp";
import { classifyCodePoint } from "./classifier.cp";

pub const VERSION: string = UNICODE_VERSION;

const DOTTED_CIRCLE: u32 = 0x25cc;

fn isQuoteStart(c: u8): bool {
    return c == BK || c == CR || c == LF || c == NL || c == OP || c == QU || c == GL || c == SP || c == ZW;
}

fn isQuoteEnd(c: u8): bool {
    return c == SP || c == GL || c == WJ || c == CL || c == QU || c == CP ||
        c == EX || c == IS || c == SY || c == BK || c == CR || c == LF || c == NL || c == ZW;
}

fn isCombiningException(c: u8): bool {
    return c == BK || c == CR || c == LF || c == NL || c == SP || c == ZW;
}

fn isHyphenStart(c: u8): bool {
    return c == BK || c == CR || c == LF || c == NL || c == SP || c == ZW || c == CB || c == GL;
}

fn isClosingClass(c: u8): bool {
    return c == CL || c == CP || c == EX || c == SY;
}

struct CharContext {
    kind: u8 = 0,
    code_point: u32 = 0,
    east_asian: bool = false,
    initial_punctuation: bool = false,
    final_quote: bool = false,
    unassigned_ext_picto: bool = false,
    numeric: bool = false,
    numeric_close: bool = false,
    regional_indicators: u32 = 0,
    initial_quote: bool = false,
}

fn isAksaraCtx(ctx: CharContext?): bool {
    if (c := ctx) {
        return c.kind == AK || c.kind == AS || c.code_point == DOTTED_CIRCLE;
    }
    return false;
}

fn mapClass(c: u8): u8 {
    return switch (c) {
        AI, SA, SG, XX => AL,
        CJ => NS,
        else => c,
    };
}

fn mapFirst(c: u8): u8 {
    return switch (c) {
        LF, NL => BK,
        CM, ZWJ => AL,
        else => c,
    };
}

pub struct Break {
    position: usize,
    required: bool,
}

pub struct BreakSlice {
    position: usize,
    required: bool,
    substring: string,
}

pub struct LineBreaker {
    text: string,
    pos: usize,
    last_pos: usize,
    slice_start: usize,
    cur_class: u8?,
    next_class: u8,
    lb8a: bool,
    ctx_idx: usize?,
    prev_ctx_idx: usize?,
    left_ctx_idx: usize?,
    before_left_ctx_idx: usize?,
    contexts: [3]CharContext,

    pub static fn init(text: string): LineBreaker {
        return LineBreaker {
            text: text,
            pos: 0,
            last_pos: 0,
            slice_start: 0,
            cur_class: null,
            next_class: AL,
            lb8a: false,
            ctx_idx: null,
            prev_ctx_idx: null,
            left_ctx_idx: null,
            before_left_ctx_idx: null,
            contexts: [CharContext {}, CharContext {}, CharContext {}],
        };
    }

    fn nextCodePoint(*_): u32 {
        const decoded = decodeCodepoint(_.text, _.pos);
        _.pos += if (decoded.len > 0) decoded.len else 1;
        return decoded.codepoint;
    }

    fn nextCharClass(*_): u8 {
        const cp = _.nextCodePoint();
        const val = classifyCodePoint(cp);
        const kind = mapClass((val & CLASS_MASK) as u8);
        const left_idx = _.ctx_idx;
        const before_idx = _.prev_ctx_idx;
        _.left_ctx_idx = left_idx;
        _.before_left_ctx_idx = before_idx;

        if ((kind == CM || kind == ZWJ) && left_idx != null) {
            const left = _.contexts[left_idx.?];
            if (!isCombiningException(left.kind)) return kind;
        }

        let next_idx: usize = 0;
        if ((left_idx != null && left_idx.? == 0) || (before_idx != null && before_idx.? == 0)) {
            next_idx = 1;
            if ((left_idx != null && left_idx.? == 1) || (before_idx != null && before_idx.? == 1)) {
                next_idx = 2;
            }
        }

        const mark = kind == CM || kind == ZWJ;
        const has_left = left_idx != null;
        const left_ctx = if (has_left) _.contexts[left_idx.?] else CharContext {};

        _.contexts[next_idx] = CharContext {
            kind: if (mark) AL else kind,
            code_point: cp,
            east_asian: !mark && (val & EAST_ASIAN) != 0,
            initial_punctuation: (val & INITIAL_PUNCTUATION) != 0,
            final_quote: (val & FINAL_PUNCTUATION) != 0,
            unassigned_ext_picto: (val & UNASSIGNED_EXTENDED_PICTOGRAPHIC) != 0,
            numeric: kind == NU || ((kind == SY || kind == IS) && has_left && left_ctx.numeric),
            numeric_close: (kind == CL || kind == CP) && has_left && left_ctx.numeric,
            regional_indicators: if (kind == RI) (if (has_left) left_ctx.regional_indicators else 0) + 1 else 0,
            initial_quote: if (kind == SP) (has_left && left_ctx.initial_quote)
                else ((val & INITIAL_PUNCTUATION) != 0 && (!has_left || isQuoteStart(left_ctx.kind))),
        };
        _.prev_ctx_idx = left_idx;
        _.ctx_idx = next_idx;
        return kind;
    }

    fn followingValue(offset_in: usize): i32 {
        let pos = _.pos;
        let rem = offset_in;
        while (pos < _.text.len) {
            const decoded = decodeCodepoint(_.text, pos);
            pos += if (decoded.len > 0) decoded.len else 1;
            const val = classifyCodePoint(decoded.codepoint);
            const kind = mapClass((val & CLASS_MASK) as u8);
            if (kind != CM && kind != ZWJ) {
                rem -= 1;
                if (rem == 0) return val as i32;
            }
        }
        return -1;
    }

    fn followingEastAsian(): bool {
        const val = _.followingValue(1);
        return val != -1 && ((val as u16) & EAST_ASIAN) != 0;
    }

    fn followingClass(offset_in: usize): i32 {
        const val = _.followingValue(offset_in);
        if (val == -1) return -1;
        return mapClass(((val as u16) & CLASS_MASK) as u8) as i32;
    }

    fn getContextualBreak(decision: u8): bool {
        const left = _.contexts[_.left_ctx_idx.?];
        const right = _.contexts[_.ctx_idx.?];
        const before: CharContext? = if (bi := _.before_left_ctx_idx) _.contexts[bi] else null;
        const left_t = left.kind;
        const right_t = right.kind;

        if ((decision & QUOTE_CONTEXT) != 0) {
            if (right_t == QU && (!right.initial_punctuation || !left.east_asian || !_.followingEastAsian())) {
                return false;
            }
            if (left_t == QU && (!left.final_quote || !right.east_asian || before == null || !before.?.east_asian)) {
                return false;
            }
        }

        if ((decision & HYPHEN_CONTEXT) != 0) {
            if (isAlphabetic(right_t) && (before == null || isHyphenStart(before.?.kind))) {
                return false;
            }
            if (before != null && before.?.kind == HL && right_t != HL) {
                return false;
            }
        }

        if ((decision & NUMERIC_CONTEXT) != 0) {
            if (right_t == OP) {
                const following = _.followingClass(1);
                if (following == (NU as i32) || (following == (IS as i32) && _.followingClass(2) == (NU as i32))) {
                    return false;
                }
            } else if (left.numeric || left.numeric_close) {
                return false;
            }
        }

        if ((decision & AKSARA_CONTEXT) != 0) {
            if ((left_t == AP && right.code_point == DOTTED_CIRCLE) ||
                (left.code_point == DOTTED_CIRCLE && (right_t == VF || right_t == VI)) ||
                (left_t == VI && isAksaraCtx(before) && (right_t == AK || right.code_point == DOTTED_CIRCLE)) ||
                (isAksaraCtx(left) && isAksaraCtx(right) && _.followingClass(1) == (VF as i32))) {
                return false;
            }
        }

        if ((decision & BRACKET_CONTEXT) != 0) {
            if (if (right_t == OP) !right.east_asian else !left.east_asian) {
                return false;
            }
        }

        if ((decision & RI_CONTEXT) != 0 && (left.regional_indicators % 2) == 1) {
            return false;
        }

        if ((decision & EMOJI_CONTEXT) != 0 && left.unassigned_ext_picto) {
            return false;
        }

        return true;
    }

    fn getRuleBreak(last_class: u8): bool {
        const left = _.contexts[_.left_ctx_idx.?];
        const right = _.contexts[_.ctx_idx.?];
        const cur = _.cur_class.?;

        if (right.kind == ZW) return false; // LB7
        if (cur == ZW) return true;         // LB8
        if (_.lb8a) return false;           // LB8a
        if ((_.next_class == CM || _.next_class == ZWJ) && !isCombiningException(left.kind)) return false; // LB9
        if (left.kind == WJ || right.kind == WJ || left.kind == GL) return false; // LB11/LB12
        if (right.kind == GL && last_class != SP && left.kind != HY && left.kind != HH) return false; // LB12a
        if (isClosingClass(right.kind)) return false; // LB13
        if (cur == OP) return false;        // LB14
        if (left.initial_quote) return false; // LB15a
        if (right.final_quote) {
            const following = _.followingClass(1);
            if (following == -1 || isQuoteEnd(following as u8)) return false; // LB15b
        }
        if (right.kind == IS) {
            return last_class == SP && _.followingClass(1) == (NU as i32); // LB15c/LB15d
        }
        if ((right.kind == NS && (cur == CL || cur == CP)) || (cur == B2 && right.kind == B2)) {
            return false; // LB16/LB17
        }
        if (last_class == SP) return true;  // LB18

        const decision = lookupPairDecision(left.kind, right.kind);
        if (decision > BREAK) return _.getContextualBreak(decision);
        return decision == BREAK;
    }

    fn getSimpleBreak(*_): bool? {
        return switch (_.next_class) {
            SP => false,
            BK, LF, NL => {
                _.cur_class = BK;
                return false;
            },
            CR => {
                _.cur_class = CR;
                return false;
            },
            else => null,
        };
    }

    pub fn nextBreak(*_): Break? {
        if (_.text.len == 0) return null;
        if (_.cur_class == null) {
            const first = _.nextCharClass();
            _.cur_class = mapFirst(first);
            _.next_class = first;
            _.lb8a = first == ZWJ;
        }

        while (_.pos < _.text.len) {
            _.last_pos = _.pos;
            const last_class = _.next_class;
            _.next_class = _.nextCharClass();

            const cur = _.cur_class.?;
            if (cur == BK || (cur == CR && _.next_class != LF)) {
                _.cur_class = mapFirst(mapClass(_.next_class));
                _.lb8a = _.next_class == ZWJ;
                return Break { position: _.last_pos, required: true };
            }

            let should_break = _.getSimpleBreak();
            if (should_break == null) {
                should_break = _.getRuleBreak(last_class);
                _.cur_class = _.contexts[_.ctx_idx.?].kind;
            }
            _.lb8a = _.next_class == ZWJ;

            if (should_break.?) {
                return Break { position: _.last_pos, required: false };
            }
        }

        if (_.last_pos < _.text.len) {
            _.last_pos = _.text.len;
            const cur = _.cur_class.?;
            const req = cur == BK || (cur == CR && _.next_class != LF);
            return Break { position: _.text.len, required: req };
        }
        return null;
    }

    pub fn nextSlice(*_): BreakSlice? {
        if (bk := _.nextBreak()) {
            const sub = _.text[_.slice_start..bk.position];
            _.slice_start = bk.position;
            return BreakSlice { position: bk.position, required: bk.required, substring: sub };
        }
        return null;
    }
}
