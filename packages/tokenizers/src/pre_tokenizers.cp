// PreTokenizedString and complete PreTokenizer suite:
// Whitespace, WhitespaceSplit, BertPreTokenizer, Punctuation, Digits, CharDelimiterSplit,
// Metaspace (U+2581), ByteLevel (GPT-2 256-byte bijection), FixedLength, UnicodeScripts, Sequence
// Ported from crates.io/tokenizers@0.23.2 src/pre_tokenizers/*.rs & src/tokenizer/pre_tokenizer.rs
const std = @import("std");
import {
    TokErr, Offsets, Token, SplitDelimiterBehavior,
    decodeUtf8Char, encodeUtf8Char, isWhitespaceCp, isPunctuationCp, isDigitCp, isAlnumCp,
} from "./types.cp";
import { NormalizedString } from "./normalized_string.cp";
import { Script, fixedScript } from "./unicode_scripts.cp";

// A single piece inside a PreTokenizedString
pub struct SplitPiece {
    pub normalized: NormalizedString;
    pub tokens: std.ArrayListUnmanaged(Token);
    pub is_special: bool = false;

    pub static fn init(ns: NormalizedString): SplitPiece {
        return SplitPiece{
            normalized: ns,
            tokens: std.ArrayListUnmanaged(Token).empty,
            is_special: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.normalized.deinit();
        let i: usize = 0;
        while (i < _.tokens.items.len) {
            _.tokens.items[i].deinit(alloc);
            i += 1;
        }
        _.tokens.deinit(alloc);
    }
}

pub struct PreTokenizedString {
    pub alloc: std.mem.Allocator;
    pub original: []u8;
    pub splits: std.ArrayListUnmanaged(SplitPiece);

    pub static fn init(alloc: std.mem.Allocator, text: string): !PreTokenizedString {
        const orig = alloc.dupe(u8, text)?;
        errdefer alloc.free(orig);
        let ns = NormalizedString.init(alloc, text)?;
        errdefer ns.deinit();
        let splits = std.ArrayListUnmanaged(SplitPiece).empty;
        errdefer splits.deinit(alloc);
        splits.append(alloc, SplitPiece.init(ns))?;
        return PreTokenizedString{
            alloc: alloc,
            original: orig,
            splits: splits,
        };
    }

    pub static fn fromNormalized(alloc: std.mem.Allocator, ns: NormalizedString): !PreTokenizedString {
        const orig = alloc.dupe(u8, ns.getOriginal())?;
        errdefer alloc.free(orig);
        let splits = std.ArrayListUnmanaged(SplitPiece).empty;
        errdefer splits.deinit(alloc);
        splits.append(alloc, SplitPiece.init(ns))?;
        return PreTokenizedString{
            alloc: alloc,
            original: orig,
            splits: splits,
        };
    }

    pub fn deinit(*_) {
        if (_.original.len > 0) {
            _.alloc.free(_.original);
        }
        let i: usize = 0;
        while (i < _.splits.items.len) {
            _.splits.items[i].deinit(_.alloc);
            i += 1;
        }
        _.splits.deinit(_.alloc);
    }

    pub fn splitCount(): usize {
        return _.splits.items.len;
    }

    pub fn getSplitText(idx: usize): string {
        return _.splits.items[idx].normalized.get();
    }

