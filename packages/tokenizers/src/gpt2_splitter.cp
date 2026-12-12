// GPT-2 / Llama-3 / Cl100k_base deterministic pre-tokenization state machine,
// SplitPreTokenizer (all 5 SplitDelimiterBehavior modes), CharDelimiterSplit, and SequencePreTokenizer
const std = @import("std");
import {
    TokErr, Offsets, SplitDelimiterBehavior, decodeUtf8Char, isWhitespaceCp,
} from "./types.cp";
import { NormalizedString } from "./normalized_string.cp";
import { PreTokenizedString, SplitPiece, PreTokenizer } from "./pre_tokenizers.cp";
import { isUnicodeLetter, isUnicodeNumber } from "./unicode_categories.cp";

// Match English contractions used in GPT-2 / Llama-3: 's, 't, 're, 've, 'm, 'll, 'd (case-insensitive)
pub fn matchContractionLen(s: string): usize {
    if (s.len < 2 || s[0] != '\'') {
        return 0;
    }
    const c1 = toAsciiLower(s[1]);
    if (c1 == 's' || c1 == 't' || c1 == 'm' || c1 == 'd') {
        return 2;
    }
    if (s.len >= 3) {
        const c2 = toAsciiLower(s[2]);
        if ((c1 == 'r' && c2 == 'e') || (c1 == 'v' && c2 == 'e') || (c1 == 'l' && c2 == 'l')) {
            return 3;
        }
    }
    return 0;
}

fn toAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') { return c + 32; }
    return c;
}

// Deterministic GPT-2 / cl100k_base regex pre-tokenizer (zero regex engine dependency):
// Matches: 's|'t|'re|'ve|'m|'ll|'d | ?\p{L}+ | ?\p{N}{1,3} | ?[^\s\p{L}\p{N}]+ | \s+(?!\S) | \s+
pub struct Gpt2RegexSplitter {
    pub max_digit_group: usize = 3; // 3 for cl100k/Llama-3, 0 for unlimited (GPT-2)
    pub case_insensitive_contractions: bool = true;

    pub static fn gpt2(): Gpt2RegexSplitter {
        return Gpt2RegexSplitter{ max_digit_group: 0, case_insensitive_contractions: false };
    }

    pub static fn cl100k(): Gpt2RegexSplitter {
        return Gpt2RegexSplitter{ max_digit_group: 3, case_insensitive_contractions: true };
    }

