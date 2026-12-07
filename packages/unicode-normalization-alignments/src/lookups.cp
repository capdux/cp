// packages/unicode-normalization-alignments/src/lookups.cp — Unicode property MPH lookups
import {
    mphLookupU8,
    mphLookupBool,
    mphLookupComp,
    mphLookupDecomp,
} from "./perfect_hash.cp";
import { CANONICAL_COMBINING_CLASS_SALT, CANONICAL_COMBINING_CLASS_KV } from "./tables_ccc.cp";
import { COMPOSITION_TABLE_SALT, COMPOSITION_TABLE_KV, compositionTableAstral } from "./tables_comp.cp";
import { CANONICAL_DECOMPOSED_SALT } from "./tables_canon_salt.cp";
import { CANONICAL_DECOMPOSED_POOL, CANONICAL_DECOMPOSED_KV } from "./tables_canon_kv.cp";
import { COMPATIBILITY_DECOMPOSED_SALT } from "./tables_compat_salt.cp";
import { COMPATIBILITY_DECOMPOSED_POOL, COMPATIBILITY_DECOMPOSED_KV } from "./tables_compat_kv.cp";
import { COMBINING_MARK_SALT } from "./tables_mark_salt.cp";
import { COMBINING_MARK_KV } from "./tables_mark_kv.cp";
import { TRAILING_NONSTARTERS_SALT, TRAILING_NONSTARTERS_KV } from "./tables_trailing.cp";

/// Looks up the Unicode Canonical Combining Class (CCC) for codepoint `c`.
pub fn canonicalCombiningClass(c: u21): u8 {
    return mphLookupU8(@as(u32, c), &CANONICAL_COMBINING_CLASS_SALT, &CANONICAL_COMBINING_CLASS_KV, 0);
}

/// Looks up the canonical composition of `(c1, c2)` in the BMP MPH table or astral table.
pub fn compositionTable(c1: u21, c2: u21): u21? {
    if (c1 < 0x10000 && c2 < 0x10000) {
        const key: u32 = (@as(u32, c1) << 16) | @as(u32, c2);
        return mphLookupComp(key, &COMPOSITION_TABLE_SALT, &COMPOSITION_TABLE_KV);
    }
    return compositionTableAstral(c1, c2);
}

/// Looks up the full canonical decomposition slice for `c`, or `null` if none.
pub fn canonicalFullyDecomposed(c: u21): ([]const u21)? {
    return mphLookupDecomp(@as(u32, c), &CANONICAL_DECOMPOSED_SALT, &CANONICAL_DECOMPOSED_KV, &CANONICAL_DECOMPOSED_POOL);
}

/// Looks up the full compatibility decomposition slice for `c`, or `null` if none.
pub fn compatibilityFullyDecomposed(c: u21): ([]const u21)? {
    return mphLookupDecomp(@as(u32, c), &COMPATIBILITY_DECOMPOSED_SALT, &COMPATIBILITY_DECOMPOSED_KV, &COMPATIBILITY_DECOMPOSED_POOL);
}

/// Returns `true` if `c` is a Unicode combining mark (`General_Category=Mark`).
pub fn isCombiningMark(c: u21): bool {
    return mphLookupBool(@as(u32, c), &COMBINING_MARK_SALT, &COMBINING_MARK_KV);
}

/// Returns the number of trailing non-starters in the NFKD decomposition of `c`.
pub fn streamSafeTrailingNonstarters(c: u21): usize {
    return @as(usize, mphLookupU8(@as(u32, c), &TRAILING_NONSTARTERS_SALT, &TRAILING_NONSTARTERS_KV, 0));
}