    pub fn getSplitOffsets(idx: usize): Offsets {
        return _.splits.items[idx].normalized.originalOffsets();
    }
}

// GPT-2 ByteLevel bijection: maps every raw byte 0..255 to a printable Unicode codepoint
pub fn byteToUnicodeCp(b: u8): u32 {
    if ((b >= '!' && b <= '~') || (b >= 0xA1 && b <= 0xAC) || (b >= 0xAE && b <= 0xFF)) {
        return b as u32;
    }
    // Count how many non-printable bytes precede b
    let n: u32 = 0;
    let cur: u16 = 0;
    while (cur < (b as u16)) {
        const c = cur as u8;
        if (!((c >= '!' && c <= '~') || (c >= 0xA1 && c <= 0xAC) || (c >= 0xAE && c <= 0xFF))) {
            n += 1;
        }
        cur += 1;
    }
    return 256 + n;
}

// Inverse GPT-2 ByteLevel bijection: maps Unicode codepoint back to original byte
pub fn unicodeCpToByte(cp: u32): u8? {
    if ((cp >= '!' && cp <= '~') || (cp >= 0xA1 && cp <= 0xAC) || (cp >= 0xAE && cp <= 0xFF)) {
        return cp as u8;
    }
    if (cp >= 256 && cp < 324) {
        const target_idx = cp - 256;
        let n: u32 = 0;
        let cur: u16 = 0;
        while (cur < 256) {
            const c = cur as u8;
            if (!((c >= '!' && c <= '~') || (c >= 0xA1 && c <= 0xAC) || (c >= 0xAE && c <= 0xFF))) {
                if (n == target_idx) {
                    return c;
                }
                n += 1;
            }
            cur += 1;
        }
    }
    return null;
}

// Encode raw bytes using GPT-2 ByteLevel alphabet into UTF-8 string
pub fn byteLevelEncode(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        const cp = byteToUnicodeCp(raw[i]);
        let buf: [4]u8 = [0; 4];
        const n = encodeUtf8Char(cp, &buf);
        out.appendSlice(alloc, buf[0..n])?;
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

// Decode GPT-2 ByteLevel UTF-8 string back to original raw bytes
pub fn byteLevelDecode(alloc: std.mem.Allocator, text: string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        const dc = decodeUtf8Char(text[i..]);
        if (dc.byte_len == 0) { break; }
        if (b := unicodeCpToByte(dc.cp)) {
            out.append(alloc, b)?;
        } else {
            out.appendSlice(alloc, text[i..(i + dc.byte_len)])?;
        }
        i += dc.byte_len;
    }
    return out.toOwnedSlice(alloc);
}

// WhitespaceSplit: split on whitespace, discarding whitespace characters
pub fn preTokenizeWhitespaceSplit(pts: *PreTokenizedString): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        if (pts.splits.items[s_idx].is_special) {
            const ns_clone = pts.splits.items[s_idx].normalized.clone(pts.alloc)?;
            let sp = SplitPiece.init(ns_clone);
            sp.is_special = true;
            next.append(pts.alloc, sp)?;
            s_idx += 1;
            continue;
        }
        const ns = &pts.splits.items[s_idx].normalized;
        const text = ns.get();
        let i: usize = 0;
        let word_start: usize? = null;
        while (i < text.len) {
            const dc = decodeUtf8Char(text[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            if (isWhitespaceCp(dc.cp)) {
                if (ws := word_start) {
                    const sub = ns.slice(pts.alloc, ws, i)?;
                    next.append(pts.alloc, SplitPiece.init(sub))?;
                    word_start = null;
                }
            } else {
                if (word_start == null) {
                    word_start = i;
                }
            }
            i += step;
        }
        if (ws := word_start) {
            const sub = ns.slice(pts.alloc, ws, text.len)?;
            next.append(pts.alloc, SplitPiece.init(sub))?;
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// Whitespace pre-tokenizer: splits words (\w+) and individual punctuation, removing whitespace
pub fn preTokenizeWhitespace(pts: *PreTokenizedString): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        if (pts.splits.items[s_idx].is_special) {
            const ns_clone = pts.splits.items[s_idx].normalized.clone(pts.alloc)?;
            let sp = SplitPiece.init(ns_clone);
            sp.is_special = true;
            next.append(pts.alloc, sp)?;
            s_idx += 1;
            continue;
        }
        const ns = &pts.splits.items[s_idx].normalized;
        const text = ns.get();
        let i: usize = 0;
        while (i < text.len) {
            const dc = decodeUtf8Char(text[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            if (isWhitespaceCp(dc.cp)) {
                i += step;
                continue;
            }
            if (isAlnumCp(dc.cp) && !isPunctuationCp(dc.cp)) {
                const start = i;
                i += step;
                while (i < text.len) {
                    const dc2 = decodeUtf8Char(text[i..]);
                    const step2 = if (dc2.byte_len == 0) 1 as usize else dc2.byte_len;
                    if (!isAlnumCp(dc2.cp) || isPunctuationCp(dc2.cp) || isWhitespaceCp(dc2.cp)) {
                        break;
                    }
                    i += step2;
                }
                const sub = ns.slice(pts.alloc, start, i)?;
                next.append(pts.alloc, SplitPiece.init(sub))?;
            } else {
                const sub = ns.slice(pts.alloc, i, i + step)?;
                next.append(pts.alloc, SplitPiece.init(sub))?;
                i += step;
            }
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// BertPreTokenizer: splits on whitespace (removed) and isolates all punctuation characters
pub fn preTokenizeBert(pts: *PreTokenizedString): !void {
    preTokenizeWhitespaceSplit(pts)?;
    preTokenizePunctuation(pts)?;
}

// Punctuation pre-tokenizer: isolates punctuation characters
pub fn preTokenizePunctuation(pts: *PreTokenizedString): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        if (pts.splits.items[s_idx].is_special) {
            const ns_clone = pts.splits.items[s_idx].normalized.clone(pts.alloc)?;
            let sp = SplitPiece.init(ns_clone);
            sp.is_special = true;
            next.append(pts.alloc, sp)?;
            s_idx += 1;
            continue;
        }
        const ns = &pts.splits.items[s_idx].normalized;
        const text = ns.get();
        let i: usize = 0;
        let run_start: usize? = null;
        while (i < text.len) {
            const dc = decodeUtf8Char(text[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            if (isPunctuationCp(dc.cp)) {
                if (rs := run_start) {
                    next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, rs, i)?))?;
                    run_start = null;
                }
                next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, i, i + step)?))?;
            } else {
                if (run_start == null) { run_start = i; }
            }
            i += step;
        }
        if (rs := run_start) {
            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, rs, text.len)?))?;
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// Digits pre-tokenizer: splits digits individually or as contiguous groups
pub fn preTokenizeDigits(pts: *PreTokenizedString, individual_digits: bool): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        const ns = &pts.splits.items[s_idx].normalized;
        const text = ns.get();
        let i: usize = 0;
        while (i < text.len) {
            const dc = decodeUtf8Char(text[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            if (isDigitCp(dc.cp)) {
                if (individual_digits) {
                    next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, i, i + step)?))?;
                    i += step;
                } else {
                    const start = i;
                    i += step;
                    while (i < text.len) {
                        const dc2 = decodeUtf8Char(text[i..]);
                        if (!isDigitCp(dc2.cp)) { break; }
                        i += if (dc2.byte_len == 0) 1 as usize else dc2.byte_len;
                    }
                    next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, start, i)?))?;
                }
            } else {
                const start = i;
                i += step;
                while (i < text.len) {
                    const dc2 = decodeUtf8Char(text[i..]);
                    if (isDigitCp(dc2.cp)) { break; }
                    i += if (dc2.byte_len == 0) 1 as usize else dc2.byte_len;
                }
                next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, start, i)?))?;
            }
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// Metaspace pre-tokenizer (SentencePiece): replaces spaces with ▁ (U+2581) and splits with MergedWithNext
pub const METASPACE_UTF8: string = "\xe2\x96\x81";

