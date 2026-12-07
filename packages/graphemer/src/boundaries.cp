// Grapheme_Cluster_Break property values (UAX #29)
// Mirror of npm/graphemer@1.4.0 lib/boundaries.js

pub enum ClusterBreak: u8 {
    CR = 0,
    LF = 1,
    CONTROL = 2,
    EXTEND = 3,
    REGIONAL_INDICATOR = 4,
    SPACINGMARK = 5,
    L = 6,
    V = 7,
    T = 8,
    LV = 9,
    LVT = 10,
    OTHER = 11,
    PREPEND = 12,
    E_BASE = 13,
    E_MODIFIER = 14,
    ZWJ = 15,
    GLUE_AFTER_ZWJ = 16,
    E_BASE_GAZ = 17,
}

/// Break decision kinds returned by `GraphemerHelper.shouldBreak`.
pub enum BreakType: u8 {
    NotBreak = 0,
    BreakStart = 1,
    Break = 2,
    BreakLastRegional = 3,
    BreakPenultimateRegional = 4,
}

/// Extended_Pictographic emoji property sentinel (UAX #29 GB11).
pub const EXTENDED_PICTOGRAPHIC: u8 = 101;
