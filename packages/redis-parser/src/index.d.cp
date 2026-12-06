// Type definitions for CP

export class ReplyError {
    message: []u8,
    fn init(allocator: std.mem.Allocator, msg: &[]u8): !ReplyError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParserError {
    message: []u8,
    buffer: []u8,
    offset: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParserOptions {
    returnBuffers: bool,
    stringNumbers: bool,
    returnReply: ReturnReplyFn?,
    returnError: ReturnErrorFn?,
    returnFatalError: ReturnFatalErrorFn?,
    userData: (&mut anyopaque)?,
}

export class BufferPoolState {
    capacity: usize,
    offset: usize,
    counter: usize,
    notDecreased: usize,
    fn resize(_: auto, length: usize);
    fn decrease(_: auto);
}

export class JavascriptRedisParser {
    allocator: std.mem.Allocator,
    optionReturnBuffers: bool,
    optionStringNumbers: bool,
    returnReplyCb: ReturnReplyFn?,
    returnErrorCb: ReturnErrorFn?,
    returnFatalErrorCb: ReturnFatalErrorFn?,
    userData: (&mut anyopaque)?,
    offset: usize,
    buffer: ([]u8)?,
    bigStrSize: usize,
    totalChunkSize: usize,
    bufferCache: std.ArrayListUnmanaged([]u8),
    arrayCache: std.ArrayListUnmanaged([]RedisValue),
    arrayPos: std.ArrayListUnmanaged(usize),
    pool: BufferPoolState,
    replies: std.ArrayListUnmanaged(RedisValue),
    replyErrors: std.ArrayListUnmanaged(ReplyError),
    fatalErrors: std.ArrayListUnmanaged(ParserError),
    fn init(allocator: std.mem.Allocator, options: ParserOptions): JavascriptRedisParser;
    fn deinit(_: auto);
    fn clearCollected(_: auto);
    fn reset(_: auto);
    fn setReturnBuffers(_: auto, returnBuffers: bool);
    fn setStringNumbers(_: auto, stringNumbers: bool);
    fn emitReply(_: auto, val: RedisValue): !void;
    fn emitError(_: auto, errVal: ReplyError): !void;
    fn emitFatalError(_: auto, errVal: ParserError): !void;
    fn parseSimpleNumbers(_: auto): i64?;
    fn parseStringNumbers(_: auto): !([]u8)?;
    fn parseSimpleString(_: auto): !ParseOutcome;
    fn parseLength(_: auto): i64?;
    fn parseInteger(_: auto): !ParseOutcome;
    fn parseBulkString(_: auto): !ParseOutcome;
    fn parseError(_: auto): !ParseOutcome;
    fn handleError(_: auto, typeByte: u8): !ParseOutcome;
    fn pushArrayCache(_: auto, arr: []RedisValue, pos: usize): !void;
    fn parseArray(_: auto): !ParseOutcome;
    fn parseArrayChunks(_: auto): !ParseOutcome;
    fn parseArrayElements(_: auto, responses: []RedisValue, startIdx: usize): !ParseOutcome;
    fn parseType(_: auto, typeByte: u8): !ParseOutcome;
    fn concatBulkChunks(_: auto): !RedisValue;
    fn execute(_: auto, chunk: &[]u8): !void;
}

