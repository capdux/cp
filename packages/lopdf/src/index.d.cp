// Type definitions for CP

export error PdfErr { InvalidHeader, InvalidTrailer, InvalidXref, InvalidObject, InvalidStream, InvalidFilter, InvalidEncoding, InvalidDateTime, InvalidCMap, ObjectNotFound, DictKeyNotFound, TypeMismatch, DecryptionFailed, IncorrectPassword, UnsupportedEncryption, UnexpectedEof, SyntaxError, DecompressionFailed, CompressionFailed, OutOfBounds, OutOfMemory }

export class ObjectId {
    num: u32,
    gen: u16,
    fn init(num: u32, gen: u16): ObjectId;
    fn eql(other: ObjectId): bool;
    fn pack(): u64;
    fn unpack(v: u64): ObjectId;
}

export enum StringFormat {
    Literal,
    Hexadecimal
}

export enum ObjectKind {
    Null,
    Boolean,
    Integer,
    Real,
    Name,
    String,
    Array,
    Dictionary,
    Stream,
    Reference
}

export class DictEntry {
    key: []u8,
    value: &mut Object,
}

export class Dictionary {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(DictEntry),
    fn init(alloc: std.mem.Allocator): Dictionary;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn has(key: string): bool;
    fn get(key: string): (&mut Object)?;
    fn set(_: auto, key: string, val: Object): !void;
    fn remove(_: auto, key: string): bool;
    fn getInteger(key: string): !i64;
    fn getName(key: string): !string;
    fn getReference(key: string): !ObjectId;
    fn clone(alloc: std.mem.Allocator): !Dictionary;
}

export class Stream {
    dict: Dictionary,
    content: []u8,
    allows_compression: bool,
    start_position: usize?,
    fn init(alloc: std.mem.Allocator, dict: Dictionary, content: &[]u8): !Stream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setContent(_: auto, alloc: std.mem.Allocator, new_content: &[]u8): !void;
    fn isCompressed(): bool;
    fn clone(alloc: std.mem.Allocator): !Stream;
}

export class Object {
    kind: ObjectKind,
    bool_val: bool,
    int_val: i64,
    real_val: f64,
    bytes_val: []u8,
    str_format: StringFormat,
    array_val: std.ArrayListUnmanaged(*Object),
    dict_val: Dictionary?,
    stream_val: Stream?,
    ref_val: ObjectId,
    fn nullObj(): Object;
    fn boolean(v: bool): Object;
    fn integer(v: i64): Object;
    fn real(v: f64): Object;
    fn name(alloc: std.mem.Allocator, s: string): !Object;
    fn stringLiteral(alloc: std.mem.Allocator, s: &[]u8): !Object;
    fn stringHex(alloc: std.mem.Allocator, s: &[]u8): !Object;
    fn array(): Object;
    fn dictionary(d: Dictionary): Object;
    fn stream(s: Stream): Object;
    fn reference(id: ObjectId): Object;
    fn arrayPush(_: auto, alloc: std.mem.Allocator, item: Object): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Object;
    fn isNull(): bool;
    fn asBool(): !bool;
    fn asI64(): !i64;
    fn asF64(): !f64;
    fn asName(): !string;
    fn asStr(): !&[]u8;
    fn asReference(): !ObjectId;
    fn typeName(): string;
}

export enum XrefEntryKind {
    Free,
    Normal,
    Compressed
}

export class XrefEntry {
    kind: XrefEntryKind,
    offset: u32,
    generation: u16,
    container: u32,
    index: u16,
    fn free(): XrefEntry;
    fn normal(offset: u32, generation: u16): XrefEntry;
    fn compressed(container: u32, index: u16): XrefEntry;
    fn isNormal(): bool;
    fn isCompressed(): bool;
    fn isFree(): bool;
}

export enum XrefType {
    CrossReferenceStream,
    CrossReferenceTable
}

export class Xref {
    alloc: std.mem.Allocator,
    entries: std.AutoHashMapUnmanaged(u32, XrefEntry),
    size: u32,
    cross_reference_type: XrefType,
    fn init(alloc: std.mem.Allocator, size: u32, xref_type: XrefType): Xref;
    fn deinit(_: auto);
    fn insert(_: auto, id: u32, entry: XrefEntry): !void;
    fn get(id: u32): XrefEntry?;
    fn len(): usize;
    fn clear(_: auto);
    fn maxId(): u32;
    fn merge(_: auto, other: &Xref): !void;
}

