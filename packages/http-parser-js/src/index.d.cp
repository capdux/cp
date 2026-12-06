// Type definitions for CP

export fn methodIndex(name: &[]u8): i32;
export fn methodName(idx: usize): (&[]u8)?;
export enum ParserType {
    REQUEST,
    RESPONSE
}

export enum ParserState {
    REQUEST_LINE,
    RESPONSE_LINE,
    HEADER,
    BODY_CHUNKHEAD,
    BODY_CHUNK,
    BODY_CHUNKEMPTYLINE,
    BODY_CHUNKTRAILERS,
    BODY_RAW,
    BODY_SIZED
}

export fn parseErrorCode(code: &[]u8): ParseError;
export class HeaderInfo {
    headers: std.ArrayListUnmanaged([]u8),
    upgrade: bool,
    method: i32,
    methodName: ([]u8)?,
    url: ([]u8)?,
    versionMajor: u16,
    versionMinor: u16,
    statusCode: u16,
    statusMessage: ([]u8)?,
    shouldKeepAlive: bool,
    fn initEmpty(): HeaderInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class RequestLineMatch {
    method: &[]u8,
    url: &[]u8,
    versionMajor: u16,
    versionMinor: u16,
}

export class ResponseLineMatch {
    versionMajor: u16,
    versionMinor: u16,
    statusCode: u16,
    statusMessage: &[]u8,
}

export class HeaderLineMatch {
    name: &[]u8,
    value: &[]u8,
}

export fn isAsciiDigit(ch: u8): bool;
export fn isMethodChar(ch: u8): bool;
export fn matchRequestLine(line: &[]u8): RequestLineMatch?;
export fn matchResponseLine(line: &[]u8): ResponseLineMatch?;
export fn matchHeaderLine(line: &[]u8): HeaderLineMatch?;
export fn matchHeaderContinue(line: &[]u8): (&[]u8)?;
export fn asciiEqlLower(a: &[]u8, lower_b: &[]u8): bool;
export fn parseJsHexInt(s: &[]u8): i64;
export fn parseJsDecimalInt(s: &[]u8): i64?;
export class HTTPParser {
    allocator: std.mem.Allocator,
    parser_type: ParserType,
    state: ParserState,
    info: HeaderInfo,
    trailers: std.ArrayListUnmanaged([]u8),
    line: std.ArrayListUnmanaged(u8),
    isChunked: bool,
    connection: std.ArrayListUnmanaged(u8),
    headerSize: usize,
    maxHeaderSize: usize,
    body_bytes: i64?,
    isUserCall: bool,
    hadError: bool,
    compatMode0_11: bool,
    chunk: (&[]u8)?,
    offset: usize,
    end: usize,
    ctx: (&mut anyopaque)?,
    onHeaders: OnHeadersCallback?,
    onHeadersComplete: OnHeadersCompleteCallback?,
    onBody: OnBodyCallback?,
    onMessageComplete: OnMessageCompleteCallback?,
    fn init(allocator: std.mem.Allocator, kind: ParserType): HTTPParser;
    fn deinit(_: auto);
    fn initialize(_: auto, kind: ParserType);
    fn reinitialize(_: auto, kind: ParserType);
    fn close(_: auto);
    fn pause(_: auto);
    fn resumeParsing(_: auto);
    fn remove(_: auto);
    fn free(_: auto);
    fn consume(_: auto);
    fn unconsume(_: auto);
    fn getCurrentBuffer(): (&[]u8)?;
    fn getAsyncId(): u64;
    fn isHeaderState(): bool;
    fn isFinishAllowed(): bool;
    fn execute(_: auto, data: &[]u8, start_opt: usize?, length_opt: usize?): !usize;
    fn finish(_: auto): !void;
    fn nextRequest(_: auto);
    fn invokeOnHeaders(_: auto, hdrs: &[][]u8, url: &[]u8);
    fn invokeOnHeadersComplete(_: auto): u8;
    fn invokeOnBody(_: auto, slice: &[]u8);
    fn invokeOnMessageComplete(_: auto);
    fn consumeLine(_: auto): !([]u8)?;
    fn parseHeader(_: auto, line_str: &[]u8, target_headers: &mut std.ArrayListUnmanaged([]u8)): !void;
    fn shouldKeepAlive(): bool;
    fn stepState(_: auto): !bool;
    fn handleRequestLine(_: auto): !bool;
    fn handleResponseLine(_: auto): !bool;
    fn handleHeader(_: auto): !bool;
    fn handleBodyChunkHead(_: auto): !bool;
    fn handleBodyChunk(_: auto): !bool;
    fn handleBodyChunkEmptyLine(_: auto): !bool;
    fn handleBodyChunkTrailers(_: auto): !bool;
    fn handleBodyRaw(_: auto): !bool;
    fn handleBodySized(_: auto): !bool;
}