pub fn preTokenizeMetaspace(pts: *PreTokenizedString, add_prefix_space: bool): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        let ns = pts.splits.items[s_idx].normalized.clone(pts.alloc)?;
        defer ns.deinit();
        ns.replaceLiteral(" ", METASPACE_UTF8)?;
        if (add_prefix_space && !ns.isEmpty() && !std.mem.startsWith(u8, ns.get(), METASPACE_UTF8)) {
            ns.prepend(METASPACE_UTF8)?;
        }
        const text = ns.get();
        let i: usize = 0;
        let start: usize = 0;
        while (i < text.len) {
            if (i > start && i + 3 <= text.len && std.mem.eql(u8, text[i..(i + 3)], METASPACE_UTF8)) {
                next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, start, i)?))?;
                start = i;
                i += 3;
            } else {
                i += 1;
            }
        }
        if (start < text.len) {
            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, start, text.len)?))?;
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// ByteLevel pre-tokenizer (GPT-2 / RoBERTa / Llama-3): optional prefix space, split, then byte-to-unicode map
pub fn preTokenizeByteLevel(pts: *PreTokenizedString, add_prefix_space: bool): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        let ns = pts.splits.items[s_idx].normalized.clone(pts.alloc)?;
        defer ns.deinit();
        if (add_prefix_space && !ns.isEmpty() && ns.get()[0] != ' ') {
            ns.prepend(" ")?;
        }
        const text = ns.get();
        // Split keeping leading space attached to following word (GPT-2 regex behavior)
        let i: usize = 0;
        while (i < text.len) {
            const piece_start = i;
            if (text[i] == ' ') {
                i += 1;
            }
            if (i < text.len) {
                const dc0 = decodeUtf8Char(text[i..]);
                const step0 = if (dc0.byte_len == 0) 1 as usize else dc0.byte_len;
                if (isAlnumCp(dc0.cp) && !isPunctuationCp(dc0.cp) && !isWhitespaceCp(dc0.cp)) {
                    i += step0;
                    while (i < text.len) {
                        const dc = decodeUtf8Char(text[i..]);
                        const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                        if (!isAlnumCp(dc.cp) || isPunctuationCp(dc.cp) || isWhitespaceCp(dc.cp)) {
                            break;
                        }
                        i += step;
                    }
                } else {
                    i += step0;
                }
            }
            const raw_sub = ns.slice(pts.alloc, piece_start, i)?;
            const encoded = byteLevelEncode(pts.alloc, raw_sub.get())?;
            defer pts.alloc.free(encoded);
            let mapped = NormalizedString.init(pts.alloc, encoded)?;
            mapped.original_shift = raw_sub.original_shift;
            let raw_mut = raw_sub;
            raw_mut.deinit();
            next.append(pts.alloc, SplitPiece.init(mapped))?;
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// UnicodeScripts pre-tokenizer: splits whenever adjacent codepoints belong to different Unicode Scripts
pub fn preTokenizeUnicodeScripts(pts: *PreTokenizedString): !void {
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        const ns = &pts.splits.items[s_idx].normalized;
        const text = ns.get();
        let i: usize = 0;
        let run_start: usize = 0;
        let last_script: Script? = null;
        while (i < text.len) {
            const dc = decodeUtf8Char(text[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            const sc = fixedScript(dc.cp);
            if (ls := last_script) {
                if (sc != .Any && ls != .Any && sc != ls) {
                    next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, run_start, i)?))?;
                    run_start = i;
                }
            }
            if (sc != .Any) {
                last_script = sc;
            }
            i += step;
        }
        if (run_start < text.len) {
            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, run_start, text.len)?))?;
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