    pub fn splitText(alloc: std.mem.Allocator, text: string): ![]Offsets {
        let out = std.ArrayListUnmanaged(Offsets).empty;
        errdefer out.deinit(alloc);
        let pos: usize = 0;
        while (pos < text.len) {
            // 1. Contractions
            const clen = matchContractionLen(text[pos..]);
            if (clen > 0) {
                out.append(alloc, Offsets.init(pos, pos + clen))?;
                pos += clen;
                continue;
            }

            // Optional single leading space before letters/numbers/non-space punctuation
            let scan = pos;
            let has_leading_space = false;
            if (text[scan] == ' ' && scan + 1 < text.len) {
                const next_dc = decodeUtf8Char(text[(scan + 1)..]);
                if (!isWhitespaceCp(next_dc.cp)) {
                    has_leading_space = true;
                    scan += 1;
                }
            }

            const dc0 = decodeUtf8Char(text[scan..]);
            const step0 = if (dc0.byte_len == 0) 1 as usize else dc0.byte_len;

            // 2. ?\p{L}+
            if (isUnicodeLetter(dc0.cp)) {
                scan += step0;
                while (scan < text.len) {
                    const dc = decodeUtf8Char(text[scan..]);
                    if (!isUnicodeLetter(dc.cp)) { break; }
                    scan += if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                }
                out.append(alloc, Offsets.init(pos, scan))?;
                pos = scan;
                continue;
            }

            // 3. ?\p{N}+ (optionally capped at max_digit_group)
            if (isUnicodeNumber(dc0.cp)) {
                scan += step0;
                let digits: usize = 1;
                while (scan < text.len) {
                    if (_.max_digit_group > 0 && digits >= _.max_digit_group) { break; }
                    const dc = decodeUtf8Char(text[scan..]);
                    if (!isUnicodeNumber(dc.cp)) { break; }
                    scan += if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                    digits += 1;
                }
                out.append(alloc, Offsets.init(pos, scan))?;
                pos = scan;
                continue;
            }

            // 4. ?[^\s\p{L}\p{N}]+
            if (!isWhitespaceCp(dc0.cp)) {
                scan += step0;
                while (scan < text.len) {
                    const dc = decodeUtf8Char(text[scan..]);
                    if (isWhitespaceCp(dc.cp) || isUnicodeLetter(dc.cp) || isUnicodeNumber(dc.cp)) {
                        break;
                    }
                    scan += if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                }
                out.append(alloc, Offsets.init(pos, scan))?;
                pos = scan;
                continue;
            }

            // 5. Whitespace run: \s+(?!\S) | \s+
            * = has_leading_space;
            let ws_end = pos + step0;
            let last_ws_start = pos;
            while (ws_end < text.len) {
                const dc = decodeUtf8Char(text[ws_end..]);
                if (!isWhitespaceCp(dc.cp)) { break; }
                last_ws_start = ws_end;
                ws_end += if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            }
            if (ws_end < text.len && last_ws_start > pos) {
                // Leave last whitespace char attached to the following token
                out.append(alloc, Offsets.init(pos, last_ws_start))?;
                pos = last_ws_start;
            } else {
                out.append(alloc, Offsets.init(pos, ws_end))?;
                pos = ws_end;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn preTokenize(pts: *PreTokenizedString): !void {
        let next = std.ArrayListUnmanaged(SplitPiece).empty;
        errdefer next.deinit(pts.alloc);
        let si: usize = 0;
        while (si < pts.splits.items.len) {
            if (pts.splits.items[si].is_special) {
                let sp = SplitPiece.init(pts.splits.items[si].normalized.clone(pts.alloc)?);
                sp.is_special = true;
                next.append(pts.alloc, sp)?;
                si += 1;
                continue;
            }
            const ns = &pts.splits.items[si].normalized;
            const spans = _.splitText(pts.alloc, ns.get())?;
            defer pts.alloc.free(spans);
            let k: usize = 0;
            while (k < spans.len) {
                const sub = ns.slice(pts.alloc, spans[k].start, spans[k].end)?;
                next.append(pts.alloc, SplitPiece.init(sub))?;
                k += 1;
            }
            si += 1;
        }
        let k: usize = 0;
        while (k < pts.splits.items.len) {
            pts.splits.items[k].deinit(pts.alloc);
            k += 1;
        }
        pts.splits.deinit(pts.alloc);
        pts.splits = next;
    }
}

// General SplitPreTokenizer supporting all 5 SplitDelimiterBehavior modes + invert
pub struct SplitPreTokenizer {
    pub pattern: string;
    pub behavior: SplitDelimiterBehavior = .Removed;
    pub invert: bool = false;

    pub static fn init(pattern: string, behavior: SplitDelimiterBehavior, invert: bool): SplitPreTokenizer {
        return SplitPreTokenizer{ pattern: pattern, behavior: behavior, invert: invert };
    }

    pub fn preTokenize(pts: *PreTokenizedString): !void {
        if (_.pattern.len == 0) { return; }
        let next = std.ArrayListUnmanaged(SplitPiece).empty;
        errdefer next.deinit(pts.alloc);
        let si: usize = 0;
        while (si < pts.splits.items.len) {
            const ns = &pts.splits.items[si].normalized;
            const text = ns.get();
            let spans = std.ArrayListUnmanaged(Offsets).empty;
            defer spans.deinit(pts.alloc);
            let is_match = std.ArrayListUnmanaged(bool).empty;
            defer is_match.deinit(pts.alloc);

            let pos: usize = 0;
            let plain_start: usize = 0;
            while (pos < text.len) {
                if (pos + _.pattern.len <= text.len && std.mem.eql(u8, text[pos..(pos + _.pattern.len)], _.pattern)) {
                    if (pos > plain_start) {
                        spans.append(pts.alloc, Offsets.init(plain_start, pos))?;
                        is_match.append(pts.alloc, _.invert)?;
                    }
                    spans.append(pts.alloc, Offsets.init(pos, pos + _.pattern.len))?;
                    is_match.append(pts.alloc, !_.invert)?;
                    pos += _.pattern.len;
                    plain_start = pos;
                } else {
                    pos += 1;
                }
            }
            if (plain_start < text.len) {
                spans.append(pts.alloc, Offsets.init(plain_start, text.len))?;
                is_match.append(pts.alloc, _.invert)?;
            }

            // Apply SplitDelimiterBehavior
            let i: usize = 0;
            while (i < spans.items.len) {
                const sp = spans.items[i];
                const matched = is_match.items[i];
                switch (_.behavior) {
                    .Removed => {
                        if (!matched) {
                            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, sp.end)?))?;
                        }
                    },
                    .Isolated => {
                        next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, sp.end)?))?;
                    },
                    .MergedWithPrevious => {
                        if (matched && i > 0 && !is_match.items[i - 1]) {
                            // Already merged when emitting previous
                        } else if (!matched && i + 1 < spans.items.len && is_match.items[i + 1]) {
                            const merged_end = spans.items[i + 1].end;
                            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, merged_end)?))?;
                            i += 1;
                        } else {
                            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, sp.end)?))?;
                        }
                    },
                    .MergedWithNext => {
                        if (matched && i + 1 < spans.items.len && !is_match.items[i + 1]) {
                            const merged_end = spans.items[i + 1].end;
                            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, merged_end)?))?;
                            i += 1;
                        } else {
                            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, sp.end)?))?;
                        }
                    },
                    .Contiguous => {
                        let end = sp.end;
                        while (i + 1 < spans.items.len && is_match.items[i + 1] == matched) {
                            i += 1;
                            end = spans.items[i].end;
                        }
                        next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, sp.start, end)?))?;
                    },
                }
                i += 1;
            }
            si += 1;
        }
        let k: usize = 0;
        while (k < pts.splits.items.len) {
            pts.splits.items[k].deinit(pts.alloc);
            k += 1;
        }
        pts.splits.deinit(pts.alloc);
        pts.splits = next;
    }
}

