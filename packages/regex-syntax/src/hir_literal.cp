// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Literal extraction and prefilter optimization from HIR expressions.
///
/// Extracts finite sets of prefix or suffix byte literals (`LiteralSeq`) from
/// an `HirArena`, supporting cross-product concatenation, union, deduplication,
/// common prefix/suffix minimization, and empirical byte-frequency ranking via
/// `rank::BYTE_FREQUENCIES`.
/// 1:1 port of upstream `regex_syntax::hir::literal`.

import {
    HIR_NONE,
    HirArena,
    HirClassKind,
    HirKind,
} from "./hir_mod.cp";
import { BYTE_FREQUENCIES } from "./rank.cp";
import { utf8Encode } from "./debug.cp";

/// The kind of literals to extract from an HIR expression.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ExtractKind {
    /// Extracts only prefix literals of a regex.
    Prefix,
    /// Extracts only suffix literals of a regex.
    Suffix,
}

/// Strategy for minimizing a `LiteralSeq` for prefilter speed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Preference {
    /// Prefer prefix matches (left-to-right scanning).
    Prefix,
    /// Prefer suffix matches (right-to-left scanning).
    Suffix,
}

/// A single extracted byte literal, tagged as either `exact` or `inexact`.
///
/// An exact literal represents a complete match of the regex; an inexact literal
/// is only a necessary prefix/suffix that still requires engine verification.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ExtractedLiteral {
    /// Byte storage for this literal (up to 64 bytes).
    pub bytes: [64]u8,
    /// Active byte length (`0..=64`).
    pub len: u8,
    /// `true` if matching this literal guarantees a full regex match.
    pub exact: bool,

    /// Creates an exact `ExtractedLiteral` from a byte slice.
    pub static fn exactFrom(src: []const u8): ExtractedLiteral {
        let buf: [64]u8 = [0; 64];
        let n = if (src.len <= 64) src.len else 64;
        let i: usize = 0;
        while (i < n) {
            buf[i] = src[i];
            i = i + 1;
        }
        return ExtractedLiteral { bytes: buf, len: n as u8, exact: src.len <= 64 };
    }

    /// Creates an inexact `ExtractedLiteral` from a byte slice.
    pub static fn inexactFrom(src: []const u8): ExtractedLiteral {
        let lit = ExtractedLiteral.exactFrom(src);
        lit.exact = false;
        return lit;
    }

    /// Creates an empty exact literal.
    pub static fn emptyExact(): ExtractedLiteral {
        let buf: [64]u8 = [0; 64];
        return ExtractedLiteral { bytes: buf, len: 0, exact: true };
    }

    /// Returns the active byte slice of this literal.
    pub fn asBytes(): []const u8 {
        return _.bytes[0..(_.len as usize)];
    }

    /// Returns `true` if this literal has zero length.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Marks this literal as inexact.
    pub fn makeInexact(*_) {
        _.exact = false;
    }

    /// Appends bytes from `other` onto `self`; marks inexact if truncated at 64 bytes.
    pub fn extend(*_, other: ExtractedLiteral) {
        let i: usize = 0;
        let olen = other.len as usize;
        while (i < olen) {
            if ((_.len as usize) < 64) {
                _.bytes[_.len as usize] = other.bytes[i];
                _.len = _.len + 1;
            } else {
                _.exact = false;
                break;
            }
            i = i + 1;
        }
        if (!other.exact) {
            _.exact = false;
        }
    }

    /// Truncates this literal to at most `max_len` prefix bytes.
    pub fn keepFirstBytes(*_, max_len: usize) {
        if ((_.len as usize) > max_len) {
            _.len = max_len as u8;
            _.exact = false;
        }
    }

    /// Truncates this literal to at most `max_len` suffix bytes.
    pub fn keepLastBytes(*_, max_len: usize) {
        let cur = _.len as usize;
        if (cur > max_len) {
            let shift = cur - max_len;
            let i: usize = 0;
            while (i < max_len) {
                _.bytes[i] = _.bytes[i + shift];
                i = i + 1;
            }
            _.len = max_len as u8;
            _.exact = false;
        }
    }

    /// Reverses the bytes of this literal in place.
    pub fn reverse(*_) {
        let n = _.len as usize;
        let i: usize = 0;
        while (i < n / 2) {
            let tmp = _.bytes[i];
            _.bytes[i] = _.bytes[n - 1 - i];
            _.bytes[n - 1 - i] = tmp;
            i = i + 1;
        }
    }

    /// Returns the empirical byte-frequency rank of the rarest byte in this literal.
    pub fn minByteRank(): u8 {
        if (_.len == 0) { return 255; }
        let best: u8 = 255;
        let i: usize = 0;
        while (i < (_.len as usize)) {
            let r = BYTE_FREQUENCIES[_.bytes[i] as usize];
            if (r < best) { best = r; }
            i = i + 1;
        }
        return best;
    }

    /// Lexicographical comparison with `other` (`-1`, `0`, `1`).
    pub fn cmpBytes(other: ExtractedLiteral): i32 {
        let a_len = _.len as usize;
        let b_len = other.len as usize;
        let min_len = if (a_len < b_len) a_len else b_len;
        let i: usize = 0;
        while (i < min_len) {
            if (_.bytes[i] < other.bytes[i]) { return -1; }
            if (_.bytes[i] > other.bytes[i]) { return 1; }
            i = i + 1;
        }
        if (a_len < b_len) { return -1; }
        if (a_len > b_len) { return 1; }
        return 0;
    }
}

