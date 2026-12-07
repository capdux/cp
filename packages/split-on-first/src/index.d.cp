// Type definitions for CP

import { RegexLite } from "../../regex-lite/src/index.cp";
export class SplitPair {
    first: &[]u8,
    rest: &[]u8,
}

export fn splitOnFirst(input: &[]u8, separator: &[]u8): SplitPair?;
export fn splitOnFirstRegex(input: &[]u8, pattern: &[]u8): SplitPair?;
