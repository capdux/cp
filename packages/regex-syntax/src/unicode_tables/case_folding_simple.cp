// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Simple Case Folding dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/case_folding_simple.rs`).
const FEATURE_UNICODE_CASE: bool = true;

import { UcdCaseFold } from "./types.cp";
import * as p1 from "./case_folding_simple_p1.cp";
export * from "./case_folding_simple_p1.cp";
import * as p2 from "./case_folding_simple_p2.cp";
export * from "./case_folding_simple_p2.cp";
import * as p3 from "./case_folding_simple_p3.cp";
export * from "./case_folding_simple_p3.cp";

fn bsearchCaseFold(table: []const UcdCaseFold, cp: u32): UcdCaseFold? {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        let mid = lo + (hi - lo) / 2;
        let entry = table[mid];
        if (cp < entry.codepoint) {
            hi = mid;
        } else if (cp > entry.codepoint) {
            lo = mid + 1;
        } else {
            return entry;
        }
    }
    return null;
}

/// Looks up the simple case-folding equivalence class for Unicode scalar value `cp`.
@cfg(FEATURE_UNICODE_CASE)
pub fn lookupCaseFoldSimple(cp: u32): UcdCaseFold? {
    if (cp >= 0x0041 && cp <= 0x10C4) { return bsearchCaseFold(p1.CASE_FOLDING_SIMPLE_P1[0..p1.CASE_FOLDING_SIMPLE_P1.len], cp); }
    if (cp >= 0x10C5 && cp <= 0x2D2D) { return bsearchCaseFold(p2.CASE_FOLDING_SIMPLE_P2[0..p2.CASE_FOLDING_SIMPLE_P2.len], cp); }
    if (cp >= 0xA640 && cp <= 0x01E943) { return bsearchCaseFold(p3.CASE_FOLDING_SIMPLE_P3[0..p3.CASE_FOLDING_SIMPLE_P3.len], cp); }
    return null;
}