/// A finite (or infinite) sequence of extracted byte literals (`hir::literal::Seq`).
///
/// When `infinite == true`, the sequence represents the universal language `Σ*`
/// (i.e., no useful literals could be extracted).
pub struct LiteralSeq {
    /// Whether this sequence represents an infinite (unconstrained) set.
    pub infinite: bool,
    /// Fixed-capacity literal pool (up to 64 literals).
    pub literals: [64]ExtractedLiteral,
    /// Number of valid literals when `infinite == false`.
    pub len: usize,

    /// Creates an infinite `LiteralSeq` (matching everything).
    pub static fn infiniteSeq(): LiteralSeq {
        let z = ExtractedLiteral.emptyExact();
        return LiteralSeq { infinite: true, literals: [z; 64], len: 0 };
    }

    /// Creates an empty `LiteralSeq` (matching nothing).
    pub static fn empty(): LiteralSeq {
        let z = ExtractedLiteral.emptyExact();
        return LiteralSeq { infinite: false, literals: [z; 64], len: 0 };
    }

    /// Creates a `LiteralSeq` containing a single exact empty string `""`.
    pub static fn singletonEmpty(): LiteralSeq {
        let s = LiteralSeq.empty();
        s.push(ExtractedLiteral.emptyExact());
        return s;
    }

    /// Creates a `LiteralSeq` containing a single exact literal.
    pub static fn singleton(lit: ExtractedLiteral): LiteralSeq {
        let s = LiteralSeq.empty();
        s.push(lit);
        return s;
    }

