// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Age dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/age.rs`).
const FEATURE_UNICODE_AGE: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./age_p1.cp";
export * from "./age_p1.cp";
import * as p2 from "./age_p2.cp";
export * from "./age_p2.cp";

/// Looks up a `Unicode Age` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupAgeContains` to query across all parts.
@cfg(FEATURE_UNICODE_AGE)
pub fn lookupAge(name: string): ([]const UcdRange)? {
    if (name == "V10_0") { return p1.AGE_V10_0[0..p1.AGE_V10_0.len]; }
    if (name == "V11_0") { return p1.AGE_V11_0[0..p1.AGE_V11_0.len]; }
    if (name == "V12_0") { return p1.AGE_V12_0[0..p1.AGE_V12_0.len]; }
    if (name == "V12_1") { return p1.AGE_V12_1[0..p1.AGE_V12_1.len]; }
    if (name == "V13_0") { return p1.AGE_V13_0[0..p1.AGE_V13_0.len]; }
    if (name == "V14_0") { return p1.AGE_V14_0[0..p1.AGE_V14_0.len]; }
    if (name == "V15_0") { return p1.AGE_V15_0[0..p1.AGE_V15_0.len]; }
    if (name == "V15_1") { return p1.AGE_V15_1[0..p1.AGE_V15_1.len]; }
    if (name == "V16_0") { return p1.AGE_V16_0[0..p1.AGE_V16_0.len]; }
    if (name == "V1_1") { return p1.AGE_V1_1[0..p1.AGE_V1_1.len]; }
    if (name == "V2_0") { return p1.AGE_V2_0[0..p1.AGE_V2_0.len]; }
    if (name == "V2_1") { return p1.AGE_V2_1[0..p1.AGE_V2_1.len]; }
    if (name == "V3_0") { return p1.AGE_V3_0[0..p1.AGE_V3_0.len]; }
    if (name == "V3_1") { return p1.AGE_V3_1[0..p1.AGE_V3_1.len]; }
    if (name == "V3_2") { return p1.AGE_V3_2[0..p1.AGE_V3_2.len]; }
    if (name == "V4_0") { return p1.AGE_V4_0[0..p1.AGE_V4_0.len]; }
    if (name == "V4_1") { return p1.AGE_V4_1[0..p1.AGE_V4_1.len]; }
    if (name == "V5_0") { return p1.AGE_V5_0[0..p1.AGE_V5_0.len]; }
    if (name == "V5_1") { return p1.AGE_V5_1[0..p1.AGE_V5_1.len]; }
    if (name == "V5_2") { return p1.AGE_V5_2[0..p1.AGE_V5_2.len]; }
    if (name == "V6_0") { return p2.AGE_V6_0[0..p2.AGE_V6_0.len]; }
    if (name == "V6_1") { return p2.AGE_V6_1[0..p2.AGE_V6_1.len]; }
    if (name == "V6_2") { return p2.AGE_V6_2[0..p2.AGE_V6_2.len]; }
    if (name == "V6_3") { return p2.AGE_V6_3[0..p2.AGE_V6_3.len]; }
    if (name == "V7_0") { return p2.AGE_V7_0[0..p2.AGE_V7_0.len]; }
    if (name == "V8_0") { return p2.AGE_V8_0[0..p2.AGE_V8_0.len]; }
    if (name == "V9_0") { return p2.AGE_V9_0[0..p2.AGE_V9_0.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode Age` property value `name`.
@cfg(FEATURE_UNICODE_AGE)
pub fn lookupAgeContains(name: string, cp: u32): bool {
    if (name == "V10_0") { return ucdRangeContains(p1.AGE_V10_0[0..p1.AGE_V10_0.len], cp); }
    if (name == "V11_0") { return ucdRangeContains(p1.AGE_V11_0[0..p1.AGE_V11_0.len], cp); }
    if (name == "V12_0") { return ucdRangeContains(p1.AGE_V12_0[0..p1.AGE_V12_0.len], cp); }
    if (name == "V12_1") { return ucdRangeContains(p1.AGE_V12_1[0..p1.AGE_V12_1.len], cp); }
    if (name == "V13_0") { return ucdRangeContains(p1.AGE_V13_0[0..p1.AGE_V13_0.len], cp); }
    if (name == "V14_0") { return ucdRangeContains(p1.AGE_V14_0[0..p1.AGE_V14_0.len], cp); }
    if (name == "V15_0") { return ucdRangeContains(p1.AGE_V15_0[0..p1.AGE_V15_0.len], cp); }
    if (name == "V15_1") { return ucdRangeContains(p1.AGE_V15_1[0..p1.AGE_V15_1.len], cp); }
    if (name == "V16_0") { return ucdRangeContains(p1.AGE_V16_0[0..p1.AGE_V16_0.len], cp); }
    if (name == "V1_1") { return ucdRangeContains(p1.AGE_V1_1[0..p1.AGE_V1_1.len], cp); }
    if (name == "V2_0") { return ucdRangeContains(p1.AGE_V2_0[0..p1.AGE_V2_0.len], cp); }
    if (name == "V2_1") { return ucdRangeContains(p1.AGE_V2_1[0..p1.AGE_V2_1.len], cp); }
    if (name == "V3_0") { return ucdRangeContains(p1.AGE_V3_0[0..p1.AGE_V3_0.len], cp); }
    if (name == "V3_1") { return ucdRangeContains(p1.AGE_V3_1[0..p1.AGE_V3_1.len], cp); }
    if (name == "V3_2") { return ucdRangeContains(p1.AGE_V3_2[0..p1.AGE_V3_2.len], cp); }
    if (name == "V4_0") { return ucdRangeContains(p1.AGE_V4_0[0..p1.AGE_V4_0.len], cp); }
    if (name == "V4_1") { return ucdRangeContains(p1.AGE_V4_1[0..p1.AGE_V4_1.len], cp); }
    if (name == "V5_0") { return ucdRangeContains(p1.AGE_V5_0[0..p1.AGE_V5_0.len], cp); }
    if (name == "V5_1") { return ucdRangeContains(p1.AGE_V5_1[0..p1.AGE_V5_1.len], cp); }
    if (name == "V5_2") { return ucdRangeContains(p1.AGE_V5_2[0..p1.AGE_V5_2.len], cp); }
    if (name == "V6_0") { return ucdRangeContains(p2.AGE_V6_0[0..p2.AGE_V6_0.len], cp); }
    if (name == "V6_1") { return ucdRangeContains(p2.AGE_V6_1[0..p2.AGE_V6_1.len], cp); }
    if (name == "V6_2") { return ucdRangeContains(p2.AGE_V6_2[0..p2.AGE_V6_2.len], cp); }
    if (name == "V6_3") { return ucdRangeContains(p2.AGE_V6_3[0..p2.AGE_V6_3.len], cp); }
    if (name == "V7_0") { return ucdRangeContains(p2.AGE_V7_0[0..p2.AGE_V7_0.len], cp); }
    if (name == "V8_0") { return ucdRangeContains(p2.AGE_V8_0[0..p2.AGE_V8_0.len], cp); }
    if (name == "V9_0") { return ucdRangeContains(p2.AGE_V9_0[0..p2.AGE_V9_0.len], cp); }
    return false;
}