pub struct CharDelimiterSplit {
    pub delimiter: u8;

    pub static fn init(delimiter: u8): CharDelimiterSplit {
        return CharDelimiterSplit{ delimiter: delimiter };
    }

    pub fn preTokenize(pts: *PreTokenizedString): !void {
        const pat: [1]u8 = [_.delimiter];
        const splitter = SplitPreTokenizer.init(&pat, .Removed, false);
        splitter.preTokenize(pts)?;
    }
}

pub struct SequencePreTokenizer {
    pub alloc: std.mem.Allocator;
    pub steps: std.ArrayListUnmanaged(PreTokenizer);

    pub static fn init(alloc: std.mem.Allocator): SequencePreTokenizer {
        return SequencePreTokenizer{
            alloc: alloc,
            steps: std.ArrayListUnmanaged(PreTokenizer).empty,
        };
    }

    pub fn deinit(*_) {
        _.steps.deinit(_.alloc);
    }

    pub fn add(*_, pt: PreTokenizer): !void {
        _.steps.append(_.alloc, pt)?;
    }

    pub fn preTokenize(pts: *PreTokenizedString): !void {
        let i: usize = 0;
        while (i < _.steps.items.len) {
            _.steps.items[i].preTokenize(pts)?;
            i += 1;
        }
    }
}
