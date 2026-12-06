// Type definitions for CP

export class CodepointRange {
    start: u21,
    end: u21,
}

export enum Category {
    Cc,
    Cf,
    P,
    S,
    Z,
    Other
}

export fn inRanges(ranges: &[]CodepointRange, cp: u21): bool;
export fn isAny(cp: u21): bool;
export fn isCc(cp: u21): bool;
export fn isCf(cp: u21): bool;
export fn isP(cp: u21): bool;
export fn isS(cp: u21): bool;
export fn isZ(cp: u21): bool;
export fn classify(cp: u21): Category;
export fn anyCodepointMatches(s: &[]u8, pred: (u21) => bool): bool;
export fn testAny(s: &[]u8): bool;
export fn testCc(s: &[]u8): bool;
export fn testCf(s: &[]u8): bool;
export fn testP(s: &[]u8): bool;
export fn testS(s: &[]u8): bool;
export fn testZ(s: &[]u8): bool;
export class Any {
    fn testChar(cp: u21): bool;
    fn testStr(s: &[]u8): bool;
}

export class Cc {
    fn testChar(cp: u21): bool;
    fn testStr(s: &[]u8): bool;
}

export class Cf {
    fn testChar(cp: u21): bool;
    fn testStr(s: &[]u8): bool;
}

export class P {
    fn testChar(cp: u21): bool;
    fn testStr(s: &[]u8): bool;
}

export class S {
    fn testChar(cp: u21): bool;
    fn testStr(s: &[]u8): bool;
}

export class Z {
    fn testChar(cp: u21): bool;
    fn testStr(s: &[]u8): bool;
}

