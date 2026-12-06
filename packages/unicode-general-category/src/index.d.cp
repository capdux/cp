// Type definitions for CP

import { GeneralCategory, CategoryRange, categoryAbbreviation, abbreviation, categoryFromAbbreviation, isLetter, isMark, isNumber, isPunctuation, isSymbol, isSeparator, isOther } from "./category.cp";
import { GENERAL_CATEGORY_PART1, GENERAL_CATEGORY_PART1_LEN, PART1_MAX_CODEPOINT } from "./tables_part1.cp";
import { GENERAL_CATEGORY_PART2, GENERAL_CATEGORY_PART2_LEN } from "./tables_part2.cp";
export fn binarySearchPart1(codepoint: u32): GeneralCategory;
export fn binarySearchPart2(codepoint: u32): GeneralCategory;
export fn getGeneralCategory(chr: u32): GeneralCategory;
export fn get_general_category(chr: u32): GeneralCategory;
export fn getGeneralCategoryAbbreviation(chr: u32): string;
export fn lookupCategoryRange(codepoint: u32): CategoryRange?;
