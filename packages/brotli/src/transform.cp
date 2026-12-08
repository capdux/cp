// Static dictionary and 121 word transforms matching brotli.js `dec/transform.js` & `dec/dictionary.js`.
// Reuses RFC 7932 static dictionary data from cap:pack (`lib/pack/_brotliDict.cp`).

import {
    BROTLI_STATIC_DICT,
    BROTLI_DICT_OFFSETS,
    BROTLI_DICT_SIZE_BITS,
} from "../../../lib/pack/_brotliDict.cp";

pub const MIN_DICTIONARY_WORD_LENGTH: usize = 4;
pub const MAX_DICTIONARY_WORD_LENGTH: usize = 24;
pub const NUM_TRANSFORMS: usize = 121;

pub const kIdentity: u8 = 0;
pub const kOmitLast1: u8 = 1;
pub const kOmitLast2: u8 = 2;
pub const kOmitLast3: u8 = 3;
pub const kOmitLast4: u8 = 4;
pub const kOmitLast5: u8 = 5;
pub const kOmitLast6: u8 = 6;
pub const kOmitLast7: u8 = 7;
pub const kOmitLast8: u8 = 8;
pub const kOmitLast9: u8 = 9;
pub const kUppercaseFirst: u8 = 10;
pub const kUppercaseAll: u8 = 11;
pub const kOmitFirst1: u8 = 12;
pub const kOmitFirst2: u8 = 13;
pub const kOmitFirst3: u8 = 14;
pub const kOmitFirst4: u8 = 15;
pub const kOmitFirst5: u8 = 16;
pub const kOmitFirst6: u8 = 17;
pub const kOmitFirst7: u8 = 18;
pub const kOmitFirst8: u8 = 19;
pub const kOmitFirst9: u8 = 20;

pub struct Transform {
    prefix: []const u8,
    kind: u8,
    suffix: []const u8,
}

pub const kTransforms: [121]Transform = [
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " " },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = " " },
    Transform{ .prefix = "", .kind = kOmitFirst1, .suffix = "" },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = " " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " the " },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = "" },
    Transform{ .prefix = "s ", .kind = kIdentity, .suffix = " " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " of " },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " and " },
    Transform{ .prefix = "", .kind = kOmitFirst2, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitLast1, .suffix = "" },
    Transform{ .prefix = ", ", .kind = kIdentity, .suffix = " " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = ", " },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = " " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " in " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " to " },
    Transform{ .prefix = "e ", .kind = kIdentity, .suffix = " " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "\"" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "." },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "\">" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "\n" },
    Transform{ .prefix = "", .kind = kOmitLast3, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "]" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " for " },
    Transform{ .prefix = "", .kind = kOmitFirst3, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitLast2, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " a " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " that " },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = ". " },
    Transform{ .prefix = ".", .kind = kIdentity, .suffix = "" },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = ", " },
    Transform{ .prefix = "", .kind = kOmitFirst4, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " with " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "'" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " from " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " by " },
    Transform{ .prefix = "", .kind = kOmitFirst5, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitFirst6, .suffix = "" },
    Transform{ .prefix = " the ", .kind = kIdentity, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitLast4, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = ". The " },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " on " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " as " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " is " },
    Transform{ .prefix = "", .kind = kOmitLast7, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitLast1, .suffix = "ing " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "\n\t" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = ":" },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = ". " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "ed " },
    Transform{ .prefix = "", .kind = kOmitFirst9, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitFirst7, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitLast6, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "(" },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = ", " },
    Transform{ .prefix = "", .kind = kOmitLast8, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " at " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "ly " },
    Transform{ .prefix = " the ", .kind = kIdentity, .suffix = " of " },
    Transform{ .prefix = "", .kind = kOmitLast5, .suffix = "" },
    Transform{ .prefix = "", .kind = kOmitLast9, .suffix = "" },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = ", " },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "\"" },
    Transform{ .prefix = ".", .kind = kIdentity, .suffix = "(" },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = " " },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "\">" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "=\"" },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = "." },
    Transform{ .prefix = ".com/", .kind = kIdentity, .suffix = "" },
    Transform{ .prefix = " the ", .kind = kIdentity, .suffix = " of the " },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "'" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = ". This " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "," },
    Transform{ .prefix = ".", .kind = kIdentity, .suffix = " " },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "(" },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "." },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = " not " },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = "=\"" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "er " },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = " " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "al " },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = "" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "='" },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "\"" },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = ". " },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = "(" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "ful " },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = ". " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "ive " },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "less " },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "'" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "est " },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = "." },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "\">" },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = "='" },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "," },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "ize " },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "." },
    Transform{ .prefix = "\xc2\xa0", .kind = kIdentity, .suffix = "" },
    Transform{ .prefix = " ", .kind = kIdentity, .suffix = "," },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "=\"" },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "=\"" },
    Transform{ .prefix = "", .kind = kIdentity, .suffix = "ous " },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = ", " },
    Transform{ .prefix = "", .kind = kUppercaseFirst, .suffix = "='" },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = "," },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = "=\"" },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = ", " },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "," },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "(" },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = ". " },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = "." },
    Transform{ .prefix = "", .kind = kUppercaseAll, .suffix = "='" },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = ". " },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = "=\"" },
    Transform{ .prefix = " ", .kind = kUppercaseAll, .suffix = "='" },
    Transform{ .prefix = " ", .kind = kUppercaseFirst, .suffix = "='" },
];