    /// Returns `true` if this sequence is finite.
    pub fn isFinite(): bool { return !_.infinite; }
    /// Returns `true` if this sequence is finite and empty.
    pub fn isEmpty(): bool { return !_.infinite && _.len == 0; }
    /// Returns `true` if this sequence is finite and all literals are exact.
    pub fn isExact(): bool {
        if (_.infinite) { return false; }
        let i: usize = 0;
        while (i < _.len) {
            if (!_.literals[i].exact) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Returns `true` if this sequence is finite and all literals are inexact.
    pub fn isInexact(): bool {
        if (_.infinite) { return true; }
        let i: usize = 0;
        while (i < _.len) {
            if (_.literals[i].exact) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Returns the minimum literal byte length in this sequence, or `null` if infinite/empty.
    pub fn minLen(): usize? {
        if (_.infinite || _.len == 0) { return null; }
        let best = _.literals[0].len as usize;
        let i: usize = 1;
        while (i < _.len) {
            let l = _.literals[i].len as usize;
            if (l < best) { best = l; }
            i = i + 1;
        }
        return best;
    }

    /// Returns the maximum literal byte length in this sequence, or `null` if infinite/empty.
    pub fn maxLen(): usize? {
        if (_.infinite || _.len == 0) { return null; }
        let best = _.literals[0].len as usize;
        let i: usize = 1;
        while (i < _.len) {
            let l = _.literals[i].len as usize;
            if (l > best) { best = l; }
            i = i + 1;
        }
        return best;
    }

    /// Marks this sequence as infinite.
    pub fn makeInfinite(*_) {
        _.infinite = true;
        _.len = 0;
    }

    /// Marks every literal in this sequence as inexact.
    pub fn makeInexact(*_) {
        let i: usize = 0;
        while (i < _.len) {
            _.literals[i].exact = false;
            i = i + 1;
        }
    }

    /// Appends a literal to this sequence if finite and within capacity.
    pub fn push(*_, lit: ExtractedLiteral) {
        if (_.infinite) { return; }
        if (_.len < 64) {
            _.literals[_.len] = lit;
            _.len = _.len + 1;
        } else {
            _.makeInfinite();
        }
    }

    /// Unions `other` into `self` in place.
    pub fn unionWith(*_, other: LiteralSeq) {
        if (_.infinite) { return; }
        if (other.infinite) {
            _.makeInfinite();
            return;
        }
        if (_.len + other.len > 64) {
            _.makeInfinite();
            return;
        }
        let i: usize = 0;
        while (i < other.len) {
            _.literals[_.len] = other.literals[i];
            _.len = _.len + 1;
            i = i + 1;
        }
        _.dedup();
    }

    /// Cross-product concatenation (`self × other`) in forward order.
    pub fn crossForward(*_, other: LiteralSeq, limit: usize) {
        if (_.infinite || _.isEmpty()) { return; }
        if (other.infinite) {
            _.makeInexact();
            return;
        }
        if (other.isEmpty()) {
            _.len = 0;
            return;
        }
        let cap = if (limit < 64) limit else 64;
        if (_.len * other.len > cap) {
            _.makeInexact();
            return;
        }
        let z = ExtractedLiteral.emptyExact();
        let next_lits: [64]ExtractedLiteral = [z; 64];
        let next_len: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            let a = _.literals[i];
            if (!a.exact) {
                if (next_len < cap) {
                    next_lits[next_len] = a;
                    next_len = next_len + 1;
                }
            } else {
                let j: usize = 0;
                while (j < other.len && next_len < cap) {
                    let combined = a;
                    combined.extend(other.literals[j]);
                    next_lits[next_len] = combined;
                    next_len = next_len + 1;
                    j = j + 1;
                }
            }
            i = i + 1;
        }
        let k: usize = 0;
        while (k < next_len) {
            _.literals[k] = next_lits[k];
            k = k + 1;
        }
        _.len = next_len;
        _.dedup();
    }

    /// Cross-product concatenation (`other × self`) for suffix extraction.
    pub fn crossReverse(*_, other: LiteralSeq, limit: usize) {
        if (_.infinite || _.isEmpty()) { return; }
        if (other.infinite) {
            _.makeInexact();
            return;
        }
        if (other.isEmpty()) {
            _.len = 0;
            return;
        }
        let cap = if (limit < 64) limit else 64;
        if (_.len * other.len > cap) {
            _.makeInexact();
            return;
        }
        let z = ExtractedLiteral.emptyExact();
        let next_lits: [64]ExtractedLiteral = [z; 64];
        let next_len: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            let suf = _.literals[i];
            if (!suf.exact) {
                if (next_len < cap) {
                    next_lits[next_len] = suf;
                    next_len = next_len + 1;
                }
            } else {
                let j: usize = 0;
                while (j < other.len && next_len < cap) {
                    let combined = other.literals[j];
                    combined.extend(suf);
                    next_lits[next_len] = combined;
                    next_len = next_len + 1;
                    j = j + 1;
                }
            }
            i = i + 1;
        }
        let k: usize = 0;
        while (k < next_len) {
            _.literals[k] = next_lits[k];
            k = k + 1;
        }
        _.len = next_len;
        _.dedup();
    }

    /// Sorts all literals in lexicographical order.
    pub fn sort(*_) {
        if (_.infinite || _.len <= 1) { return; }
        let i: usize = 1;
        while (i < _.len) {
            let key = _.literals[i];
            let j = i;
            while (j > 0 && _.literals[j - 1].cmpBytes(key) > 0) {
                _.literals[j] = _.literals[j - 1];
                j = j - 1;
            }
            _.literals[j] = key;
            i = i + 1;
        }
    }

    /// Removes adjacent duplicate literals (retaining inexactness if either is inexact).
    pub fn dedup(*_) {
        if (_.infinite || _.len <= 1) { return; }
        let write_idx: usize = 0;
        let i: usize = 1;
        while (i < _.len) {
            if (_.literals[write_idx].cmpBytes(_.literals[i]) == 0) {
                if (!_.literals[i].exact) {
                    _.literals[write_idx].exact = false;
                }
            } else {
                write_idx = write_idx + 1;
                _.literals[write_idx] = _.literals[i];
            }
            i = i + 1;
        }
        _.len = write_idx + 1;
    }

    /// Truncates every literal in this sequence to its first `max_len` bytes.
    pub fn keepFirstBytes(*_, max_len: usize) {
        let i: usize = 0;
        while (i < _.len) {
            _.literals[i].keepFirstBytes(max_len);
            i = i + 1;
        }
        _.dedup();
    }

    /// Truncates every literal in this sequence to its last `max_len` bytes.
    pub fn keepLastBytes(*_, max_len: usize) {
        let i: usize = 0;
        while (i < _.len) {
            _.literals[i].keepLastBytes(max_len);
            i = i + 1;
        }
        _.dedup();
    }

    /// Returns the length of the longest common prefix across all literals in this sequence.
    pub fn longestCommonPrefixLen(): usize {
        if (_.infinite || _.len == 0) { return 0; }
        let base = _.literals[0];
        let lcp = base.len as usize;
        let i: usize = 1;
        while (i < _.len && lcp > 0) {
            let cur = _.literals[i];
            let max_cmp = if ((cur.len as usize) < lcp) (cur.len as usize) else lcp;
            let k: usize = 0;
            while (k < max_cmp && base.bytes[k] == cur.bytes[k]) {
                k = k + 1;
            }
            lcp = k;
            i = i + 1;
        }
        return lcp;
    }

    /// Optimizes this sequence for prefilter performance by collapsing to LCP or rare-byte prefixes.
    pub fn optimizeForPrefilter(*_, prefix: bool) {
        if (_.infinite || _.len <= 1) { return; }
        let min_l = _.minLen();
        if (min_l == null || min_l.? == 0) {
            _.makeInfinite();
            return;
        }
        if (prefix) {
            let lcp = _.longestCommonPrefixLen();
            if (lcp >= 4) {
                _.keepFirstBytes(lcp);
                _.len = 1;
                return;
            }
        } else {
            let lcs = _.longestCommonSuffixLen();
            if (lcs >= 4) {
                _.keepLastBytes(lcs);
                _.len = 1;
                return;
            }
        }
        _.sort();
        _.dedup();
    }

    /// Returns the length of the longest common suffix across all literals in this sequence.
    pub fn longestCommonSuffixLen(): usize {
        if (_.infinite || _.len == 0) { return 0; }
        let base = _.literals[0];
        let lcs = base.len as usize;
        let i: usize = 1;
        while (i < _.len && lcs > 0) {
            let cur = _.literals[i];
            let clen = cur.len as usize;
            let max_cmp = if (clen < lcs) clen else lcs;
            let k: usize = 0;
            while (k < max_cmp && base.bytes[(base.len as usize) - 1 - k] == cur.bytes[clen - 1 - k]) {
                k = k + 1;
            }
            lcs = k;
            i = i + 1;
        }
        return lcs;
    }

    /// Reverses every literal in this sequence in place.
    pub fn reverseLiterals(*_) {
        if (_.infinite) { return; }
        let i: usize = 0;
        while (i < _.len) {
            _.literals[i].reverse();
            i = i + 1;
        }
    }

    /// Minimizes this sequence by removing any literal that has another literal in the
    /// sequence as a prefix (when `prefix == true`) or suffix (when `prefix == false`).
    pub fn minimizeByPreference(*_, prefix: bool) {
        if (_.infinite || _.len <= 1) { return; }
        if (!prefix) {
            _.reverseLiterals();
        }
        _.sort();
        let write_idx: usize = 0;
        let i: usize = 1;
        while (i < _.len) {
            let prev = _.literals[write_idx];
            let cur = _.literals[i];
            let is_pref = isBytePrefix(prev.asBytes(), cur.asBytes());
            if (is_pref) {
                if (prev.len == cur.len) {
                    if (!cur.exact) { _.literals[write_idx].exact = false; }
                } else {
                    _.literals[write_idx].exact = false;
                }
            } else {
                write_idx = write_idx + 1;
                _.literals[write_idx] = cur;
            }
            i = i + 1;
        }
        _.len = write_idx + 1;
        if (!prefix) {
            _.reverseLiterals();
        }
    }

    /// Optimizes this sequence for either prefix or suffix prefilter search.
    pub fn optimizeByPreference(*_, pref: Preference) {
        let is_prefix = pref == Preference.Prefix;
        _.minimizeByPreference(is_prefix);
        _.optimizeForPrefilter(is_prefix);
    }

    /// Computes the average empirical rarity rank across the rarest byte of each literal.
    pub fn averageMinRank(): u32 {
        if (_.infinite || _.len == 0) { return 255; }
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < _.len) {
            sum = sum + (_.literals[i].minByteRank() as u32);
            i = i + 1;
        }
        return sum / (_.len as u32);
    }
}

/// Returns `true` if `needle` is a byte prefix of `haystack`.
pub fn isBytePrefix(needle: []const u8, haystack: []const u8): bool {
    if (needle.len > haystack.len) { return false; }
    let i: usize = 0;
    while (i < needle.len) {
        if (needle[i] != haystack[i]) { return false; }
        i = i + 1;
    }
    return true;
}

/// Returns `true` if `needle` is a byte suffix of `haystack`.
pub fn isByteSuffix(needle: []const u8, haystack: []const u8): bool {
    if (needle.len > haystack.len) { return false; }
    let shift = haystack.len - needle.len;
    let i: usize = 0;
    while (i < needle.len) {
        if (needle[i] != haystack[shift + i]) { return false; }
        i = i + 1;
    }
    return true;
}

/// Configurable literal extractor for `HirArena` expressions.
///
/// Mirrors `regex_syntax::hir::literal::Extractor`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LiteralExtractor {
    /// Extraction mode (`Prefix` or `Suffix`).
    pub kind: ExtractKind,
    /// Maximum number of literals expanded from a character class (default: `10`).
    pub limit_class: usize,
    /// Maximum number of literals expanded from a repetition (default: `10`).
    pub limit_repeat: usize,
    /// Maximum byte length of any single extracted literal (default: `64`).
    pub limit_literal_len: usize,
    /// Maximum total number of literals in the resulting `LiteralSeq` (default: `64`).
    pub limit_total: usize,

