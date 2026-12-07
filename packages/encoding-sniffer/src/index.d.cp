// Type definitions for CP

export fn isSpaceCharacter(c: u8): bool;
export fn isEndOfUnquotedAttributeValue(c: u8): bool;
export fn isAsciiAlpha(c: u8): bool;
export fn isQuote(c: u8): bool;
export fn toLowerAsciiByte(c: u8): u8;
export fn labelToName(raw_label: &[]u8): (&[]u8)?;
export class SnifferOptions {
    max_bytes: usize,
    user_encoding: (&[]u8)?,
    transport_layer_encoding_label: (&[]u8)?,
    default_encoding: (&[]u8)?,
}

export class Sniffer {
    alloc: std.mem.Allocator,
    max_bytes: usize,
    offset: usize,
    state: State,
    section_index: usize,
    attrib_type: AttribType,
    got_pragma: bool?,
    needs_pragma: ([]u8)?,
    in_meta_tag: bool,
    quote_character: u8,
    attribute_value: std.ArrayListUnmanaged(u8),
    encoding: &[]u8,
    result_type: ResultType,
    fn init(alloc: std.mem.Allocator, options: SnifferOptions): Sniffer;
    fn deinit(_: auto);
    fn clearNeedsPragma(_: auto);
    fn setResult(_: auto, label: &[]u8, rtype: ResultType);
    fn stateBegin(_: auto, c: u8);
    fn stateBeginLT(_: auto, c: u8);
    fn stateUTF16BE_XML_PREFIX(_: auto, c: u8);
    fn stateUTF16LE_XML_PREFIX(_: auto, c: u8);
    fn stateBOM16LE(_: auto, c: u8);
    fn stateBOM16BE(_: auto, c: u8);
    fn stateBOM8(_: auto, c: u8);
    fn stateBeforeTag(_: auto, c: u8);
    fn stateBeforeTagName(_: auto, c: u8);
    fn stateBeforeCloseTagName(_: auto, c: u8);
    fn stateCommentStart(_: auto, c: u8);
    fn stateCommentEnd(_: auto, c: u8);
    fn stateWeirdTag(_: auto, c: u8);
    fn advanceSectionIC(_: auto, section: &[]u8, c: u8): bool;
    fn advanceSection(_: auto, section: &[]u8, c: u8): bool;
    fn stateTagNameMeta(_: auto, c: u8);
    fn stateTagNameOther(_: auto, c: u8);
    fn stateBeforeAttribute(_: auto, c: u8);
    fn handleMetaAttrib(_: auto, c: u8, section: &[]u8, atype: AttribType);
    fn stateMetaAttribHttpEquiv(_: auto, c: u8);
    fn stateMetaAttribC(_: auto, c: u8);
    fn stateMetaAttribCharset(_: auto, c: u8);
    fn stateMetaAttribContent(_: auto, c: u8);
    fn stateMetaAttribAfterName(_: auto, c: u8);
    fn stateAnyAttribName(_: auto, c: u8);
    fn stateAfterAttributeName(_: auto, c: u8);
    fn stateBeforeAttributeValue(_: auto, c: u8);
    fn stateMetaAttribHttpEquivValue(_: auto, c: u8);
    fn handleMetaContentValue(_: auto);
    fn handleAttributeValue(_: auto);
    fn pushLowerAttrByte(_: auto, c: u8);
    fn stateAttributeValueUnquoted(_: auto, c: u8);
    fn findMetaContentEncoding(_: auto, c: u8): bool;
    fn stateMetaContentValueUnquotedBeforeEncoding(_: auto, c: u8);
    fn stateMetaContentValueUnquotedBeforeValue(_: auto, c: u8);
    fn stateMetaContentValueUnquotedValueQuoted(_: auto, c: u8);
    fn stateMetaContentValueUnquotedValueUnquoted(_: auto, c: u8);
    fn stateMetaContentValueQuotedValueUnquoted(_: auto, c: u8);
    fn stateMetaContentValueQuotedValueQuoted(_: auto, c: u8);
    fn stateMetaContentValueQuotedBeforeEncoding(_: auto, c: u8);
    fn stateMetaContentValueQuotedAfterEncoding(_: auto, c: u8);
    fn stateMetaContentValueQuotedBeforeValue(_: auto, c: u8);
    fn stateAttributeValueQuoted(_: auto, c: u8);
    fn stateXMLDeclaration(_: auto, c: u8);
    fn stateXMLDeclarationBeforeEncoding(_: auto, c: u8);
    fn stateXMLDeclarationAfterEncoding(_: auto, c: u8);
    fn stateXMLDeclarationBeforeValue(_: auto, c: u8);
    fn stateXMLDeclarationValue(_: auto, c: u8);
    fn write(_: auto, buffer: &[]u8);
}

export fn getEncoding(alloc: std.mem.Allocator, buffer: &[]u8, options: SnifferOptions): &[]u8;
export fn appendCodepointUtf8(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;
export class TextDecoder {
    encoding: &[]u8,
    bom_seen: bool,
    pending_byte: u8?,
    fn init(encoding_label: &[]u8): TextDecoder;
    fn decode(_: auto, alloc: std.mem.Allocator, input_in: &[]u8, stream: bool): ![]u8;
}

export fn decodeBuffer(alloc: std.mem.Allocator, buffer: &[]u8, options: SnifferOptions): ![]u8;
export class DecodeStream {
    alloc: std.mem.Allocator,
    sniffer: Sniffer,
    buffers: std.ArrayListUnmanaged([]u8),
    decoder: TextDecoder?,
    max_bytes: usize,
    read_bytes: usize,
    output: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator, options: SnifferOptions): DecodeStream;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !void;
    fn ensureDecoder(_: auto): !void;
    fn flush(_: auto): ![]u8;
    fn currentEncoding(): &[]u8;
}