pub fn toUpperCase(dst: []u8, pos: usize): usize {
    const c = dst[pos];
    if (c < 192) {
        if (c >= 97 and c <= 122) dst[pos] = c ^ 32;
        return 1;
    }
    if (c < 224) {
        if (pos + 1 < dst.len) dst[pos + 1] ^= 32;
        return 2;
    }
    if (pos + 2 < dst.len) dst[pos + 2] ^= 5;
    return 3;
}

/// Applies RFC 7932 transform `transform_id` to dictionary word `word[0..word_len]` into `dst[dst_offset..]`.
/// Returns total bytes written.
pub fn transformDictionaryWord(dst: []u8, dst_offset: usize, word: []const u8, word_len: usize, transform_id: usize): usize {
    const t = kTransforms[transform_id];
    let idx = dst_offset;

    // 1. Copy prefix
    if (t.prefix.len > 0) {
        @memcpy(dst[idx .. idx + t.prefix.len], t.prefix);
        idx += t.prefix.len;
    }

    // 2. Slice word according to omit-first / omit-last
    let start: usize = 0;
    let len: usize = word_len;
    if (t.kind >= kOmitFirst1 and t.kind <= kOmitFirst9) {
        const skip: usize = @as(usize, t.kind - kOmitFirst1 + 1);
        if (skip >= len) {
            len = 0;
        } else {
            start = skip;
            len -= skip;
        }
    } else if (t.kind >= kOmitLast1 and t.kind <= kOmitLast9) {
        const drop: usize = @as(usize, t.kind - kOmitLast1 + 1);
        len = if (drop >= len) 0 else len - drop;
    }

    const word_dst_start = idx;
    if (len > 0) {
        @memcpy(dst[idx .. idx + len], word[start .. start + len]);
        idx += len;
    }

    // 3. Apply uppercase transform if requested
    if (t.kind == kUppercaseFirst and len > 0) {
        * = toUpperCase(dst, word_dst_start);
    } else if (t.kind == kUppercaseAll and len > 0) {
        let p = word_dst_start;
        let rem = len;
        while (rem > 0) {
            const step = toUpperCase(dst, p);
            p += step;
            rem = if (step >= rem) 0 else rem - step;
        }
    }

    // 4. Copy suffix
    if (t.suffix.len > 0) {
        @memcpy(dst[idx .. idx + t.suffix.len], t.suffix);
        idx += t.suffix.len;
    }

    return idx - dst_offset;
}

/// Looks up a raw word in the RFC 7932 static dictionary by `(word_len, word_index)`.
pub fn getDictionaryWord(word_len: usize, word_index: usize): []const u8 {
    const offset = @as(usize, BROTLI_DICT_OFFSETS[word_len]) + word_index * word_len;
    return BROTLI_STATIC_DICT[offset .. offset + word_len];
}

pub fn dictionarySizeBits(word_len: usize): u8 {
    return BROTLI_DICT_SIZE_BITS[word_len];
}
