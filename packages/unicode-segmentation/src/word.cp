// Source: crates.io/unicode-segmentation (https://github.com/unicode-rs/unicode-segmentation)
// UAX #29 Word Boundary Segmentation (UWordBounds, UWordBoundIndices, UnicodeWords, UnicodeWordIndices).
// 1:1 port of Rust `unicode-segmentation/src/word.rs` (Unicode 18.0.0 + ASCII fast path).

import {
    decode_utf8_at,
    decode_utf8_rev_at,
    is_ascii_str,
    is_ascii_alphabetic_byte,
    is_ascii_digit_byte,
    is_ascii_alphanumeric_byte,
    has_alphanumeric_str,
    has_ascii_alphanumeric_str,
} from "./tables_grapheme.cp";
import {
    WordCat,
    word_category,
    EmojiCat,
    emoji_category,
} from "./tables_word.cp";
import {
    SizeHint,
    IndexedStr,
} from "./grapheme.cp";

fn word_min_usize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}

// ---------------------------------------------------------------------------
// Internal Word Boundary State Machine Types
// ---------------------------------------------------------------------------

/// Subtypes for `FormatExtend` state in `UWordBoundsState`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum FormatExtendType: u8 {
    AcceptAny = 0,
    AcceptAnyLetter = 1,
    AcceptNone = 2,
    RequireLetter = 3,
    RequireHLetter = 4,
    AcceptQLetter = 5,
    RequireNumeric = 6,
}

/// Regional Indicator parity tracking state for WB15/WB16 (WB13c).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum RegionalState: u8 {
    Half = 0,
    Full = 1,
    Unknown = 2,
}

/// Discriminant for [`UWordBoundsState`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum UWordBoundsStateKind: u8 {
    Start = 0,
    Letter = 1,
    HLetter = 2,
    Numeric = 3,
    Katakana = 4,
    ExtendNumLet = 5,
    Regional = 6,
    FormatExtend = 7,
    Zwj = 8,
    Emoji = 9,
    WSegSpace = 10,
}

/// State machine state for UAX #29 word boundary rules.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
struct UWordBoundsState {
    kind: UWordBoundsStateKind,
    regional: RegionalState,
    format_extend: FormatExtendType,

