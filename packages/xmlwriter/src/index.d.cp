// Type definitions for CP

export class Options {
    use_single_quote: bool,
    indent: Indent,
    attributes_indent: Indent,
    fn default(): Options;
}

export enum State {
    empty,
    document,
    attributes
}

export class DepthData {
    start: usize,
    end: usize,
    has_children: bool,
}

export class XmlWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    state: State,
    preserve_whitespaces: bool,
    depth_stack: std.ArrayList(DepthData),
    opt: Options,
    fn init(allocator: std.mem.Allocator, opt: Options): XmlWriter;
    fn withCapacity(allocator: std.mem.Allocator, capacity: usize, opt: Options): XmlWriter ! XmlWriterError;
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn depth(): usize;
    fn writeDeclaration(_: auto): void ! XmlWriterError;
    fn writeComment(_: auto, text: &[]u8): void ! XmlWriterError;
    fn writeCommentFmt(_: auto, comptime fmt: &[]u8, args: auto): void ! XmlWriterError;
    fn startElement(_: auto, name: &[]u8): void ! XmlWriterError;
    fn writeAttribute(_: auto, name: &[]u8, value: &[]u8): void ! XmlWriterError;
    fn writeAttributeFmt(_: auto, name: &[]u8, comptime fmt: &[]u8, args: auto): void ! XmlWriterError;
    fn writeAttributeInt(_: auto, name: &[]u8, value: i64): void ! XmlWriterError;
    fn writeAttributeFloat(_: auto, name: &[]u8, value: f64): void ! XmlWriterError;
    fn writeAttributeRaw(_: auto, name: &[]u8, ctx: auto, f: (@TypeOf(ctx), std.mem.Allocator, &mut std.ArrayList(u8)) => void ! AnyErr): void ! XmlWriterError;
    fn writeAttributePrefix(_: auto, name: &[]u8): void ! XmlWriterError;
    fn escapeAttributeValue(_: auto, start_offset: usize): void ! XmlWriterError;
    fn setPreserveWhitespaces(_: auto, preserve: bool);
    fn preserveWhitespaces(): bool;
    fn writeText(_: auto, text: &[]u8): void ! XmlWriterError;
    fn writeTextFmt(_: auto, comptime fmt: &[]u8, args: auto): void ! XmlWriterError;
    fn escapeText(_: auto, start_offset: usize): void ! XmlWriterError;
    fn endElement(_: auto): void ! XmlWriterError;
    fn endDocument(_: auto): []u8 ! XmlWriterError;
    fn pushByte(_: auto, c: u8): void ! XmlWriterError;
    fn pushStr(_: auto, text: &[]u8): void ! XmlWriterError;
    fn getQuoteChar(): u8;
    fn writeQuote(_: auto): void ! XmlWriterError;
    fn writeOpenElement(_: auto): void ! XmlWriterError;
    fn writeNodeIndent(_: auto): void ! XmlWriterError;
    fn writeIndent(_: auto, d: usize, indent: Indent): void ! XmlWriterError;
    fn writeNewLine(_: auto): void ! XmlWriterError;
}