    /// Creates a new `LiteralExtractor` with default prefix extraction settings.
    pub static fn new(): LiteralExtractor {
        return LiteralExtractor {
            kind: ExtractKind.Prefix,
            limit_class: 10,
            limit_repeat: 10,
            limit_literal_len: 64,
            limit_total: 64,
        };
    }

    /// Configures extraction kind (`Prefix` or `Suffix`).
    pub fn setKind(*_, kind: ExtractKind): LiteralExtractor {
        _.kind = kind;
        return *_;
    }

    /// Configures maximum class expansion limit.
    pub fn limitClass(*_, limit: usize): LiteralExtractor {
        _.limit_class = limit;
        return *_;
    }

    /// Configures maximum repetition expansion limit.
    pub fn limitRepeat(*_, limit: usize): LiteralExtractor {
        _.limit_repeat = limit;
        return *_;
    }

    /// Configures maximum literal byte length.
    pub fn limitLiteralLen(*_, limit: usize): LiteralExtractor {
        _.limit_literal_len = limit;
        return *_;
    }

    /// Configures maximum total literal count.
    pub fn limitTotal(*_, limit: usize): LiteralExtractor {
        _.limit_total = limit;
        return *_;
    }

    /// Extracts a `LiteralSeq` from `arena` starting at `arena.root`.
    pub fn extract(arena: HirArena): LiteralSeq {
        if (arena.root == HIR_NONE) {
            return LiteralSeq.singletonEmpty();
        }
        let seq = _.extractNode(arena, arena.root, 0);
        if (_.kind == ExtractKind.Prefix) {
            seq.keepFirstBytes(_.limit_literal_len);
        } else {
            seq.keepLastBytes(_.limit_literal_len);
        }
        return seq;
    }

