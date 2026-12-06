// Source: crates.io/unicode-general-category@1.1.0 (https://github.com/yeslogic/unicode-general-category, Apache-2.0) | Upstream LOC: 4229 -> CP LOC: 4470 (105.7%)
//
// Look up the general category for a Unicode scalar value (Unicode 16.0.0).
//
// Ported 1:1 from `unicode-general-category@1.1.0` (`src/lib.rs`, `src/category.rs`, `src/tables.rs`).

import { GeneralCategory, CategoryRange, categoryAbbreviation, abbreviation, categoryFromAbbreviation, isLetter, isMark, isNumber, isPunctuation, isSymbol, isSeparator, isOther } from "./category.cp";
import { GENERAL_CATEGORY_PART1, GENERAL_CATEGORY_PART1_LEN, PART1_MAX_CODEPOINT } from "./tables_part1.cp";
import { GENERAL_CATEGORY_PART2, GENERAL_CATEGORY_PART2_LEN } from "./tables_part2.cp";

export {
    GeneralCategory,
    CategoryRange,
    categoryAbbreviation,
    abbreviation,
    categoryFromAbbreviation,
    isLetter,
    isMark,
    isNumber,
    isPunctuation,
    isSymbol,
    isSeparator,
    isOther,
} from "./category.cp";

export {
    GENERAL_CATEGORY_PART1,
    GENERAL_CATEGORY_PART1_LEN,
    PART1_MAX_CODEPOINT,
} from "./tables_part1.cp";

export {
    GENERAL_CATEGORY_PART2,
    GENERAL_CATEGORY_PART2_LEN,
} from "./tables_part2.cp";

/// The major version of Unicode that this version of `unicode-general-category` was generated from.
pub const UNICODE_VERSION_MAJOR: u64 = 16;

/// The minor version of Unicode that this version of `unicode-general-category` was generated from.
pub const UNICODE_VERSION_MINOR: u64 = 0;

/// The patch version of Unicode that this version of `unicode-general-category` was generated from.
pub const UNICODE_VERSION_PATCH: u64 = 0;

/// The version of [Unicode](http://www.unicode.org/)
/// that this version of `unicode-general-category` was generated from: `(16, 0, 0)`.
pub const UNICODE_VERSION: [3]u64 = [16, 0, 0];

/// Highest valid Unicode code point (`U+10FFFF`).
pub const LAST_CODEPOINT: u32 = 0x10FFFF;

fn binarySearchPart1(codepoint: u32): GeneralCategory {
    let lo: usize = 0;
    let hi: usize = GENERAL_CATEGORY_PART1_LEN;
    while (lo < hi) {
        const mid: usize = lo + ((hi - lo) >> 1);
        const entry = GENERAL_CATEGORY_PART1[mid];
        if (codepoint < entry.start) {
            hi = mid;
        } else if (codepoint > entry.end) {
            lo = mid + 1;
        } else {
            return entry.category;
        }
    }
    return GeneralCategory.PrivateUse;
}

fn binarySearchPart2(codepoint: u32): GeneralCategory {
    let lo: usize = 0;
    let hi: usize = GENERAL_CATEGORY_PART2_LEN;
    while (lo < hi) {
        const mid: usize = lo + ((hi - lo) >> 1);
        const entry = GENERAL_CATEGORY_PART2[mid];
        if (codepoint < entry.start) {
            hi = mid;
        } else if (codepoint > entry.end) {
            lo = mid + 1;
        } else {
            return entry.category;
        }
    }
    return GeneralCategory.PrivateUse;
}

/// Look up the general category for a Unicode scalar value (`u32` code point).
///
/// Mirrors `unicode_general_category::get_general_category(chr: char) -> GeneralCategory`.
pub fn getGeneralCategory(chr: u32): GeneralCategory {
    if (chr > LAST_CODEPOINT) {
        return GeneralCategory.PrivateUse;
    }
    if (chr <= PART1_MAX_CODEPOINT) {
        return binarySearchPart1(chr);
    }
    return binarySearchPart2(chr);
}

/// Snake-case alias for `getGeneralCategory` matching the upstream Rust API name.
pub fn get_general_category(chr: u32): GeneralCategory {
    return getGeneralCategory(chr);
}

/// Convenience helper: returns the two-letter abbreviation for `chr`'s general category.
pub fn getGeneralCategoryAbbreviation(chr: u32): string {
    return categoryAbbreviation(getGeneralCategory(chr));
}

/// Look up the full `CategoryRange` entry containing `codepoint`, or `null` if out of range.
pub fn lookupCategoryRange(codepoint: u32): CategoryRange? {
    if (codepoint > LAST_CODEPOINT) {
        return null;
    }
    if (codepoint <= PART1_MAX_CODEPOINT) {
        let lo: usize = 0;
        let hi: usize = GENERAL_CATEGORY_PART1_LEN;
        while (lo < hi) {
            const mid: usize = lo + ((hi - lo) >> 1);
            const entry = GENERAL_CATEGORY_PART1[mid];
            if (codepoint < entry.start) {
                hi = mid;
            } else if (codepoint > entry.end) {
                lo = mid + 1;
            } else {
                return entry;
            }
        }
        return null;
    }
    let lo: usize = 0;
    let hi: usize = GENERAL_CATEGORY_PART2_LEN;
    while (lo < hi) {
        const mid: usize = lo + ((hi - lo) >> 1);
        const entry = GENERAL_CATEGORY_PART2[mid];
        if (codepoint < entry.start) {
            hi = mid;
        } else if (codepoint > entry.end) {
            lo = mid + 1;
        } else {
            return entry;
        }
    }
    return null;
}