// FixedLength pre-tokenizer: splits into chunks of `length` codepoints
pub fn preTokenizeFixedLength(pts: *PreTokenizedString, chunk_len: usize): !void {
    if (chunk_len == 0) { return; }
    let next = std.ArrayListUnmanaged(SplitPiece).empty;
    errdefer next.deinit(pts.alloc);
    let s_idx: usize = 0;
    while (s_idx < pts.splits.items.len) {
        const ns = &pts.splits.items[s_idx].normalized;
        const text = ns.get();
        let i: usize = 0;
        while (i < text.len) {
            const start = i;
            let count: usize = 0;
            while (i < text.len && count < chunk_len) {
                const dc = decodeUtf8Char(text[i..]);
                i += if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                count += 1;
            }
            next.append(pts.alloc, SplitPiece.init(ns.slice(pts.alloc, start, i)?))?;
        }
        s_idx += 1;
    }
    let k: usize = 0;
    while (k < pts.splits.items.len) {
        pts.splits.items[k].deinit(pts.alloc);
        k += 1;
    }
    pts.splits.deinit(pts.alloc);
    pts.splits = next;
}

pub enum PreTokenizerKind {
    None,
    Whitespace,
    WhitespaceSplit,
    Bert,
    Punctuation,
    Digits,
    Metaspace,
    ByteLevel,
    UnicodeScripts,
    FixedLength,
}

pub struct PreTokenizer {
    pub kind: PreTokenizerKind = .None;
    pub add_prefix_space: bool = true;
    pub individual_digits: bool = false;
    pub fixed_length: usize = 5;

    pub static fn whitespace(): PreTokenizer { return PreTokenizer{ kind: .Whitespace }; }
    pub static fn whitespaceSplit(): PreTokenizer { return PreTokenizer{ kind: .WhitespaceSplit }; }
    pub static fn bert(): PreTokenizer { return PreTokenizer{ kind: .Bert }; }
    pub static fn punctuation(): PreTokenizer { return PreTokenizer{ kind: .Punctuation }; }
    pub static fn digits(individual: bool): PreTokenizer {
        return PreTokenizer{ kind: .Digits, individual_digits: individual };
    }
    pub static fn metaspace(add_prefix_space: bool): PreTokenizer {
        return PreTokenizer{ kind: .Metaspace, add_prefix_space: add_prefix_space };
    }
    pub static fn byteLevel(add_prefix_space: bool): PreTokenizer {
        return PreTokenizer{ kind: .ByteLevel, add_prefix_space: add_prefix_space };
    }
    pub static fn unicodeScripts(): PreTokenizer { return PreTokenizer{ kind: .UnicodeScripts }; }
    pub static fn fixedLength(len: usize): PreTokenizer {
        return PreTokenizer{ kind: .FixedLength, fixed_length: len };
    }

    pub fn preTokenize(pts: *PreTokenizedString): !void {
        switch (_.kind) {
            .None => {},
            .Whitespace => preTokenizeWhitespace(pts)?,
            .WhitespaceSplit => preTokenizeWhitespaceSplit(pts)?,
            .Bert => preTokenizeBert(pts)?,
            .Punctuation => preTokenizePunctuation(pts)?,
            .Digits => preTokenizeDigits(pts, _.individual_digits)?,
            .Metaspace => preTokenizeMetaspace(pts, _.add_prefix_space)?,
            .ByteLevel => preTokenizeByteLevel(pts, _.add_prefix_space)?,
            .UnicodeScripts => preTokenizeUnicodeScripts(pts)?,
            .FixedLength => preTokenizeFixedLength(pts, _.fixed_length)?,
        }
    }
}