    fn extractNode(arena: HirArena, node_id: u32, depth: u32): LiteralSeq {
        if (node_id == HIR_NONE || depth > 64) {
            return LiteralSeq.infiniteSeq();
        }
        let node = arena.nodes[node_id as usize];
        if (node.kind == HirKind.Empty || node.kind == HirKind.Look) {
            return LiteralSeq.singletonEmpty();
        }
        if (node.kind == HirKind.Literal) {
            let bytes = arena.literalBytes(node_id);
            return LiteralSeq.singleton(ExtractedLiteral.exactFrom(bytes));
        }
        if (node.kind == HirKind.Class) {
            return _.extractClass(arena, node.class_id);
        }
        if (node.kind == HirKind.Capture) {
            return _.extractNode(arena, node.capture.sub_id, depth + 1);
        }
        if (node.kind == HirKind.Repetition) {
            return _.extractRepetition(arena, node_id, depth + 1);
        }
        if (node.kind == HirKind.Concat) {
            return _.extractConcat(arena, node_id, depth + 1);
        }
        return _.extractAlternation(arena, node_id, depth + 1);
    }

    fn extractClass(arena: HirArena, class_id: u32): LiteralSeq {
        let cls = arena.classes[class_id as usize];
        if (cls.isEmpty()) {
            return LiteralSeq.empty();
        }
        let seq = LiteralSeq.empty();
        let count: usize = 0;
        if (cls.kind == HirClassKind.Bytes) {
            let i: usize = 0;
            while (i < cls.bytes.set.len) {
                let r = cls.bytes.set.ranges[i];
                let c = r.start;
                while (c <= r.end) {
                    if (count >= _.limit_class) {
                        return LiteralSeq.infiniteSeq();
                    }
                    let b: [1]u8 = [c as u8];
                    seq.push(ExtractedLiteral.exactFrom(b[0..1]));
                    count = count + 1;
                    if (c == 0xFF) { break; }
                    c = c + 1;
                }
                i = i + 1;
            }
            return seq;
        }
        let i: usize = 0;
        while (i < cls.unicode.set.len) {
            let r = cls.unicode.set.ranges[i];
            let cp = r.start;
            while (cp <= r.end) {
                if (count >= _.limit_class) {
                    return LiteralSeq.infiniteSeq();
                }
                let buf: [4]u8 = [0; 4];
                let n = utf8Encode(cp, buf[0..4]);
                seq.push(ExtractedLiteral.exactFrom(buf[0..n]));
                count = count + 1;
                if (cp == 0xD7FF) { cp = 0xE000; }
                else if (cp == 0x10FFFF) { break; }
                else { cp = cp + 1; }
            }
            i = i + 1;
        }
        return seq;
    }

