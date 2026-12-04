// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode Boolean Properties dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/property_bool.rs`).
const FEATURE_UNICODE_BOOL: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./property_bool_p1.cp";
export * from "./property_bool_p1.cp";
import * as p2 from "./property_bool_p2.cp";
export * from "./property_bool_p2.cp";
import * as p3 from "./property_bool_p3.cp";
export * from "./property_bool_p3.cp";
import * as p4 from "./property_bool_p4.cp";
export * from "./property_bool_p4.cp";
import * as p5 from "./property_bool_p5.cp";
export * from "./property_bool_p5.cp";
import * as p6 from "./property_bool_p6.cp";
export * from "./property_bool_p6.cp";
import * as p7 from "./property_bool_p7.cp";
export * from "./property_bool_p7.cp";
import * as p8 from "./property_bool_p8.cp";
export * from "./property_bool_p8.cp";
import * as p9 from "./property_bool_p9.cp";
export * from "./property_bool_p9.cp";
import * as p10 from "./property_bool_p10.cp";
export * from "./property_bool_p10.cp";
import * as p11 from "./property_bool_p11.cp";
export * from "./property_bool_p11.cp";

/// Looks up a `Unicode Boolean Properties` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupPropertyBoolContains` to query across all parts.
@cfg(FEATURE_UNICODE_BOOL)
pub fn lookupPropertyBool(name: string): ([]const UcdRange)? {
    if (name == "ASCII_Hex_Digit") { return p1.PB_ASCII_HEX_DIGIT[0..p1.PB_ASCII_HEX_DIGIT.len]; }
    if (name == "Alphabetic") { return p1.PB_ALPHABETIC[0..p1.PB_ALPHABETIC.len]; }
    if (name == "Bidi_Control") { return p1.PB_BIDI_CONTROL[0..p1.PB_BIDI_CONTROL.len]; }
    if (name == "Bidi_Mirrored") { return p1.PB_BIDI_MIRRORED[0..p1.PB_BIDI_MIRRORED.len]; }
    if (name == "Case_Ignorable") { return p1.PB_CASE_IGNORABLE[0..p1.PB_CASE_IGNORABLE.len]; }
    if (name == "Cased") { return p2.PB_CASED[0..p2.PB_CASED.len]; }
    if (name == "Changes_When_Casefolded") { return p2.PB_CHANGES_WHEN_CASEFOLDED[0..p2.PB_CHANGES_WHEN_CASEFOLDED.len]; }
    if (name == "Changes_When_Casemapped") { return p2.PB_CHANGES_WHEN_CASEMAPPED[0..p2.PB_CHANGES_WHEN_CASEMAPPED.len]; }
    if (name == "Changes_When_Lowercased") { return p3.PB_CHANGES_WHEN_LOWERCASED[0..p3.PB_CHANGES_WHEN_LOWERCASED.len]; }
    if (name == "Changes_When_Titlecased") { return p3.PB_CHANGES_WHEN_TITLECASED[0..p3.PB_CHANGES_WHEN_TITLECASED.len]; }
    if (name == "Changes_When_Uppercased") { return p4.PB_CHANGES_WHEN_UPPERCASED[0..p4.PB_CHANGES_WHEN_UPPERCASED.len]; }
    if (name == "Dash") { return p4.PB_DASH[0..p4.PB_DASH.len]; }
    if (name == "Default_Ignorable_Code_Point") { return p4.PB_DEFAULT_IGNORABLE_CODE_POINT[0..p4.PB_DEFAULT_IGNORABLE_CODE_POINT.len]; }
    if (name == "Deprecated") { return p4.PB_DEPRECATED[0..p4.PB_DEPRECATED.len]; }
    if (name == "Diacritic") { return p4.PB_DIACRITIC[0..p4.PB_DIACRITIC.len]; }
    if (name == "Emoji") { return p4.PB_EMOJI[0..p4.PB_EMOJI.len]; }
    if (name == "Emoji_Component") { return p4.PB_EMOJI_COMPONENT[0..p4.PB_EMOJI_COMPONENT.len]; }
    if (name == "Emoji_Modifier") { return p4.PB_EMOJI_MODIFIER[0..p4.PB_EMOJI_MODIFIER.len]; }
    if (name == "Emoji_Modifier_Base") { return p4.PB_EMOJI_MODIFIER_BASE[0..p4.PB_EMOJI_MODIFIER_BASE.len]; }
    if (name == "Emoji_Presentation") { return p4.PB_EMOJI_PRESENTATION[0..p4.PB_EMOJI_PRESENTATION.len]; }
    if (name == "Extended_Pictographic") { return p4.PB_EXTENDED_PICTOGRAPHIC[0..p4.PB_EXTENDED_PICTOGRAPHIC.len]; }
    if (name == "Extender") { return p4.PB_EXTENDER[0..p4.PB_EXTENDER.len]; }
    if (name == "Grapheme_Base") { return p5.PB_GRAPHEME_BASE[0..p5.PB_GRAPHEME_BASE.len]; }
    if (name == "Grapheme_Extend") { return p5.PB_GRAPHEME_EXTEND[0..p5.PB_GRAPHEME_EXTEND.len]; }
    if (name == "Grapheme_Link") { return p5.PB_GRAPHEME_LINK[0..p5.PB_GRAPHEME_LINK.len]; }
    if (name == "Hex_Digit") { return p5.PB_HEX_DIGIT[0..p5.PB_HEX_DIGIT.len]; }
    if (name == "Hyphen") { return p5.PB_HYPHEN[0..p5.PB_HYPHEN.len]; }
    if (name == "IDS_Binary_Operator") { return p5.PB_IDS_BINARY_OPERATOR[0..p5.PB_IDS_BINARY_OPERATOR.len]; }
    if (name == "IDS_Trinary_Operator") { return p5.PB_IDS_TRINARY_OPERATOR[0..p5.PB_IDS_TRINARY_OPERATOR.len]; }
    if (name == "IDS_Unary_Operator") { return p5.PB_IDS_UNARY_OPERATOR[0..p5.PB_IDS_UNARY_OPERATOR.len]; }
    if (name == "ID_Compat_Math_Continue") { return p5.PB_ID_COMPAT_MATH_CONTINUE[0..p5.PB_ID_COMPAT_MATH_CONTINUE.len]; }
    if (name == "ID_Compat_Math_Start") { return p5.PB_ID_COMPAT_MATH_START[0..p5.PB_ID_COMPAT_MATH_START.len]; }
    if (name == "ID_Continue") { return p6.PB_ID_CONTINUE[0..p6.PB_ID_CONTINUE.len]; }
    if (name == "ID_Start") { return p7.PB_ID_START[0..p7.PB_ID_START.len]; }
    if (name == "Ideographic") { return p7.PB_IDEOGRAPHIC[0..p7.PB_IDEOGRAPHIC.len]; }
    if (name == "InCB") { return p7.PB_INCB[0..p7.PB_INCB.len]; }
    if (name == "Join_Control") { return p7.PB_JOIN_CONTROL[0..p7.PB_JOIN_CONTROL.len]; }
    if (name == "Logical_Order_Exception") { return p7.PB_LOGICAL_ORDER_EXCEPTION[0..p7.PB_LOGICAL_ORDER_EXCEPTION.len]; }
    if (name == "Lowercase") { return p8.PB_LOWERCASE[0..p8.PB_LOWERCASE.len]; }
    if (name == "Math") { return p8.PB_MATH[0..p8.PB_MATH.len]; }
    if (name == "Modifier_Combining_Mark") { return p8.PB_MODIFIER_COMBINING_MARK[0..p8.PB_MODIFIER_COMBINING_MARK.len]; }
    if (name == "Noncharacter_Code_Point") { return p8.PB_NONCHARACTER_CODE_POINT[0..p8.PB_NONCHARACTER_CODE_POINT.len]; }
    if (name == "Other_Alphabetic") { return p8.PB_OTHER_ALPHABETIC[0..p8.PB_OTHER_ALPHABETIC.len]; }
    if (name == "Other_Default_Ignorable_Code_Point") { return p8.PB_OTHER_DEFAULT_IGNORABLE_CODE_POINT[0..p8.PB_OTHER_DEFAULT_IGNORABLE_CODE_POINT.len]; }
    if (name == "Other_Grapheme_Extend") { return p8.PB_OTHER_GRAPHEME_EXTEND[0..p8.PB_OTHER_GRAPHEME_EXTEND.len]; }
    if (name == "Other_ID_Continue") { return p8.PB_OTHER_ID_CONTINUE[0..p8.PB_OTHER_ID_CONTINUE.len]; }
    if (name == "Other_ID_Start") { return p8.PB_OTHER_ID_START[0..p8.PB_OTHER_ID_START.len]; }
    if (name == "Other_Lowercase") { return p8.PB_OTHER_LOWERCASE[0..p8.PB_OTHER_LOWERCASE.len]; }
    if (name == "Other_Math") { return p8.PB_OTHER_MATH[0..p8.PB_OTHER_MATH.len]; }
    if (name == "Other_Uppercase") { return p8.PB_OTHER_UPPERCASE[0..p8.PB_OTHER_UPPERCASE.len]; }
    if (name == "Pattern_Syntax") { return p8.PB_PATTERN_SYNTAX[0..p8.PB_PATTERN_SYNTAX.len]; }
    if (name == "Pattern_White_Space") { return p8.PB_PATTERN_WHITE_SPACE[0..p8.PB_PATTERN_WHITE_SPACE.len]; }
    if (name == "Prepended_Concatenation_Mark") { return p8.PB_PREPENDED_CONCATENATION_MARK[0..p8.PB_PREPENDED_CONCATENATION_MARK.len]; }
    if (name == "Quotation_Mark") { return p9.PB_QUOTATION_MARK[0..p9.PB_QUOTATION_MARK.len]; }
    if (name == "Radical") { return p9.PB_RADICAL[0..p9.PB_RADICAL.len]; }
    if (name == "Regional_Indicator") { return p9.PB_REGIONAL_INDICATOR[0..p9.PB_REGIONAL_INDICATOR.len]; }
    if (name == "Sentence_Terminal") { return p9.PB_SENTENCE_TERMINAL[0..p9.PB_SENTENCE_TERMINAL.len]; }
    if (name == "Soft_Dotted") { return p9.PB_SOFT_DOTTED[0..p9.PB_SOFT_DOTTED.len]; }
    if (name == "Terminal_Punctuation") { return p9.PB_TERMINAL_PUNCTUATION[0..p9.PB_TERMINAL_PUNCTUATION.len]; }
    if (name == "Unified_Ideograph") { return p9.PB_UNIFIED_IDEOGRAPH[0..p9.PB_UNIFIED_IDEOGRAPH.len]; }
    if (name == "Uppercase") { return p9.PB_UPPERCASE[0..p9.PB_UPPERCASE.len]; }
    if (name == "Variation_Selector") { return p9.PB_VARIATION_SELECTOR[0..p9.PB_VARIATION_SELECTOR.len]; }
    if (name == "White_Space") { return p9.PB_WHITE_SPACE[0..p9.PB_WHITE_SPACE.len]; }
    if (name == "XID_Continue") { return p10.PB_XID_CONTINUE[0..p10.PB_XID_CONTINUE.len]; }
    if (name == "XID_Start") { return p11.PB_XID_START[0..p11.PB_XID_START.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode Boolean Properties` property value `name`.
@cfg(FEATURE_UNICODE_BOOL)
pub fn lookupPropertyBoolContains(name: string, cp: u32): bool {
    if (name == "ASCII_Hex_Digit") { return ucdRangeContains(p1.PB_ASCII_HEX_DIGIT[0..p1.PB_ASCII_HEX_DIGIT.len], cp); }
    if (name == "Alphabetic") { return ucdRangeContains(p1.PB_ALPHABETIC[0..p1.PB_ALPHABETIC.len], cp); }
    if (name == "Bidi_Control") { return ucdRangeContains(p1.PB_BIDI_CONTROL[0..p1.PB_BIDI_CONTROL.len], cp); }
    if (name == "Bidi_Mirrored") { return ucdRangeContains(p1.PB_BIDI_MIRRORED[0..p1.PB_BIDI_MIRRORED.len], cp); }
    if (name == "Case_Ignorable") { return ucdRangeContains(p1.PB_CASE_IGNORABLE[0..p1.PB_CASE_IGNORABLE.len], cp); }
    if (name == "Cased") { return ucdRangeContains(p2.PB_CASED[0..p2.PB_CASED.len], cp); }
    if (name == "Changes_When_Casefolded") { return ucdRangeContains(p2.PB_CHANGES_WHEN_CASEFOLDED[0..p2.PB_CHANGES_WHEN_CASEFOLDED.len], cp); }
    if (name == "Changes_When_Casemapped") { return ucdRangeContains(p2.PB_CHANGES_WHEN_CASEMAPPED[0..p2.PB_CHANGES_WHEN_CASEMAPPED.len], cp); }
    if (name == "Changes_When_Lowercased") { return ucdRangeContains(p3.PB_CHANGES_WHEN_LOWERCASED[0..p3.PB_CHANGES_WHEN_LOWERCASED.len], cp); }
    if (name == "Changes_When_Titlecased") { return ucdRangeContains(p3.PB_CHANGES_WHEN_TITLECASED[0..p3.PB_CHANGES_WHEN_TITLECASED.len], cp); }
    if (name == "Changes_When_Uppercased") { return ucdRangeContains(p4.PB_CHANGES_WHEN_UPPERCASED[0..p4.PB_CHANGES_WHEN_UPPERCASED.len], cp); }
    if (name == "Dash") { return ucdRangeContains(p4.PB_DASH[0..p4.PB_DASH.len], cp); }
    if (name == "Default_Ignorable_Code_Point") { return ucdRangeContains(p4.PB_DEFAULT_IGNORABLE_CODE_POINT[0..p4.PB_DEFAULT_IGNORABLE_CODE_POINT.len], cp); }
    if (name == "Deprecated") { return ucdRangeContains(p4.PB_DEPRECATED[0..p4.PB_DEPRECATED.len], cp); }
    if (name == "Diacritic") { return ucdRangeContains(p4.PB_DIACRITIC[0..p4.PB_DIACRITIC.len], cp); }
    if (name == "Emoji") { return ucdRangeContains(p4.PB_EMOJI[0..p4.PB_EMOJI.len], cp); }
    if (name == "Emoji_Component") { return ucdRangeContains(p4.PB_EMOJI_COMPONENT[0..p4.PB_EMOJI_COMPONENT.len], cp); }
    if (name == "Emoji_Modifier") { return ucdRangeContains(p4.PB_EMOJI_MODIFIER[0..p4.PB_EMOJI_MODIFIER.len], cp); }
    if (name == "Emoji_Modifier_Base") { return ucdRangeContains(p4.PB_EMOJI_MODIFIER_BASE[0..p4.PB_EMOJI_MODIFIER_BASE.len], cp); }
    if (name == "Emoji_Presentation") { return ucdRangeContains(p4.PB_EMOJI_PRESENTATION[0..p4.PB_EMOJI_PRESENTATION.len], cp); }
    if (name == "Extended_Pictographic") { return ucdRangeContains(p4.PB_EXTENDED_PICTOGRAPHIC[0..p4.PB_EXTENDED_PICTOGRAPHIC.len], cp); }
    if (name == "Extender") { return ucdRangeContains(p4.PB_EXTENDER[0..p4.PB_EXTENDER.len], cp); }
    if (name == "Grapheme_Base") { return ucdRangeContains(p5.PB_GRAPHEME_BASE[0..p5.PB_GRAPHEME_BASE.len], cp); }
    if (name == "Grapheme_Extend") { return ucdRangeContains(p5.PB_GRAPHEME_EXTEND[0..p5.PB_GRAPHEME_EXTEND.len], cp); }
    if (name == "Grapheme_Link") { return ucdRangeContains(p5.PB_GRAPHEME_LINK[0..p5.PB_GRAPHEME_LINK.len], cp); }
    if (name == "Hex_Digit") { return ucdRangeContains(p5.PB_HEX_DIGIT[0..p5.PB_HEX_DIGIT.len], cp); }
    if (name == "Hyphen") { return ucdRangeContains(p5.PB_HYPHEN[0..p5.PB_HYPHEN.len], cp); }
    if (name == "IDS_Binary_Operator") { return ucdRangeContains(p5.PB_IDS_BINARY_OPERATOR[0..p5.PB_IDS_BINARY_OPERATOR.len], cp); }
    if (name == "IDS_Trinary_Operator") { return ucdRangeContains(p5.PB_IDS_TRINARY_OPERATOR[0..p5.PB_IDS_TRINARY_OPERATOR.len], cp); }
    if (name == "IDS_Unary_Operator") { return ucdRangeContains(p5.PB_IDS_UNARY_OPERATOR[0..p5.PB_IDS_UNARY_OPERATOR.len], cp); }
    if (name == "ID_Compat_Math_Continue") { return ucdRangeContains(p5.PB_ID_COMPAT_MATH_CONTINUE[0..p5.PB_ID_COMPAT_MATH_CONTINUE.len], cp); }
    if (name == "ID_Compat_Math_Start") { return ucdRangeContains(p5.PB_ID_COMPAT_MATH_START[0..p5.PB_ID_COMPAT_MATH_START.len], cp); }
    if (name == "ID_Continue") { return ucdRangeContains(p6.PB_ID_CONTINUE[0..p6.PB_ID_CONTINUE.len], cp); }
    if (name == "ID_Start") { return ucdRangeContains(p7.PB_ID_START[0..p7.PB_ID_START.len], cp); }
    if (name == "Ideographic") { return ucdRangeContains(p7.PB_IDEOGRAPHIC[0..p7.PB_IDEOGRAPHIC.len], cp); }
    if (name == "InCB") { return ucdRangeContains(p7.PB_INCB[0..p7.PB_INCB.len], cp); }
    if (name == "Join_Control") { return ucdRangeContains(p7.PB_JOIN_CONTROL[0..p7.PB_JOIN_CONTROL.len], cp); }
    if (name == "Logical_Order_Exception") { return ucdRangeContains(p7.PB_LOGICAL_ORDER_EXCEPTION[0..p7.PB_LOGICAL_ORDER_EXCEPTION.len], cp); }
    if (name == "Lowercase") { return ucdRangeContains(p8.PB_LOWERCASE[0..p8.PB_LOWERCASE.len], cp); }
    if (name == "Math") { return ucdRangeContains(p8.PB_MATH[0..p8.PB_MATH.len], cp); }
    if (name == "Modifier_Combining_Mark") { return ucdRangeContains(p8.PB_MODIFIER_COMBINING_MARK[0..p8.PB_MODIFIER_COMBINING_MARK.len], cp); }
    if (name == "Noncharacter_Code_Point") { return ucdRangeContains(p8.PB_NONCHARACTER_CODE_POINT[0..p8.PB_NONCHARACTER_CODE_POINT.len], cp); }
    if (name == "Other_Alphabetic") { return ucdRangeContains(p8.PB_OTHER_ALPHABETIC[0..p8.PB_OTHER_ALPHABETIC.len], cp); }
    if (name == "Other_Default_Ignorable_Code_Point") { return ucdRangeContains(p8.PB_OTHER_DEFAULT_IGNORABLE_CODE_POINT[0..p8.PB_OTHER_DEFAULT_IGNORABLE_CODE_POINT.len], cp); }
    if (name == "Other_Grapheme_Extend") { return ucdRangeContains(p8.PB_OTHER_GRAPHEME_EXTEND[0..p8.PB_OTHER_GRAPHEME_EXTEND.len], cp); }
    if (name == "Other_ID_Continue") { return ucdRangeContains(p8.PB_OTHER_ID_CONTINUE[0..p8.PB_OTHER_ID_CONTINUE.len], cp); }
    if (name == "Other_ID_Start") { return ucdRangeContains(p8.PB_OTHER_ID_START[0..p8.PB_OTHER_ID_START.len], cp); }
    if (name == "Other_Lowercase") { return ucdRangeContains(p8.PB_OTHER_LOWERCASE[0..p8.PB_OTHER_LOWERCASE.len], cp); }
    if (name == "Other_Math") { return ucdRangeContains(p8.PB_OTHER_MATH[0..p8.PB_OTHER_MATH.len], cp); }
    if (name == "Other_Uppercase") { return ucdRangeContains(p8.PB_OTHER_UPPERCASE[0..p8.PB_OTHER_UPPERCASE.len], cp); }
    if (name == "Pattern_Syntax") { return ucdRangeContains(p8.PB_PATTERN_SYNTAX[0..p8.PB_PATTERN_SYNTAX.len], cp); }
    if (name == "Pattern_White_Space") { return ucdRangeContains(p8.PB_PATTERN_WHITE_SPACE[0..p8.PB_PATTERN_WHITE_SPACE.len], cp); }
    if (name == "Prepended_Concatenation_Mark") { return ucdRangeContains(p8.PB_PREPENDED_CONCATENATION_MARK[0..p8.PB_PREPENDED_CONCATENATION_MARK.len], cp); }
    if (name == "Quotation_Mark") { return ucdRangeContains(p9.PB_QUOTATION_MARK[0..p9.PB_QUOTATION_MARK.len], cp); }
    if (name == "Radical") { return ucdRangeContains(p9.PB_RADICAL[0..p9.PB_RADICAL.len], cp); }
    if (name == "Regional_Indicator") { return ucdRangeContains(p9.PB_REGIONAL_INDICATOR[0..p9.PB_REGIONAL_INDICATOR.len], cp); }
    if (name == "Sentence_Terminal") { return ucdRangeContains(p9.PB_SENTENCE_TERMINAL[0..p9.PB_SENTENCE_TERMINAL.len], cp); }
    if (name == "Soft_Dotted") { return ucdRangeContains(p9.PB_SOFT_DOTTED[0..p9.PB_SOFT_DOTTED.len], cp); }
    if (name == "Terminal_Punctuation") { return ucdRangeContains(p9.PB_TERMINAL_PUNCTUATION[0..p9.PB_TERMINAL_PUNCTUATION.len], cp); }
    if (name == "Unified_Ideograph") { return ucdRangeContains(p9.PB_UNIFIED_IDEOGRAPH[0..p9.PB_UNIFIED_IDEOGRAPH.len], cp); }
    if (name == "Uppercase") { return ucdRangeContains(p9.PB_UPPERCASE[0..p9.PB_UPPERCASE.len], cp); }
    if (name == "Variation_Selector") { return ucdRangeContains(p9.PB_VARIATION_SELECTOR[0..p9.PB_VARIATION_SELECTOR.len], cp); }
    if (name == "White_Space") { return ucdRangeContains(p9.PB_WHITE_SPACE[0..p9.PB_WHITE_SPACE.len], cp); }
    if (name == "XID_Continue") { return ucdRangeContains(p10.PB_XID_CONTINUE[0..p10.PB_XID_CONTINUE.len], cp); }
    if (name == "XID_Start") { return ucdRangeContains(p11.PB_XID_START[0..p11.PB_XID_START.len], cp); }
    return false;
}
