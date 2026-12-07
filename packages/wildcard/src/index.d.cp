// Type definitions for CP

export enum PartKind {
    exact,
    any,
    pattern
}

export class WildcardPart {
    kind: PartKind,
    raw: &[]u8,
}

export class WildcardEntry {
    key: &[]u8,
    value: &[]u8,
}

export fn matchHere(pat: &[]u8, str: &[]u8): bool;
export fn matchWildPart(pat: &[]u8, str: &[]u8): bool;
export fn classifyPart(part: &[]u8): WildcardPart;
export fn splitParts(alloc: std.mem.Allocator, text: &[]u8, sep: (&[]u8)?): ![]&[]u8;
export class WildcardMatcher {
    alloc: std.mem.Allocator,
    text: &[]u8,
    has_wild: bool,
    separator: (&[]u8)?,
    parts: []WildcardPart,
    fn init(alloc: std.mem.Allocator, text: &[]u8, separator: (&[]u8)?): !WildcardMatcher;
    fn deinit();
    fn matchString(alloc: std.mem.Allocator, input: &[]u8): !([]&[]u8)?;
    fn isMatch(input: &[]u8): !bool;
    fn matchArray(alloc: std.mem.Allocator, items: &[]&[]u8): ![]&[]u8;
    fn matchEntries(alloc: std.mem.Allocator, entries: &[]WildcardEntry): ![]WildcardEntry;
}

export fn wildcard(alloc: std.mem.Allocator, pattern: &[]u8, input: &[]u8, separator: (&[]u8)?): !([]&[]u8)?;