    static fn start(): UWordBoundsState {
        return UWordBoundsState{ kind: .Start, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn letter(): UWordBoundsState {
        return UWordBoundsState{ kind: .Letter, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn hLetter(): UWordBoundsState {
        return UWordBoundsState{ kind: .HLetter, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn numeric(): UWordBoundsState {
        return UWordBoundsState{ kind: .Numeric, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn katakana(): UWordBoundsState {
        return UWordBoundsState{ kind: .Katakana, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn extendNumLet(): UWordBoundsState {
        return UWordBoundsState{ kind: .ExtendNumLet, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn regionalState(r: RegionalState): UWordBoundsState {
        return UWordBoundsState{ kind: .Regional, regional: r, format_extend: .AcceptNone };
    }

    static fn formatExtend(t: FormatExtendType): UWordBoundsState {
        return UWordBoundsState{ kind: .FormatExtend, regional: .Unknown, format_extend: t };
    }

    static fn zwj(): UWordBoundsState {
        return UWordBoundsState{ kind: .Zwj, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn emoji(): UWordBoundsState {
        return UWordBoundsState{ kind: .Emoji, regional: .Unknown, format_extend: .AcceptNone };
    }

    static fn wSegSpace(): UWordBoundsState {
        return UWordBoundsState{ kind: .WSegSpace, regional: .Unknown, format_extend: .AcceptNone };
    }
}

/// Returns `true` if `ch` has `Extended_Pictographic` property (WB3c).
fn is_emoji(ch: u32): bool {
    return emoji_category(ch).cat == .EC_Extended_Pictographic;
}

// ---------------------------------------------------------------------------
// UWordBounds & UWordBoundIndices
// ---------------------------------------------------------------------------

/// External iterator for a string's
/// [word boundaries](http://www.unicode.org/reports/tr29/#Word_Boundaries).
///
/// This struct is created by the `split_word_bounds` method on the [`UnicodeSegmentation`]
/// trait. See its documentation for more.
@[Copy, Clone, Debug]
pub struct UWordBounds {
    string: string,
    cat: WordCat?,
    catb: WordCat?,

    /// View the underlying data (the part yet to be iterated) as a slice of the original string.
    pub fn as_str(): string {
        return _.string;
    }

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        const slen = _.string.len;
        return SizeHint{ lower: word_min_usize(slen, 1), upper: slen };
    }

    fn get_next_cat(idx: usize): WordCat? {
        const r0 = decode_utf8_at(_.string, idx);
        const nidx = idx + r0.len;
        if (nidx < _.string.len) {
            const r1 = decode_utf8_at(_.string, nidx);
            if (r1.len > 0) {
                return word_category(r1.cp).cat;
            }
        }
        return null;
    }

    fn get_prev_cat(idx: usize): WordCat? {
        if (idx > 0) {
            const r = decode_utf8_rev_at(_.string, idx);
            if (r.len > 0) {
                return word_category(r.cp).cat;
            }
        }
        return null;
    }

    /// Advance the iterator forward and return the next word-boundary segment, or `null`.
    pub fn next(*_): string? {
        if (_.string.len == 0) {
            return null;
        }

        let take_curr = true;
        let take_cat = true;
        let idx: usize = 0;
        let saveidx: usize = 0;
        let state = UWordBoundsState.start();
        let cat: WordCat = .WC_Any;
        let savecat: WordCat = .WC_Any;

        // If extend/format/zwj were skipped. Handles precedence of WB3d over WB4.
        let skipped_format_extend = false;

        let scan_pos: usize = 0;
        while (scan_pos < _.string.len) {
            const curr = scan_pos;
            const r = decode_utf8_at(_.string, scan_pos);
            if (r.len == 0) { break; }
            const ch = r.cp;
            scan_pos += r.len;

            idx = curr;
            // Whether or not the previous category was ZWJ.
            // ZWJs get collapsed, so this handles precedence of WB3c over WB4.
            const prev_zwj = cat == .WC_ZWJ;

            // If there's a category cached, grab it.
            if (cached := _.cat) {
                cat = cached;
                _.cat = null;
            } else {
                cat = word_category(ch).cat;
            }
            take_cat = true;

            // Rule WB4: skip all format, extend, and zwj chars after Start.
            if (state.kind != .Start) {
                if (cat == .WC_Extend || cat == .WC_Format || cat == .WC_ZWJ) {
                    skipped_format_extend = true;
                    continue;
                }
            }

            // Rule WB3c: ZWJ × Extended_Pictographic
            if (prev_zwj && is_emoji(ch)) {
                if (state.kind == .FormatExtend && state.format_extend == .RequireLetter && cat == .WC_ALetter) {
                    state = UWordBoundsState.letter();
                } else if (state.kind == .FormatExtend
                    && (state.format_extend == .RequireLetter
                        || state.format_extend == .RequireHLetter
                        || state.format_extend == .RequireNumeric))
                {
                    break;
                } else if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter();
                } else {
                    state = UWordBoundsState.emoji();
                }
                continue;
            }

            if (state.kind == .Start) {
                if (cat == .WC_CR) {
                    if (nc := _.get_next_cat(idx)) {
                        if (nc == .WC_LF) {
                            idx += 1; // rule WB3
                        }
                    }
                    break; // rule WB3a
                } else if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter();
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter();
                } else if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric();
                } else if (cat == .WC_Katakana) {
                    state = UWordBoundsState.katakana();
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet();
                } else if (cat == .WC_Regional_Indicator) {
                    state = UWordBoundsState.regionalState(.Half);
                } else if (cat == .WC_LF || cat == .WC_Newline) {
                    break; // rule WB3a
                } else if (cat == .WC_ZWJ) {
                    state = UWordBoundsState.zwj();
                } else if (cat == .WC_WSegSpace) {
                    state = UWordBoundsState.wSegSpace();
                } else {
                    if (ncat := _.get_next_cat(idx)) {
                        // rule WB4
                        if (ncat == .WC_Format || ncat == .WC_Extend || ncat == .WC_ZWJ) {
                            state = UWordBoundsState.formatExtend(.AcceptNone);
                            _.cat = ncat;
                            continue;
                        }
                    }
                    break; // rule WB999
                }
            } else if (state.kind == .WSegSpace) {
                if (cat == .WC_WSegSpace && !skipped_format_extend) {
                    state = UWordBoundsState.wSegSpace();
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Zwj) {
                // WB3c already handled above.
                take_curr = false;
                break;
            } else if (state.kind == .Letter || state.kind == .HLetter) {
                if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB5
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB5
                } else if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB9
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13a
                } else if (cat == .WC_Double_Quote && state.kind == .HLetter) {
                    savecat = cat;
                    saveidx = idx;
                    state = UWordBoundsState.formatExtend(.RequireHLetter); // rule WB7b
                } else if (cat == .WC_Single_Quote && state.kind == .HLetter) {
                    state = UWordBoundsState.formatExtend(.AcceptQLetter); // rule WB7a
                } else if (cat == .WC_MidLetter || cat == .WC_MidNumLet || cat == .WC_Single_Quote) {
                    savecat = cat;
                    saveidx = idx;
                    state = UWordBoundsState.formatExtend(.RequireLetter); // rule WB6
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Numeric) {
                if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB8
                } else if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB10
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB10
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13a
                } else if (cat == .WC_MidNum || cat == .WC_MidNumLet || cat == .WC_Single_Quote) {
                    savecat = cat;
                    saveidx = idx;
                    state = UWordBoundsState.formatExtend(.RequireNumeric); // rule WB12
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Katakana) {
                if (cat == .WC_Katakana) {
                    state = UWordBoundsState.katakana(); // rule WB13
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13a
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .ExtendNumLet) {
                if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13a
                } else if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB13b
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB13b
                } else if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB13b
                } else if (cat == .WC_Katakana) {
                    state = UWordBoundsState.katakana(); // rule WB13b
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Regional) {
                if (state.regional == .Full) {
                    take_curr = false;
                    break;
                } else if (state.regional == .Half) {
                    if (cat == .WC_Regional_Indicator) {
                        state = UWordBoundsState.regionalState(.Full); // rule WB13c
                    } else {
                        take_curr = false;
                        break;
                    }
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Emoji) {
                // WB3c already handled above.
                take_curr = false;
                break;
            } else {
                // FormatExtend(t)
                const t = state.format_extend;
                if (t == .RequireNumeric && cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB11
                } else if ((t == .RequireLetter || t == .AcceptQLetter) && cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB7
                } else if ((t == .RequireLetter || t == .AcceptQLetter) && cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB7a
                } else if (t == .RequireHLetter && cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB7b
                } else if (t == .AcceptNone || t == .AcceptQLetter) {
                    take_curr = false; // emit all the Format|Extend characters
                    take_cat = false;
                    break;
                } else {
                    break; // rewind below
                }
            }
        }

        if (state.kind == .FormatExtend) {
            const t = state.format_extend;
            if (t == .RequireLetter || t == .RequireHLetter || t == .RequireNumeric) {
                idx = saveidx;
                cat = savecat;
                take_curr = false;
            }
        }

        if (take_curr) {
            const last_r = decode_utf8_at(_.string, idx);
            idx = idx + last_r.len;
            _.cat = null;
        } else if (take_cat) {
            _.cat = cat;
        } else {
            _.cat = null;
        }

        const retstr = _.string[0..idx];
        _.string = _.string[idx.._.string.len];
        return retstr;
    }

    /// Advance the iterator from the back and return the previous word-boundary segment, or `null`.
    pub fn next_back(*_): string? {
        if (_.string.len == 0) {
            return null;
        }

        let take_curr = true;
        let take_cat = true;
        const tail_r = decode_utf8_rev_at(_.string, _.string.len);
        let idx: usize = _.string.len - tail_r.len;
        let previdx: usize = idx;
        let saveidx: usize = idx;
        let state = UWordBoundsState.start();
        let savestate = UWordBoundsState.start();
        let cat: WordCat = .WC_Any;

        // WB3c reverse tracking for ALetter emojis (e.g. U+24C2).
        let right_is_emoji = false;
        let skipped_format_extend = false;

        let scan_end: usize = _.string.len;
        while (scan_end > 0) {
            const r = decode_utf8_rev_at(_.string, scan_end);
            if (r.len == 0) { break; }
            scan_end -= r.len;
            const curr = scan_end;
            const ch = r.cp;

            previdx = idx;
            idx = curr;

            if (cached := _.catb) {
                cat = cached;
                _.catb = null;
            } else {
                cat = word_category(ch).cat;
            }
            take_cat = true;

            // Reverse-direction WB3c check.
            const prev_emoji = right_is_emoji;
            right_is_emoji = is_emoji(ch);
            if (cat == .WC_ZWJ && state.kind != .Zwj && prev_emoji) {
                state = UWordBoundsState.formatExtend(.AcceptAnyLetter);
                continue;
            }

            if (cat == .WC_Extend || cat == .WC_Format || (cat == .WC_ZWJ && state.kind != .Zwj)) {
                if (state.kind != .FormatExtend && state.kind != .Start) {
                    saveidx = previdx;
                    savestate = state;
                    state = UWordBoundsState.formatExtend(.AcceptNone);
                }
                if (state.kind != .Start) {
                    continue;
                }
            } else if (state.kind == .FormatExtend && state.format_extend == .AcceptNone) {
                state = savestate;
                previdx = saveidx;
                take_cat = false;
                skipped_format_extend = true;
            }

            const is_start_or_accept_any = state.kind == .Start
                || (state.kind == .FormatExtend
                    && (state.format_extend == .AcceptAny || state.format_extend == .AcceptAnyLetter));

            if (is_start_or_accept_any) {
                const is_accept_any_letter = state.kind == .FormatExtend
                    && state.format_extend == .AcceptAnyLetter;
                if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter();
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter();
                } else if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric();
                } else if (cat == .WC_Katakana) {
                    state = UWordBoundsState.katakana();
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet();
                } else if (cat == .WC_Regional_Indicator) {
                    state = UWordBoundsState.regionalState(.Unknown);
                } else if (cat == .WC_Extend || cat == .WC_Format || cat == .WC_ZWJ) {
                    if (is_accept_any_letter) {
                        state = UWordBoundsState.formatExtend(.AcceptAnyLetter);
                    } else {
                        state = UWordBoundsState.formatExtend(.AcceptAny);
                    }
                } else if ((cat == .WC_MidLetter || cat == .WC_MidNumLet || cat == .WC_Single_Quote)
                    && is_accept_any_letter)
                {
                    saveidx = idx;
                    state = UWordBoundsState.formatExtend(.RequireLetter); // rule WB7
                } else if (cat == .WC_Single_Quote) {
                    saveidx = idx;
                    state = UWordBoundsState.formatExtend(.AcceptQLetter); // rule WB7a
                } else if (cat == .WC_WSegSpace) {
                    state = UWordBoundsState.wSegSpace();
                } else if (cat == .WC_CR || cat == .WC_LF || cat == .WC_Newline) {
                    if (state.kind == .Start) {
                        if (cat == .WC_LF) {
                            if (pc := _.get_prev_cat(idx)) {
                                if (pc == .WC_CR) {
                                    idx -= 1; // rule WB3
                                }
                            }
                        }
                    } else {
                        take_curr = false;
                    }
                    break; // rule WB3a
                } else if (is_emoji(ch)) {
                    state = UWordBoundsState.zwj();
                } else {
                    break; // rule WB999
                }
            } else if (state.kind == .Zwj) {
                if (cat == .WC_ZWJ) {
                    state = UWordBoundsState.formatExtend(.AcceptAny); // rule WB3c
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .WSegSpace) {
                if (cat == .WC_WSegSpace && !skipped_format_extend) {
                    state = UWordBoundsState.wSegSpace(); // rule WB3d
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Letter || state.kind == .HLetter) {
                if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB5
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB5
                } else if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB10
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13b
                } else if (cat == .WC_Double_Quote && state.kind == .HLetter) {
                    saveidx = previdx;
                    state = UWordBoundsState.formatExtend(.RequireHLetter); // rule WB7c
                } else if (cat == .WC_MidLetter || cat == .WC_MidNumLet || cat == .WC_Single_Quote) {
                    saveidx = previdx;
                    state = UWordBoundsState.formatExtend(.RequireLetter); // rule WB7
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Numeric) {
                if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB8
                } else if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB9
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB9
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13b
                } else if (cat == .WC_MidNum || cat == .WC_MidNumLet || cat == .WC_Single_Quote) {
                    saveidx = previdx;
                    state = UWordBoundsState.formatExtend(.RequireNumeric); // rule WB11
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Katakana) {
                if (cat == .WC_Katakana) {
                    state = UWordBoundsState.katakana(); // rule WB13
                } else if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13b
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .ExtendNumLet) {
                if (cat == .WC_ExtendNumLet) {
                    state = UWordBoundsState.extendNumLet(); // rule WB13a
                } else if (cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB13a
                } else if (cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB13a
                } else if (cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB13a
                } else if (cat == .WC_Katakana) {
                    state = UWordBoundsState.katakana(); // rule WB13a
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Regional) {
                if (cat == .WC_Regional_Indicator) {
                    let regional_state = state.regional;
                    if (regional_state == .Unknown) {
                        // Count preceding Regional Indicators (skipping ZWJ/Extend/Format).
                        let count: usize = 0;
                        let rpos: usize = previdx;
                        while (rpos > 0) {
                            const rr = decode_utf8_rev_at(_.string, rpos);
                            if (rr.len == 0) { break; }
                            rpos -= rr.len;
                            const rcat = word_category(rr.cp).cat;
                            if (rcat == .WC_ZWJ || rcat == .WC_Extend || rcat == .WC_Format) {
                                continue;
                            }
                            if (rcat == .WC_Regional_Indicator) {
                                count += 1;
                            } else {
                                break;
                            }
                        }
                        if ((count % 2) == 0) {
                            take_curr = false;
                            break;
                        } else {
                            state = UWordBoundsState.regionalState(.Full);
                        }
                    } else if (regional_state == .Full) {
                        take_curr = false;
                        break;
                    } else {
                        state = UWordBoundsState.regionalState(.Full);
                    }
                } else {
                    take_curr = false;
                    break;
                }
            } else if (state.kind == .Emoji) {
                if (is_emoji(ch)) {
                    state = UWordBoundsState.zwj(); // rule WB3c
                } else {
                    take_curr = false;
                    break;
                }
            } else {
                // FormatExtend(t)
                const t = state.format_extend;
                if (t == .RequireNumeric && cat == .WC_Numeric) {
                    state = UWordBoundsState.numeric(); // rule WB12
                } else if (t == .RequireLetter && cat == .WC_ALetter) {
                    state = UWordBoundsState.letter(); // rule WB6
                } else if (t == .RequireLetter && cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB6
                } else if (t == .AcceptQLetter && cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB7a
                } else if (t == .RequireHLetter && cat == .WC_Hebrew_Letter) {
                    state = UWordBoundsState.hLetter(); // rule WB7b
                } else {
                    break; // backtrack below
                }
            }
        }

        if (state.kind == .FormatExtend) {
            const t = state.format_extend;
            if (t == .RequireLetter
                || t == .RequireHLetter
                || t == .RequireNumeric
                || t == .AcceptNone
                || t == .AcceptQLetter)
            {
                previdx = saveidx;
                take_cat = false;
                take_curr = false;
            }
        }

        if (take_curr) {
            _.catb = null;
        } else {
            idx = previdx;
            if (take_cat) {
                _.catb = cat;
            } else {
                _.catb = null;
            }
        }

        const retstr = _.string[idx.._.string.len];
        _.string = _.string[0..idx];
        return retstr;
    }
}

/// External iterator for word boundaries and byte offsets.
///
/// This struct is created by the `split_word_bound_indices` method on the
/// [`UnicodeSegmentation`] trait. See its documentation for more.
@[Copy, Clone, Debug]
pub struct UWordBoundIndices {
    front_offset: usize,
    iter: UWordBounds,

    /// View the underlying data (the part yet to be iterated) as a slice of the original string.
    pub fn as_str(): string {
        return _.iter.as_str();
    }

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        return _.iter.size_hint();
    }

    /// Advance forward and return the next `(byte_offset, slice)`, or `null`.
    pub fn next(*_): IndexedStr? {
        const pos = _.front_offset;
        if (s := _.iter.next()) {
            _.front_offset += s.len;
            return IndexedStr{ offset: pos, slice: s };
        }
        return null;
    }

    /// Advance backward and return the previous `(byte_offset, slice)`, or `null`.
    pub fn next_back(*_): IndexedStr? {
        if (s := _.iter.next_back()) {
            const pos = _.front_offset + _.iter.as_str().len;
            return IndexedStr{ offset: pos, slice: s };
        }
        return null;
    }
}

// ---------------------------------------------------------------------------
// ASCII Fast-Path Word Boundary Iterator
// ---------------------------------------------------------------------------

/// ASCII-fast-path word-boundary iterator for strings that contain only ASCII characters.
/// Implements WB3, WB3d, WB5-WB13b, and WB999 directly on ASCII bytes.
@[Copy, Clone, Debug]
pub struct AsciiWordBoundIter {
    rest: string,
    offset: usize,

    /// Create a new `AsciiWordBoundIter` over an ASCII-only string `s`.
    pub static fn new(s: string): AsciiWordBoundIter {
        return AsciiWordBoundIter{ rest: s, offset: 0 };
    }

    /// Returns `true` if `b` is an ASCII alphanumeric or underscore (`_`).
    pub static fn is_core(b: u8): bool {
        return is_ascii_alphanumeric_byte(b) || b == (0x5F as u8);
    }

    /// Returns `true` if `b` is a valid UAX #29 ASCII word-internal infix between `prev_b` and `next_b`.
    pub static fn is_infix(b: u8, prev_b: u8, next_b: u8): bool {
        // Numeric separators: '.', ',', ';', '\'' between ASCII digits (WB11/WB12).
        if ((b == (0x2E as u8) || b == (0x2C as u8) || b == (0x3B as u8) || b == (0x27 as u8))
            && is_ascii_digit_byte(prev_b) && is_ascii_digit_byte(next_b))
        {
            return true;
        }
        // Alphabetic infixes: '\'', '.', ':' between ASCII letters (WB6/WB7).
        if ((b == (0x27 as u8) || b == (0x2E as u8) || b == (0x3A as u8))
            && is_ascii_alphabetic_byte(prev_b) && is_ascii_alphabetic_byte(next_b))
        {
            return true;
        }
        return false;
    }

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        const slen = _.rest.len;
        return SizeHint{ lower: word_min_usize(slen, 1), upper: slen };
    }

    /// Advance forward and yield `(byte_offset, segment)`, or `null`.
    pub fn next(*_): IndexedStr? {
        if (_.rest.len == 0) {
            return null;
        }
        const len = _.rest.len;

        // 1) Keep horizontal whitespace (SPACE) together (WB3d).
        if (_.rest[0] == (0x20 as u8)) {
            let i: usize = 1;
            while (i < len && _.rest[i] == (0x20 as u8)) {
                i += 1;
            }
            const word = _.rest[0..i];
            const pos = _.offset;
            _.rest = _.rest[i..len];
            _.offset += i;
            return IndexedStr{ offset: pos, slice: word };
        }

        // 2) Core-run (letters/digits/underscore + infix, WB5-WB13b).
        if (AsciiWordBoundIter.is_core(_.rest[0])) {
            let i: usize = 1;
            while (i < len) {
                const b = _.rest[i];
                if (AsciiWordBoundIter.is_core(b)
                    || (i + 1 < len && AsciiWordBoundIter.is_infix(b, _.rest[i - 1], _.rest[i + 1])))
                {
                    i += 1;
                } else {
                    break;
                }
            }
            const word = _.rest[0..i];
            const pos = _.offset;
            _.rest = _.rest[i..len];
            _.offset += i;
            return IndexedStr{ offset: pos, slice: word };
        }

        // 3) Do not break within CRLF (WB3).
        if (_.rest[0] == (0x0D as u8) && len >= 2 && _.rest[1] == (0x0A as u8)) {
            const word = _.rest[0..2];
            const pos = _.offset;
            _.rest = _.rest[2..len];
            _.offset += 2;
            return IndexedStr{ offset: pos, slice: word };
        }

        // 4) Otherwise break everywhere (WB999).
        const word = _.rest[0..1];
        const pos = _.offset;
        _.rest = _.rest[1..len];
        _.offset += 1;
        return IndexedStr{ offset: pos, slice: word };
    }

    /// Advance backward and yield `(byte_offset, segment)`, or `null`.
    pub fn next_back(*_): IndexedStr? {
        if (_.rest.len == 0) {
            return null;
        }
        const len = _.rest.len;

        // 1) Group runs of spaces (WB3d).
        if (_.rest[len - 1] == (0x20 as u8)) {
            let start: usize = len - 1;
            while (start > 0 && _.rest[start - 1] == (0x20 as u8)) {
                start -= 1;
            }
            const word = _.rest[start..len];
            const pos = _.offset + start;
            _.rest = _.rest[0..start];
            return IndexedStr{ offset: pos, slice: word };
        }

        // 2) Trailing core-run (WB5-WB13b).
        if (AsciiWordBoundIter.is_core(_.rest[len - 1])) {
            let start: usize = len - 1;
            while (start > 0) {
                const b = _.rest[start - 1];
                const prev_b = if (start >= 2) _.rest[start - 2] else b;
                const next_b = _.rest[start];
                if (AsciiWordBoundIter.is_core(b) || AsciiWordBoundIter.is_infix(b, prev_b, next_b)) {
                    start -= 1;
                } else {
                    break;
                }
            }
            const word = _.rest[start..len];
            const pos = _.offset + start;
            _.rest = _.rest[0..start];
            return IndexedStr{ offset: pos, slice: word };
        }

        // 3) Non-core: CR+LF as one token (WB3).
        if (len >= 2 && _.rest[len - 2] == (0x0D as u8) && _.rest[len - 1] == (0x0A as u8)) {
            const start = len - 2;
            const word = _.rest[start..len];
            const pos = _.offset + start;
            _.rest = _.rest[0..start];
            return IndexedStr{ offset: pos, slice: word };
        }

        // 4) Fallback: single byte (WB999).
        const start = len - 1;
        const word = _.rest[start..len];
        const pos = _.offset + start;
        _.rest = _.rest[0..start];
        return IndexedStr{ offset: pos, slice: word };
    }
}

// ---------------------------------------------------------------------------
// UnicodeWords & UnicodeWordIndices (Filtered Alphanumeric Words)
// ---------------------------------------------------------------------------

/// An iterator over the substrings of a string which, after splitting the string on
/// [word boundaries](http://www.unicode.org/reports/tr29/#Word_Boundaries),
/// contain any characters with the
/// [Alphabetic](http://unicode.org/reports/tr44/#Alphabetic)
/// property, or with
/// [General_Category=Number](http://unicode.org/reports/tr44/#General_Category_Values).
///
/// This struct is created by the `unicode_words` method on the [`UnicodeSegmentation`] trait.
@[Copy, Clone, Debug]
pub struct UnicodeWords {
    is_ascii: bool,
    ascii_iter: AsciiWordBoundIter,
    unicode_iter: UWordBounds,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        if (_.is_ascii) {
            return SizeHint{ lower: 0, upper: _.ascii_iter.size_hint().upper };
        }
        return SizeHint{ lower: 0, upper: _.unicode_iter.size_hint().upper };
    }

    /// Advance forward and yield the next alphanumeric word slice, or `null`.
    pub fn next(*_): string? {
        if (_.is_ascii) {
            while (item := _.ascii_iter.next()) {
                if (has_ascii_alphanumeric_str(item.slice)) {
                    return item.slice;
                }
            }
            return null;
        }
        while (s := _.unicode_iter.next()) {
            if (has_alphanumeric_str(s)) {
                return s;
            }
        }
        return null;
    }

    /// Advance backward and yield the previous alphanumeric word slice, or `null`.
    pub fn next_back(*_): string? {
        if (_.is_ascii) {
            while (item := _.ascii_iter.next_back()) {
                if (has_ascii_alphanumeric_str(item.slice)) {
                    return item.slice;
                }
            }
            return null;
        }
        while (s := _.unicode_iter.next_back()) {
            if (has_alphanumeric_str(s)) {
                return s;
            }
        }
        return null;
    }
}

/// An iterator over the substrings of a string which, after splitting the string on
/// [word boundaries](http://www.unicode.org/reports/tr29/#Word_Boundaries),
/// contain any alphanumeric characters, along with their byte offsets.
///
/// This struct is created by the `unicode_word_indices` method on the [`UnicodeSegmentation`] trait.
@[Copy, Clone, Debug]
pub struct UnicodeWordIndices {
    is_ascii: bool,
    ascii_iter: AsciiWordBoundIter,
    unicode_iter: UWordBoundIndices,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        if (_.is_ascii) {
            return SizeHint{ lower: 0, upper: _.ascii_iter.size_hint().upper };
        }
        return SizeHint{ lower: 0, upper: _.unicode_iter.size_hint().upper };
    }

    /// Advance forward and yield the next `(byte_offset, word_slice)`, or `null`.
    pub fn next(*_): IndexedStr? {
        if (_.is_ascii) {
            while (item := _.ascii_iter.next()) {
                if (has_ascii_alphanumeric_str(item.slice)) {
                    return item;
                }
            }
            return null;
        }
        while (item := _.unicode_iter.next()) {
            if (has_alphanumeric_str(item.slice)) {
                return item;
            }
        }
        return null;
    }

    /// Advance backward and yield the previous `(byte_offset, word_slice)`, or `null`.
    pub fn next_back(*_): IndexedStr? {
        if (_.is_ascii) {
            while (item := _.ascii_iter.next_back()) {
                if (has_ascii_alphanumeric_str(item.slice)) {
                    return item;
                }
            }
            return null;
        }
        while (item := _.unicode_iter.next_back()) {
            if (has_alphanumeric_str(item.slice)) {
                return item;
            }
        }
        return null;
    }
}

/// Alias for [`UWordBounds`] matching `split_word_bounds`.
pub type SplitWordBounds = UWordBounds;

/// Alias for [`UWordBoundIndices`] matching `split_word_bound_indices`.
pub type SplitWordBoundIndices = UWordBoundIndices;

/// Create a new [`UWordBounds`] iterator over `s`.
pub fn new_word_bounds(s: string): UWordBounds {
    return UWordBounds{
        string: s,
        cat: null,
        catb: null,
    };
}

/// Create a new [`UWordBoundIndices`] iterator over `s`.
pub fn new_word_bound_indices(s: string): UWordBoundIndices {
    return UWordBoundIndices{
        front_offset: 0,
        iter: new_word_bounds(s),
    };
}

/// Create a new [`UnicodeWords`] iterator over `s` (automatically choosing the ASCII fast path).
pub fn new_unicode_words(s: string): UnicodeWords {
    const ascii = is_ascii_str(s);
    return UnicodeWords{
        is_ascii: ascii,
        ascii_iter: AsciiWordBoundIter.new(s),
        unicode_iter: new_word_bounds(s),
    };
}

/// Create a new [`UnicodeWordIndices`] iterator over `s` (automatically choosing the ASCII fast path).
pub fn new_unicode_word_indices(s: string): UnicodeWordIndices {
    const ascii = is_ascii_str(s);
    return UnicodeWordIndices{
        is_ascii: ascii,
        ascii_iter: AsciiWordBoundIter.new(s),
        unicode_iter: new_word_bound_indices(s),
    };
}