    fn extractRepetition(arena: HirArena, node_id: u32, depth: u32): LiteralSeq {
        let rep = arena.nodes[node_id as usize].repetition;
        if (rep.min == 0) {
            let sub = _.extractNode(arena, rep.sub_id, depth);
            if (rep.max != null && rep.max.? == 0) {
                return LiteralSeq.singletonEmpty();
            }
            let out = LiteralSeq.singletonEmpty();
            if (rep.max != null && rep.max.? == 1) {
                out.unionWith(sub);
                return out;
            }
            sub.makeInexact();
            out.unionWith(sub);
            return out;
        }
        let sub = _.extractNode(arena, rep.sub_id, depth);
        if (sub.infinite || sub.isEmpty()) {
            return sub;
        }
        let reps = if ((rep.min as usize) < _.limit_repeat) (rep.min as usize) else _.limit_repeat;
        let out = LiteralSeq.singletonEmpty();
        let i: usize = 0;
        while (i < reps) {
            if (_.kind == ExtractKind.Prefix) {
                out.crossForward(sub, _.limit_total);
            } else {
                out.crossReverse(sub, _.limit_total);
            }
            i = i + 1;
        }
        if (rep.max == null || rep.max.? > rep.min || (rep.min as usize) > _.limit_repeat) {
            out.makeInexact();
        }
        return out;
    }

    fn extractConcat(arena: HirArena, node_id: u32, depth: u32): LiteralSeq {
        let node = arena.nodes[node_id as usize];
        let out = LiteralSeq.singletonEmpty();
        if (_.kind == ExtractKind.Prefix) {
            let i: u32 = 0;
            while (i < node.child_len) {
                let cid = arena.child_ids[(node.child_start + i) as usize];
                let sub = _.extractNode(arena, cid, depth);
                out.crossForward(sub, _.limit_total);
                if (out.isInexact() || out.isEmpty()) { break; }
                i = i + 1;
            }
        } else {
            let i = node.child_len;
            while (i > 0) {
                i = i - 1;
                let cid = arena.child_ids[(node.child_start + i) as usize];
                let sub = _.extractNode(arena, cid, depth);
                out.crossReverse(sub, _.limit_total);
                if (out.isInexact() || out.isEmpty()) { break; }
            }
        }
        return out;
    }

    fn extractAlternation(arena: HirArena, node_id: u32, depth: u32): LiteralSeq {
        let node = arena.nodes[node_id as usize];
        let out = LiteralSeq.empty();
        let i: u32 = 0;
        while (i < node.child_len) {
            let cid = arena.child_ids[(node.child_start + i) as usize];
            let sub = _.extractNode(arena, cid, depth);
            out.unionWith(sub);
            if (out.infinite) { break; }
            i = i + 1;
        }
        return out;
    }
}
