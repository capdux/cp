// Type definitions for CP

export class Location {
    line: usize,
    column: usize,
    character: usize,
}

export class LocateOptions {
    start_index: usize,
    offset_line: usize,
    offset_column: usize,
}

export class CroppedLine {
    line: []u8,
    column: usize,
}

export class Property {
    name: []u8,
    value: PropertyValue,
}

export class Node {
    kind: NodeKind,
    tag_name: ([]u8)?,
    properties: std.ArrayListUnmanaged(Property),
    children: std.ArrayListUnmanaged(*Node),
    value: ([]u8)?,
    metadata: ([]u8)?,
    fn create(alloc: std.mem.Allocator, kind: NodeKind, tag_name: (&[]u8)?, val: (&[]u8)?): !&mut Node;
    fn getProperty(name: &[]u8): PropertyValue?;
    fn destroy(_: auto, alloc: std.mem.Allocator);
}

export fn isValidNameChar(c: u8): bool;
export fn isWhitespace(c: u8): bool;
export fn isQuoteMark(c: u8): bool;
export fn hasNonWhitespace(s: &[]u8): bool;
export fn isDoctype(s: &[]u8): bool;
export fn locate(source: &[]u8, index: usize, options: LocateOptions): Location?;
export fn cropLine(alloc: std.mem.Allocator, line: &[]u8, column: usize): !CroppedLine;
export fn getSnippet(alloc: std.mem.Allocator, source: &[]u8, line: usize, column: usize): ![]u8;
export class Parser {
    alloc: std.mem.Allocator,
    source: &[]u8,
    pos: usize,
    header: std.ArrayListUnmanaged(u8),
    stack: std.ArrayListUnmanaged(*Node),
    current: (&mut Node)?,
    root: (&mut Node)?,
    fn allowSpaces(_: auto);
    fn getName(_: auto): &[]u8;
    fn getAttributeValue(_: auto): ![]u8;
    fn getAttribute(_: auto): !Property?;
    fn stepNeutral(_: auto): !ParserState;
    fn stepTag(_: auto): !ParserState;
}

export fn parse(alloc: std.mem.Allocator, source: &[]u8): &mut Node ! SvgParseError;
