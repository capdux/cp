// Source: npm/uc.micro@3.0.0 (https://github.com/markdown-it/uc.micro, MIT) | Upstream LOC: 8 -> CP LOC: 9 (112.5%)
const std = @import("std");
import { getGeneralCategoryAbbreviation } from "../../unicode-general-category/src/index.cp";
pub fn isAny(cp: u21): bool { return cp <= 0x10FFFF; }
pub fn isCc(cp: u21): bool { return std.mem.eql(u8, getGeneralCategoryAbbreviation(cp), "Cc"); }
pub fn isCf(cp: u21): bool { return std.mem.eql(u8, getGeneralCategoryAbbreviation(cp), "Cf"); }
pub fn isP(cp: u21): bool { const a = getGeneralCategoryAbbreviation(cp); return a.len > 0 && a[0] == 'P'; }
pub fn isS(cp: u21): bool { const a = getGeneralCategoryAbbreviation(cp); return a.len > 0 && a[0] == 'S'; }
pub fn isZ(cp: u21): bool { const a = getGeneralCategoryAbbreviation(cp); return a.len > 0 && a[0] == 'Z'; }