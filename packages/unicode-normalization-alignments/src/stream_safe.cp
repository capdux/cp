// packages/unicode-normalization-alignments/src/stream_safe.cp — UAX15-D4 Stream-Safe Text Process
const std = @import("std");
import {
    canonicalCombiningClass,
    canonicalFullyDecomposed,
    compatibilityFullyDecomposed,
    streamSafeTrailingNonstarters,
} from "./lookups.cp";
import { hangulDecompositionLength, isHangulSyllable } from "./normalize.cp";
import { streamSafeLeadingNonstarters } from "./tables_qc.cp";

pub const MAX_NONSTARTERS: usize = 30;
pub const COMBINING_GRAPHEME_JOINER: u21 = 0x034F;

/// Non-starter classification of a single codepoint's NFKD decomposition.
pub struct DecompositionInfo {
    pub leading_nonstarters: usize,
    pub trailing_nonstarters: usize,
    pub decomposition_len: usize,
}

/// Classifies leading/trailing non-starters for a single codepoint under UAX15-D4.
pub fn classifyNonstarters(c: u21): DecompositionInfo {
    if (c <= 0x7F) {
        return DecompositionInfo {
            leading_nonstarters: 0,
            trailing_nonstarters: 0,
            decomposition_len: 1,
        };
    }
    if (isHangulSyllable(c)) {
        return DecompositionInfo {
            leading_nonstarters: 0,
            trailing_nonstarters: 0,
            decomposition_len: hangulDecompositionLength(c),
        };
    }
    const decomp_opt = compatibilityFullyDecomposed(c) orelse canonicalFullyDecomposed(c);
    if (decomp := decomp_opt) {
        return DecompositionInfo {
            leading_nonstarters: streamSafeLeadingNonstarters(c),
            trailing_nonstarters: streamSafeTrailingNonstarters(c),
            decomposition_len: decomp.len,
        };
    }
    const nonstarter: usize = if (canonicalCombiningClass(c) != 0) 1 else 0;
    return DecompositionInfo {
        leading_nonstarters: nonstarter,
        trailing_nonstarters: nonstarter,
        decomposition_len: 1,
    };
}

/// UAX15-D4 iterator over a UTF-8 string that inserts Combining Grapheme Joiner (U+034F)
/// whenever consecutive non-starters in NFKD would exceed 30.
pub struct StreamSafe {
    bytes: []const u8,
    pos: usize,
    nonstarter_count: usize,
    buffered: u21?,

    pub static fn init(s: []const u8): StreamSafe {
        return StreamSafe {
            bytes: s,
            pos: 0,
            nonstarter_count: 0,
            buffered: null,
        };
    }

    fn nextRawCodepoint(*_): u21? {
        if (_.pos >= _.bytes.len) return null;
        const seq_len = std.unicode.utf8ByteSequenceLength(_.bytes[_.pos]) catch {
            _.pos += 1;
            return 0xFFFD;
        };
        if (_.pos + seq_len > _.bytes.len) {
            _.pos = _.bytes.len;
            return 0xFFFD;
        }
        const cp = std.unicode.utf8Decode(_.bytes[_.pos .. _.pos + seq_len]) catch 0xFFFD;
        _.pos += seq_len;
        return cp;
    }

    pub fn next(*_): u21? {
        if (ch := _.buffered) {
            _.buffered = null;
            return ch;
        }
        const next_ch = _.nextRawCodepoint() orelse return null;
        const d = classifyNonstarters(next_ch);
        if (_.nonstarter_count + d.leading_nonstarters > MAX_NONSTARTERS) {
            _.buffered = next_ch;
            _.nonstarter_count = 0;
            return COMBINING_GRAPHEME_JOINER;
        }
        if (d.leading_nonstarters == d.decomposition_len) {
            _.nonstarter_count += d.decomposition_len;
        } else {
            _.nonstarter_count = d.trailing_nonstarters;
        }
        return next_ch;
    }
}
