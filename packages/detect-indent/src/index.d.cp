// Type definitions for CP

export enum IndentType {
    space,
    tab
}

export fn indentTypeToString(kind: IndentType): &[]u8;
export class Indent {
    kind: IndentType?,
    kindName: (&[]u8)?,
    amount: usize,
    indent: []u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DecodedIndentsKey {
    kind: IndentType,
    amount: usize,
}

export class IndentStat {
    usedCount: usize,
    weight: usize,
}

export class IndentMapEntry {
    key: []u8,
    stat: IndentStat,
}

export fn shouldIgnoreSingleSpace(ignoreSingleSpaces: bool, indentKind: IndentType, value: usize): bool;
export fn encodeIndentsKey(allocator: std.mem.Allocator, indentKind: IndentType, indentAmount: usize): ![]u8;
export fn decodeIndentsKey(indentsKey: &[]u8): !DecodedIndentsKey;
export fn makeIndentString(allocator: std.mem.Allocator, kind: IndentType, amount: usize): ![]u8;
export class LeadingMatch {
    len: usize,
    kind: IndentType,
}

export fn matchLeadingIndent(line: &[]u8): LeadingMatch?;
export fn findEntryIndex(entries: &[]IndentMapEntry, key: &[]u8): usize?;
export fn freeEntries(allocator: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(IndentMapEntry));
export fn makeIndentsMap(allocator: std.mem.Allocator, text: &[]u8, ignoreSingleSpaces: bool): !std.ArrayListUnmanaged(IndentMapEntry);
export fn getMostUsedKey(indents: &[]IndentMapEntry): (&[]u8)?;
export fn detectIndent(allocator: std.mem.Allocator, text: &[]u8): !Indent;