export fn asciiHexEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn asciiHexDecode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn ascii85Encode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn ascii85Decode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn runLengthDecode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn runLengthEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn pngPredictorDecode(alloc: std.mem.Allocator, input: &[]u8, bytes_per_pixel: usize, row_bytes: usize): ![]u8;
export fn flateCompress(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn flateDecompress(alloc: std.mem.Allocator, compressed: &[]u8): ![]u8;
export class Rc4 {
    s: [256]u8,
    i: u8,
    j: u8,
    fn init(key: &[]u8): Rc4;
    fn applyInPlace(_: auto, data: []u8);
    fn cryptAlloc(alloc: std.mem.Allocator, key: &[]u8, data: &[]u8): ![]u8;
}

export fn pkcs5Pad(alloc: std.mem.Allocator, data: &[]u8, block_size: usize): ![]u8;
export fn pkcs5Unpad(data: &[]u8, block_size: usize): !&[]u8;
export class Permissions {
    bits: u32,
    fn all(): Permissions;
    fn fromBits(b: u32): Permissions;
    fn canPrint(): bool;
    fn canModify(): bool;
    fn canCopy(): bool;
    fn canAnnotate(): bool;
    fn canFillForms(): bool;
}

export fn padPdfPassword(password: &[]u8): [32]u8;
export fn computeFileEncryptionKey(password: &[]u8, owner_entry: [32]u8, permissions: i32, file_id: &[]u8, revision: u32, key_len_bytes: usize, encrypt_metadata: bool): [16]u8;
export fn computeObjectKey(file_key: &[]u8, obj_id: ObjectId, is_aes: bool, out_buf: &mut [16]u8): usize;
export class Operation {
    operator: []u8,
    operands: std.ArrayListUnmanaged(Object),
    fn init(alloc: std.mem.Allocator, op: string): !Operation;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushOperand(_: auto, alloc: std.mem.Allocator, obj: Object): !void;
}

export class Content {
    alloc: std.mem.Allocator,
    operations: std.ArrayListUnmanaged(Operation),
    fn init(alloc: std.mem.Allocator): Content;
    fn deinit(_: auto);
    fn addOperation(_: auto, op: Operation): !void;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn extractText(alloc: std.mem.Allocator): ![]u8;
}

export fn writeInlineObject(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), obj: &Object): !void;
export fn isPdfWhitespace(c: u8): bool;
export fn isPdfDelimiter(c: u8): bool;
export class PdfParser {
    alloc: std.mem.Allocator,
    data: &[]u8,
    pos: usize,
    fn init(alloc: std.mem.Allocator, data: &[]u8): PdfParser;
    fn eof(): bool;
    fn skipWhitespaceAndComments(_: auto);
    fn parseHeader(_: auto): ![]u8;
    fn readToken(_: auto): &[]u8;
    fn parseName(_: auto): !Object;
    fn parseLiteralString(_: auto): !Object;
    fn parseHexString(_: auto): !Object;
    fn parseArray(_: auto): !Object;
    fn parseDictionary(_: auto): !Dictionary;
    fn parseObject(_: auto): !Object;
    fn parseContentStream(alloc: std.mem.Allocator, raw: &[]u8): !Content;
}

export class SaveOptions {
    use_object_streams: bool,
    compress_streams: bool,
}

export class Document {
    alloc: std.mem.Allocator,
    version: []u8,
    trailer: Dictionary,
    reference_table: Xref,
    objects: std.AutoHashMapUnmanaged(u64, Object),
    max_id: u32,
    fn withVersion(alloc: std.mem.Allocator, version: string): !Document;
    fn init(alloc: std.mem.Allocator): !Document;
    fn deinit(_: auto);
    fn newObjectId(_: auto): ObjectId;
    fn addObject(_: auto, obj: Object): !ObjectId;
    fn setObject(_: auto, id: ObjectId, obj: Object): !void;
    fn getObject(id: ObjectId): (&mut Object)?;
    fn objectCount(): usize;
    fn saveToBytes(alloc: std.mem.Allocator): ![]u8;
    fn loadFromBytes(alloc: std.mem.Allocator, data: &[]u8): !Document;
    fn getPages(alloc: std.mem.Allocator): ![]ObjectId;
    fn extractPageText(alloc: std.mem.Allocator, page_id: ObjectId): ![]u8;
}

