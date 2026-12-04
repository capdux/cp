// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Unicode General Category dispatcher (Unicode 16.0.0, 1:1 port of `unicode_tables/general_category.rs`).
const FEATURE_UNICODE_GENCAT: bool = true;

import { UcdRange, ucdRangeContains } from "./types.cp";
import * as p1 from "./general_category_p1.cp";
export * from "./general_category_p1.cp";
import * as p2 from "./general_category_p2.cp";
export * from "./general_category_p2.cp";
import * as p3 from "./general_category_p3.cp";
export * from "./general_category_p3.cp";
import * as p4 from "./general_category_p4.cp";
export * from "./general_category_p4.cp";
import * as p5 from "./general_category_p5.cp";
export * from "./general_category_p5.cp";
import * as p6 from "./general_category_p6.cp";
export * from "./general_category_p6.cp";

/// Looks up a `Unicode General Category` range table by canonical Unicode value name.
/// Note: for split tables, use `lookupGeneralCategoryContains` to query across all parts.
@cfg(FEATURE_UNICODE_GENCAT)
pub fn lookupGeneralCategory(name: string): ([]const UcdRange)? {
    if (name == "Cased_Letter") { return p1.GC_CASED_LETTER[0..p1.GC_CASED_LETTER.len]; }
    if (name == "Close_Punctuation") { return p1.GC_CLOSE_PUNCTUATION[0..p1.GC_CLOSE_PUNCTUATION.len]; }
    if (name == "Connector_Punctuation") { return p1.GC_CONNECTOR_PUNCTUATION[0..p1.GC_CONNECTOR_PUNCTUATION.len]; }
    if (name == "Control") { return p1.GC_CONTROL[0..p1.GC_CONTROL.len]; }
    if (name == "Currency_Symbol") { return p1.GC_CURRENCY_SYMBOL[0..p1.GC_CURRENCY_SYMBOL.len]; }
    if (name == "Dash_Punctuation") { return p1.GC_DASH_PUNCTUATION[0..p1.GC_DASH_PUNCTUATION.len]; }
    if (name == "Decimal_Number") { return p1.GC_DECIMAL_NUMBER[0..p1.GC_DECIMAL_NUMBER.len]; }
    if (name == "Enclosing_Mark") { return p1.GC_ENCLOSING_MARK[0..p1.GC_ENCLOSING_MARK.len]; }
    if (name == "Final_Punctuation") { return p1.GC_FINAL_PUNCTUATION[0..p1.GC_FINAL_PUNCTUATION.len]; }
    if (name == "Format") { return p1.GC_FORMAT[0..p1.GC_FORMAT.len]; }
    if (name == "Initial_Punctuation") { return p1.GC_INITIAL_PUNCTUATION[0..p1.GC_INITIAL_PUNCTUATION.len]; }
    if (name == "Letter") { return p1.GC_LETTER[0..p1.GC_LETTER.len]; }
    if (name == "Letter_Number") { return p1.GC_LETTER_NUMBER[0..p1.GC_LETTER_NUMBER.len]; }
    if (name == "Line_Separator") { return p1.GC_LINE_SEPARATOR[0..p1.GC_LINE_SEPARATOR.len]; }
    if (name == "Lowercase_Letter") { return p2.GC_LOWERCASE_LETTER[0..p2.GC_LOWERCASE_LETTER.len]; }
    if (name == "Mark") { return p2.GC_MARK[0..p2.GC_MARK.len]; }
    if (name == "Math_Symbol") { return p2.GC_MATH_SYMBOL[0..p2.GC_MATH_SYMBOL.len]; }
    if (name == "Modifier_Letter") { return p2.GC_MODIFIER_LETTER[0..p2.GC_MODIFIER_LETTER.len]; }
    if (name == "Modifier_Symbol") { return p2.GC_MODIFIER_SYMBOL[0..p2.GC_MODIFIER_SYMBOL.len]; }
    if (name == "Nonspacing_Mark") { return p3.GC_NONSPACING_MARK[0..p3.GC_NONSPACING_MARK.len]; }
    if (name == "Number") { return p3.GC_NUMBER[0..p3.GC_NUMBER.len]; }
    if (name == "Open_Punctuation") { return p3.GC_OPEN_PUNCTUATION[0..p3.GC_OPEN_PUNCTUATION.len]; }
    if (name == "Other") { return p3.GC_OTHER[0..p3.GC_OTHER.len]; }
    if (name == "Other_Letter") { return p4.GC_OTHER_LETTER[0..p4.GC_OTHER_LETTER.len]; }
    if (name == "Other_Number") { return p4.GC_OTHER_NUMBER[0..p4.GC_OTHER_NUMBER.len]; }
    if (name == "Other_Punctuation") { return p4.GC_OTHER_PUNCTUATION[0..p4.GC_OTHER_PUNCTUATION.len]; }
    if (name == "Other_Symbol") { return p4.GC_OTHER_SYMBOL[0..p4.GC_OTHER_SYMBOL.len]; }
    if (name == "Paragraph_Separator") { return p4.GC_PARAGRAPH_SEPARATOR[0..p4.GC_PARAGRAPH_SEPARATOR.len]; }
    if (name == "Private_Use") { return p4.GC_PRIVATE_USE[0..p4.GC_PRIVATE_USE.len]; }
    if (name == "Punctuation") { return p4.GC_PUNCTUATION[0..p4.GC_PUNCTUATION.len]; }
    if (name == "Separator") { return p4.GC_SEPARATOR[0..p4.GC_SEPARATOR.len]; }
    if (name == "Space_Separator") { return p4.GC_SPACE_SEPARATOR[0..p4.GC_SPACE_SEPARATOR.len]; }
    if (name == "Spacing_Mark") { return p4.GC_SPACING_MARK[0..p4.GC_SPACING_MARK.len]; }
    if (name == "Symbol") { return p5.GC_SYMBOL[0..p5.GC_SYMBOL.len]; }
    if (name == "Titlecase_Letter") { return p5.GC_TITLECASE_LETTER[0..p5.GC_TITLECASE_LETTER.len]; }
    if (name == "Unassigned") { return p5.GC_UNASSIGNED[0..p5.GC_UNASSIGNED.len]; }
    if (name == "Uppercase_Letter") { return p6.GC_UPPERCASE_LETTER[0..p6.GC_UPPERCASE_LETTER.len]; }
    return null;
}

