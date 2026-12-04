// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Sentence_Break dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/sentence_break.rs`).
const FEATURE_UNICODE_SEGMENT: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./sentence_break_p1.cp";
export * from "./sentence_break_p1.cp";
import * as p2 from "./sentence_break_p2.cp";
export * from "./sentence_break_p2.cp";

/// Looks up a `Unicode Sentence_Break` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupSentenceBreakContains` to query across all parts.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn lookupSentenceBreak(name: string): ([]const UcdRange)? {
    if (name == "ATerm") { return p1.SB_ATERM[0..p1.SB_ATERM.len]; }
    if (name == "CR") { return p1.SB_CR[0..p1.SB_CR.len]; }
    if (name == "Close") { return p1.SB_CLOSE[0..p1.SB_CLOSE.len]; }
    if (name == "Extend") { return p1.SB_EXTEND[0..p1.SB_EXTEND.len]; }
    if (name == "Format") { return p1.SB_FORMAT[0..p1.SB_FORMAT.len]; }
    if (name == "LF") { return p1.SB_LF[0..p1.SB_LF.len]; }
    if (name == "Lower") { return p1.SB_LOWER[0..p1.SB_LOWER.len]; }
    if (name == "Numeric") { return p1.SB_NUMERIC[0..p1.SB_NUMERIC.len]; }
    if (name == "OLetter") { return p2.SB_OLETTER[0..p2.SB_OLETTER.len]; }
    if (name == "SContinue") { return p2.SB_SCONTINUE[0..p2.SB_SCONTINUE.len]; }
    if (name == "STerm") { return p2.SB_STERM[0..p2.SB_STERM.len]; }
    if (name == "Sep") { return p2.SB_SEP[0..p2.SB_SEP.len]; }
    if (name == "Sp") { return p2.SB_SP[0..p2.SB_SP.len]; }
    if (name == "Upper") { return p2.SB_UPPER[0..p2.SB_UPPER.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode Sentence_Break` property value `name`.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn lookupSentenceBreakContains(name: string, cp: u32): bool {
    if (name == "ATerm") { return ucdRangeContains(p1.SB_ATERM[0..p1.SB_ATERM.len], cp); }
    if (name == "CR") { return ucdRangeContains(p1.SB_CR[0..p1.SB_CR.len], cp); }
    if (name == "Close") { return ucdRangeContains(p1.SB_CLOSE[0..p1.SB_CLOSE.len], cp); }
    if (name == "Extend") { return ucdRangeContains(p1.SB_EXTEND[0..p1.SB_EXTEND.len], cp); }
    if (name == "Format") { return ucdRangeContains(p1.SB_FORMAT[0..p1.SB_FORMAT.len], cp); }
    if (name == "LF") { return ucdRangeContains(p1.SB_LF[0..p1.SB_LF.len], cp); }
    if (name == "Lower") { return ucdRangeContains(p1.SB_LOWER[0..p1.SB_LOWER.len], cp); }
    if (name == "Numeric") { return ucdRangeContains(p1.SB_NUMERIC[0..p1.SB_NUMERIC.len], cp); }
    if (name == "OLetter") { return ucdRangeContains(p2.SB_OLETTER[0..p2.SB_OLETTER.len], cp); }
    if (name == "SContinue") { return ucdRangeContains(p2.SB_SCONTINUE[0..p2.SB_SCONTINUE.len], cp); }
    if (name == "STerm") { return ucdRangeContains(p2.SB_STERM[0..p2.SB_STERM.len], cp); }
    if (name == "Sep") { return ucdRangeContains(p2.SB_SEP[0..p2.SB_SEP.len], cp); }
    if (name == "Sp") { return ucdRangeContains(p2.SB_SP[0..p2.SB_SP.len], cp); }
    if (name == "Upper") { return ucdRangeContains(p2.SB_UPPER[0..p2.SB_UPPER.len], cp); }
    return false;
}
