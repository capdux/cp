// Type definitions for CP

import { isAlpha } from "cap:ascii";
export class PathRootMatch {
    root: &[]u8,
    device: &[]u8,
    sep: &[]u8,
}

export fn isSlash(c: u8): bool;
export fn pathRootRegex(): &[]u8;
export fn matchPathRoot(filepath: &[]u8): PathRootMatch;
export fn execPathRoot(filepath: &[]u8): &[]u8;