/// Returns `true` if `cp` belongs to the `Unicode General Category` property value `name`.
@cfg(FEATURE_UNICODE_GENCAT)
pub fn lookupGeneralCategoryContains(name: string, cp: u32): bool {
    if (name == "Cased_Letter") { return ucdRangeContains(p1.GC_CASED_LETTER[0..p1.GC_CASED_LETTER.len], cp); }
    if (name == "Close_Punctuation") { return ucdRangeContains(p1.GC_CLOSE_PUNCTUATION[0..p1.GC_CLOSE_PUNCTUATION.len], cp); }
    if (name == "Connector_Punctuation") { return ucdRangeContains(p1.GC_CONNECTOR_PUNCTUATION[0..p1.GC_CONNECTOR_PUNCTUATION.len], cp); }
    if (name == "Control") { return ucdRangeContains(p1.GC_CONTROL[0..p1.GC_CONTROL.len], cp); }
    if (name == "Currency_Symbol") { return ucdRangeContains(p1.GC_CURRENCY_SYMBOL[0..p1.GC_CURRENCY_SYMBOL.len], cp); }
    if (name == "Dash_Punctuation") { return ucdRangeContains(p1.GC_DASH_PUNCTUATION[0..p1.GC_DASH_PUNCTUATION.len], cp); }
    if (name == "Decimal_Number") { return ucdRangeContains(p1.GC_DECIMAL_NUMBER[0..p1.GC_DECIMAL_NUMBER.len], cp); }
    if (name == "Enclosing_Mark") { return ucdRangeContains(p1.GC_ENCLOSING_MARK[0..p1.GC_ENCLOSING_MARK.len], cp); }
    if (name == "Final_Punctuation") { return ucdRangeContains(p1.GC_FINAL_PUNCTUATION[0..p1.GC_FINAL_PUNCTUATION.len], cp); }
    if (name == "Format") { return ucdRangeContains(p1.GC_FORMAT[0..p1.GC_FORMAT.len], cp); }
    if (name == "Initial_Punctuation") { return ucdRangeContains(p1.GC_INITIAL_PUNCTUATION[0..p1.GC_INITIAL_PUNCTUATION.len], cp); }
    if (name == "Letter") { return ucdRangeContains(p1.GC_LETTER[0..p1.GC_LETTER.len], cp); }
    if (name == "Letter_Number") { return ucdRangeContains(p1.GC_LETTER_NUMBER[0..p1.GC_LETTER_NUMBER.len], cp); }
    if (name == "Line_Separator") { return ucdRangeContains(p1.GC_LINE_SEPARATOR[0..p1.GC_LINE_SEPARATOR.len], cp); }
    if (name == "Lowercase_Letter") { return ucdRangeContains(p2.GC_LOWERCASE_LETTER[0..p2.GC_LOWERCASE_LETTER.len], cp); }
    if (name == "Mark") { return ucdRangeContains(p2.GC_MARK[0..p2.GC_MARK.len], cp); }
    if (name == "Math_Symbol") { return ucdRangeContains(p2.GC_MATH_SYMBOL[0..p2.GC_MATH_SYMBOL.len], cp); }
    if (name == "Modifier_Letter") { return ucdRangeContains(p2.GC_MODIFIER_LETTER[0..p2.GC_MODIFIER_LETTER.len], cp); }
    if (name == "Modifier_Symbol") { return ucdRangeContains(p2.GC_MODIFIER_SYMBOL[0..p2.GC_MODIFIER_SYMBOL.len], cp); }
    if (name == "Nonspacing_Mark") { return ucdRangeContains(p3.GC_NONSPACING_MARK[0..p3.GC_NONSPACING_MARK.len], cp); }
    if (name == "Number") { return ucdRangeContains(p3.GC_NUMBER[0..p3.GC_NUMBER.len], cp); }
    if (name == "Open_Punctuation") { return ucdRangeContains(p3.GC_OPEN_PUNCTUATION[0..p3.GC_OPEN_PUNCTUATION.len], cp); }
    if (name == "Other") { return ucdRangeContains(p3.GC_OTHER[0..p3.GC_OTHER.len], cp); }
    if (name == "Other_Letter") { return ucdRangeContains(p4.GC_OTHER_LETTER[0..p4.GC_OTHER_LETTER.len], cp); }
    if (name == "Other_Number") { return ucdRangeContains(p4.GC_OTHER_NUMBER[0..p4.GC_OTHER_NUMBER.len], cp); }
    if (name == "Other_Punctuation") { return ucdRangeContains(p4.GC_OTHER_PUNCTUATION[0..p4.GC_OTHER_PUNCTUATION.len], cp); }
    if (name == "Other_Symbol") { return ucdRangeContains(p4.GC_OTHER_SYMBOL[0..p4.GC_OTHER_SYMBOL.len], cp); }
    if (name == "Paragraph_Separator") { return ucdRangeContains(p4.GC_PARAGRAPH_SEPARATOR[0..p4.GC_PARAGRAPH_SEPARATOR.len], cp); }
    if (name == "Private_Use") { return ucdRangeContains(p4.GC_PRIVATE_USE[0..p4.GC_PRIVATE_USE.len], cp); }
    if (name == "Punctuation") { return ucdRangeContains(p4.GC_PUNCTUATION[0..p4.GC_PUNCTUATION.len], cp); }
    if (name == "Separator") { return ucdRangeContains(p4.GC_SEPARATOR[0..p4.GC_SEPARATOR.len], cp); }
    if (name == "Space_Separator") { return ucdRangeContains(p4.GC_SPACE_SEPARATOR[0..p4.GC_SPACE_SEPARATOR.len], cp); }
    if (name == "Spacing_Mark") { return ucdRangeContains(p4.GC_SPACING_MARK[0..p4.GC_SPACING_MARK.len], cp); }
    if (name == "Symbol") { return ucdRangeContains(p5.GC_SYMBOL[0..p5.GC_SYMBOL.len], cp); }
    if (name == "Titlecase_Letter") { return ucdRangeContains(p5.GC_TITLECASE_LETTER[0..p5.GC_TITLECASE_LETTER.len], cp); }
    if (name == "Unassigned") { return ucdRangeContains(p5.GC_UNASSIGNED[0..p5.GC_UNASSIGNED.len], cp); }
    if (name == "Uppercase_Letter") { return ucdRangeContains(p6.GC_UPPERCASE_LETTER[0..p6.GC_UPPERCASE_LETTER.len], cp); }
    return false;
}
