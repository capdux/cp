// Type definitions for CP

export class CodeRange {
    lo: u21,
    hi: u21,
}

export fn inRanges(cp: u21, ranges: &[]CodeRange): bool;
export fn isIdentifierStart(cp: u21): bool;
export fn isIdentifierPart(cp: u21): bool;
export fn isProperty(str: &[]u8): bool;
