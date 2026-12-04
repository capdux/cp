// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Grapheme_Cluster_Break dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/grapheme_cluster_break.rs`).
const FEATURE_UNICODE_SEGMENT: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./grapheme_cluster_break_p1.cp";
export * from "./grapheme_cluster_break_p1.cp";

/// Looks up a `Unicode Grapheme_Cluster_Break` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupGraphemeClusterBreakContains` to query across all parts.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn lookupGraphemeClusterBreak(name: string): ([]const UcdRange)? {
    if (name == "CR") { return p1.GCB_CR[0..p1.GCB_CR.len]; }
    if (name == "Control") { return p1.GCB_CONTROL[0..p1.GCB_CONTROL.len]; }
    if (name == "Extend") { return p1.GCB_EXTEND[0..p1.GCB_EXTEND.len]; }
    if (name == "L") { return p1.GCB_L[0..p1.GCB_L.len]; }
    if (name == "LF") { return p1.GCB_LF[0..p1.GCB_LF.len]; }
    if (name == "LV") { return p1.GCB_LV[0..p1.GCB_LV.len]; }
    if (name == "LVT") { return p1.GCB_LVT[0..p1.GCB_LVT.len]; }
    if (name == "Prepend") { return p1.GCB_PREPEND[0..p1.GCB_PREPEND.len]; }
    if (name == "Regional_Indicator") { return p1.GCB_REGIONAL_INDICATOR[0..p1.GCB_REGIONAL_INDICATOR.len]; }
    if (name == "SpacingMark") { return p1.GCB_SPACINGMARK[0..p1.GCB_SPACINGMARK.len]; }
    if (name == "T") { return p1.GCB_T[0..p1.GCB_T.len]; }
    if (name == "V") { return p1.GCB_V[0..p1.GCB_V.len]; }
    if (name == "ZWJ") { return p1.GCB_ZWJ[0..p1.GCB_ZWJ.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode Grapheme_Cluster_Break` property value `name`.
@cfg(FEATURE_UNICODE_SEGMENT)
pub fn lookupGraphemeClusterBreakContains(name: string, cp: u32): bool {
    if (name == "CR") { return ucdRangeContains(p1.GCB_CR[0..p1.GCB_CR.len], cp); }
    if (name == "Control") { return ucdRangeContains(p1.GCB_CONTROL[0..p1.GCB_CONTROL.len], cp); }
    if (name == "Extend") { return ucdRangeContains(p1.GCB_EXTEND[0..p1.GCB_EXTEND.len], cp); }
    if (name == "L") { return ucdRangeContains(p1.GCB_L[0..p1.GCB_L.len], cp); }
    if (name == "LF") { return ucdRangeContains(p1.GCB_LF[0..p1.GCB_LF.len], cp); }
    if (name == "LV") { return ucdRangeContains(p1.GCB_LV[0..p1.GCB_LV.len], cp); }
    if (name == "LVT") { return ucdRangeContains(p1.GCB_LVT[0..p1.GCB_LVT.len], cp); }
    if (name == "Prepend") { return ucdRangeContains(p1.GCB_PREPEND[0..p1.GCB_PREPEND.len], cp); }
    if (name == "Regional_Indicator") { return ucdRangeContains(p1.GCB_REGIONAL_INDICATOR[0..p1.GCB_REGIONAL_INDICATOR.len], cp); }
    if (name == "SpacingMark") { return ucdRangeContains(p1.GCB_SPACINGMARK[0..p1.GCB_SPACINGMARK.len], cp); }
    if (name == "T") { return ucdRangeContains(p1.GCB_T[0..p1.GCB_T.len], cp); }
    if (name == "V") { return ucdRangeContains(p1.GCB_V[0..p1.GCB_V.len], cp); }
    if (name == "ZWJ") { return ucdRangeContains(p1.GCB_ZWJ[0..p1.GCB_ZWJ.len], cp); }
    return false;
}