export class PdfDateTime {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    tz_sign: u8,
    tz_hour: u8,
    tz_minute: u8,
    fn parse(s: string): !PdfDateTime;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class ToUnicodeCMap {
    alloc: std.mem.Allocator,
    map: std.AutoHashMapUnmanaged(u32, u32),
    fn init(alloc: std.mem.Allocator): ToUnicodeCMap;
    fn deinit(_: auto);
    fn lookup(code: u32): u32?;
    fn parse(alloc: std.mem.Allocator, cmap_data: string): !ToUnicodeCMap;
}

export class ObjectStreamHeaderEntry {
    obj_num: u32,
    rel_offset: usize,
}

export class ObjectStream {
    alloc: std.mem.Allocator,
    objects: std.AutoHashMapUnmanaged(u32, Object),
    fn init(alloc: std.mem.Allocator): ObjectStream;
    fn deinit(_: auto);
    fn fromStream(alloc: std.mem.Allocator, st: &Stream): !ObjectStream;
    fn buildStream(alloc: std.mem.Allocator): !Stream;
}

export fn readBeVarUint(slice: &[]u8, w: usize, default_val: u64): u64;
export fn decodeXrefStreamEntries(alloc: std.mem.Allocator, raw: &[]u8, w: [3]usize, first_id: u32, entry_count: usize): !Xref;
export class LinearizationInfo {
    version: f64,
    file_length: i64,
    first_page_end: i64,
    page_count: i64,
    first_page_object: i64,
    fn fromDictionary(dict: &Dictionary): !LinearizationInfo;
}

export fn appendIncrementalUpdate(alloc: std.mem.Allocator, original_pdf: &[]u8, prev_xref_offset: usize, updated_ids: &[]ObjectId, doc: &Document): ![]u8;
export class Bookmark {
    title: []u8,
    page_id: ObjectId,
    color: [3]f64,
    bold: bool,
    italic: bool,
    children: std.ArrayListUnmanaged(u32),
    fn init(alloc: std.mem.Allocator, title: string, page_id: ObjectId): !Bookmark;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn flags(): i64;
}

export class TocEntry {
    level: usize,
    title: []u8,
    page_number: u32,
}

export class Toc {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(TocEntry),
    fn init(alloc: std.mem.Allocator): Toc;
    fn deinit(_: auto);
    fn add(_: auto, level: usize, title: string, page_number: u32): !void;
    fn len(): usize;
}

export fn buildImageXObject(alloc: std.mem.Allocator, width: i64, height: i64, bits_per_component: i64, color_space: string, pixels: &[]u8, compress_flate: bool): !Stream;
export fn buildFormXObject(alloc: std.mem.Allocator, bbox: [4]f64, content_bytes: &[]u8): !Stream;
export fn compressDocumentStreams(doc: &mut Document): !usize;
export fn decompressDocumentStreams(doc: &mut Document): !usize;
export class PageSize {
    width: f64,
    height: f64,
    fn landscape(): PageSize;
}

export class PdfMatrix {
    a: f64,
    b: f64,
    c: f64,
    d: f64,
    e: f64,
    f: f64,
    fn translate(tx: f64, ty: f64): PdfMatrix;
    fn scale(sx: f64, sy: f64): PdfMatrix;
    fn rotate(radians: f64): PdfMatrix;
    fn mul(other: PdfMatrix): PdfMatrix;
    fn transformX(x: f64, y: f64): f64;
    fn transformY(x: f64, y: f64): f64;
    fn determinant(): f64;
}

export class GraphicsState {
    ctm: PdfMatrix,
    line_width: f64,
    char_spacing: f64,
    word_spacing: f64,
    horizontal_scaling: f64,
    leading: f64,
    font_size: f64,
    text_rise: f64,
    fill_rgb: [3]f64,
    stroke_rgb: [3]f64,
}

export fn expandInlineImageKey(abbrev: string): string;
export fn expandInlineImageValue(abbrev: string): string;
export class GlyphEntry {
    name: string,
    codepoint: u32,
}

export class ReverseGlyphEntry {
    codepoint: u32,
    name: string,
}

export fn lookupGlyphByCodepoint(cp: u32): string?;
export fn lookupGlyphName(name: string): u32?;
export fn decodeWithTable(alloc: std.mem.Allocator, table: &[256]u16, bytes: &[]u8): ![]u8;
export fn decodeWinAnsi(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn decodeMacRoman(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn decodePdfDoc(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export class CodepointByte {
    cp: u32,
    byte: u8,
}

export fn lookupReverseEncoding(table: &[]CodepointByte, cp: u32): u8?;
export fn encodeWinAnsiFromUtf8(alloc: std.mem.Allocator, utf8: string): ![]u8;
export enum Standard14Font {
    Helvetica,
    HelveticaBold,
    HelveticaOblique,
    HelveticaBoldOblique,
    TimesRoman,
    TimesBold,
    TimesItalic,
    TimesBoldItalic,
    Courier,
    CourierBold,
    CourierOblique,
    CourierBoldOblique,
    Symbol,
    ZapfDingbats
}

export fn standardFontCharWidth(font: Standard14Font, ch: u8): u16;
export fn measureTextPoints(font: Standard14Font, text: string, font_size: f64): f64;
export fn lookupWinCodepage(table: &[256]u16, b: u8): u32;
export fn lookupIsoCodepage(table: &[256]u16, b: u8): u32;
export fn lookupMacCodepage(table: &[256]u16, b: u8): u32;
