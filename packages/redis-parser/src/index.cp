// Source: npm/redis-parser@3.0.0 (https://github.com/NodeRedis/node-redis-parser, MIT) | Upstream LOC: 555 -> CP LOC: 802 (144.5%)

const std = @import("std");

/// Error returned for Redis `-ERR ...` reply messages (mirrors `redis-errors` `ReplyError`).
pub struct ReplyError {
    message: []u8,

    /// Creates a `ReplyError` by duplicating `msg`.
    pub static fn init(allocator: std.mem.Allocator, msg: []const u8): !ReplyError {
        return ReplyError{
            message: try allocator.dupe(u8, msg),
        };
    }

    /// Frees the owned error message.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.message);
    }
}

/// Fatal protocol error returned when an unexpected RESP type byte is encountered
/// (mirrors `redis-errors` `ParserError`).
pub struct ParserError {
    message: []u8,
    buffer: []u8,
    offset: usize,

    /// Frees the owned message and buffer snapshot.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.message);
        allocator.free(_.buffer);
    }
}

/// A parsed RESP2 value emitted by `JavascriptRedisParser`.
pub const RedisValue = union(enum) {
    null_val,
    simple_string: []u8,
    bulk_string: []u8,
    buffer_val: []u8,
    integer: i64,
    string_number: []u8,
    array: []RedisValue,
    reply_error: ReplyError,

    /// Returns `true` if this value represents RESP null (`$-1` or `*-1`).
    pub fn isNull(): bool {
        return switch (_) {
            .null_val => true,
            else => false,
        };
    }

    /// Returns the string slice if this value is a simple string, bulk string, or string number.
    pub fn asString(): ([]const u8)? {
        return switch (_) {
            .simple_string => |s| s,
            .bulk_string => |s| s,
            .string_number => |s| s,
            else => null,
        };
    }

    /// Returns the byte slice if this value is a buffer, simple string, or bulk string.
    pub fn asBytes(): ([]const u8)? {
        return switch (_) {
            .buffer_val => |b| b,
            .simple_string => |s| s,
            .bulk_string => |s| s,
            else => null,
        };
    }

    /// Returns the `i64` integer if this value is an integer reply.
    pub fn asInt(): i64? {
        return switch (_) {
            .integer => |n| n,
            else => null,
        };
    }

    /// Returns the slice of elements if this value is an array reply.
    pub fn asArray(): ([]const RedisValue)? {
        return switch (_) {
            .array => |arr| arr,
            else => null,
        };
    }

    /// Recursively frees all heap allocations owned by this `RedisValue`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .null_val => {},
            .integer => {},
            .simple_string => |s| allocator.free(s),
            .bulk_string => |s| allocator.free(s),
            .buffer_val => |b| allocator.free(b),
            .string_number => |s| allocator.free(s),
            .reply_error => |*re| re.deinit(allocator),
            .array => |arr| {
                let i: usize = 0;
                while (i < arr.len) {
                    arr[i].deinit(allocator);
                    i += 1;
                }
                allocator.free(arr);
            },
        }
    }
};

/// Callback invoked for each parsed Redis reply value.
pub type ReturnReplyFn = *const fn ((*anyopaque)?, RedisValue) void;
/// Callback invoked for each parsed Redis `-` `ReplyError`.
pub type ReturnErrorFn = *const fn ((*anyopaque)?, ReplyError) void;
/// Callback invoked on fatal RESP protocol errors (`ParserError`).
pub type ReturnFatalErrorFn = *const fn ((*anyopaque)?, ParserError) void;

/// Configuration options for `JavascriptRedisParser`.
///
/// Mirrors the constructor `options` object in upstream `redis-parser`:
/// `{ returnError, returnReply, returnFatalError?, returnBuffers, stringNumbers }`.
pub struct ParserOptions {
    returnBuffers: bool = false,
    stringNumbers: bool = false,
    returnReply: ReturnReplyFn? = null,
    returnError: ReturnErrorFn? = null,
    returnFatalError: ReturnFatalErrorFn? = null,
    userData: (*anyopaque)? = null,
}

/// Internal sentinel distinguishing incomplete input from a parsed value or fatal error.
const ParseOutcome = union(enum) {
    incomplete,
    fatal,
    value: RedisValue,
};

/// Pool sizing state mirroring upstream `bufferPool` / `decreaseBufferPool` / `resizeBuffer`
/// heuristics for multi-chunk bulk buffers.
pub struct BufferPoolState {
    capacity: usize = 32 * 1024,
    offset: usize = 0,
    counter: usize = 0,
    notDecreased: usize = 0,

    /// Checks whether `length` fits in the pool and updates pool capacity heuristics.
    pub fn resize(*_, length: usize) {
        if (_.capacity < length + _.offset) {
            const multiplier: usize = if (length > 1024 * 1024 * 75) 2 else 3;
            if (_.offset > 1024 * 1024 * 111) {
                _.offset = 1024 * 1024 * 50;
            }
            _.capacity = length * multiplier + _.offset;
            _.offset = 0;
            _.counter += 1;
        }
    }

    /// Periodically shrinks the logical pool capacity by 10% when above 50 KiB.
    pub fn decrease(*_) {
        if (_.capacity > 50 * 1024) {
            if (_.counter == 1 || _.notDecreased > _.counter * 2) {
                const minSliceLen = _.capacity / 10;
                const sliceLength = if (minSliceLen < _.offset) _.offset else minSliceLen;
                _.offset = 0;
                _.capacity -= sliceLength;
            } else {
                _.notDecreased += 1;
                if (_.counter > 0) {
                    _.counter -= 1;
                }
            }
        } else {
            _.counter = 0;
            _.notDecreased = 0;
        }
    }
}

/// Streaming RESP2 Redis protocol parser.
///
/// 1:1 port of `JavascriptRedisParser` from `node-redis-parser@3.0.0`.
/// Supports incremental chunked input, nested arrays, multi-chunk bulk strings,
/// `returnBuffers`, `stringNumbers`, `ReplyError`, and fatal `ParserError`.
pub struct JavascriptRedisParser {
    allocator: std.mem.Allocator,
    optionReturnBuffers: bool,
    optionStringNumbers: bool,
    returnReplyCb: ReturnReplyFn?,
    returnErrorCb: ReturnErrorFn?,
    returnFatalErrorCb: ReturnFatalErrorFn?,
    userData: (*anyopaque)?,

    offset: usize = 0,
    buffer: ([]u8)? = null,
    bigStrSize: usize = 0,
    totalChunkSize: usize = 0,
    bufferCache: std.ArrayListUnmanaged([]u8) = .empty,
    arrayCache: std.ArrayListUnmanaged([]RedisValue) = .empty,
    arrayPos: std.ArrayListUnmanaged(usize) = .empty,
    pool: BufferPoolState = BufferPoolState{},

    /// Collected replies when `returnReply` callback is not supplied.
    replies: std.ArrayListUnmanaged(RedisValue) = .empty,
    /// Collected reply errors when `returnError` callback is not supplied.
    replyErrors: std.ArrayListUnmanaged(ReplyError) = .empty,
    /// Collected fatal protocol errors when `returnFatalError` callback is not supplied.
    fatalErrors: std.ArrayListUnmanaged(ParserError) = .empty,

    /// Creates a new `JavascriptRedisParser` with the given `options`.
    pub static fn init(allocator: std.mem.Allocator, options: ParserOptions): JavascriptRedisParser {
        return JavascriptRedisParser{
            allocator: allocator,
            optionReturnBuffers: options.returnBuffers,
            optionStringNumbers: options.stringNumbers,
            returnReplyCb: options.returnReply,
            returnErrorCb: options.returnError,
            returnFatalErrorCb: options.returnFatalError,
            userData: options.userData,
        };
    }

    /// Releases all internal buffers, partial array caches, and collected results.
    pub fn deinit(*_) {
        _.reset();
        _.bufferCache.deinit(_.allocator);
        _.arrayCache.deinit(_.allocator);
        _.arrayPos.deinit(_.allocator);
        _.clearCollected();
        _.replies.deinit(_.allocator);
        _.replyErrors.deinit(_.allocator);
        _.fatalErrors.deinit(_.allocator);
    }

    /// Clears and frees any replies/errors collected in the built-in result lists.
    pub fn clearCollected(*_) {
        let i: usize = 0;
        while (i < _.replies.items.len) {
            _.replies.items[i].deinit(_.allocator);
            i += 1;
        }
        _.replies.clearRetainingCapacity();

        i = 0;
        while (i < _.replyErrors.items.len) {
            _.replyErrors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.replyErrors.clearRetainingCapacity();

        i = 0;
        while (i < _.fatalErrors.items.len) {
            _.fatalErrors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.fatalErrors.clearRetainingCapacity();
    }

    /// Resets the parser state to its initial empty state (mirrors `parser.reset()`).
    pub fn reset(*_) {
        if (buf := _.buffer) {
            let ownedInCache = false;
            let ci: usize = 0;
            while (ci < _.bufferCache.items.len) {
                if (_.bufferCache.items[ci].ptr == buf.ptr) {
                    ownedInCache = true;
                    break;
                }
                ci += 1;
            }
            if (!ownedInCache) {
                _.allocator.free(buf);
            }
            _.buffer = null;
        }

        let i: usize = 0;
        while (i < _.bufferCache.items.len) {
            _.allocator.free(_.bufferCache.items[i]);
            i += 1;
        }
        _.bufferCache.clearRetainingCapacity();

        i = 0;
        while (i < _.arrayCache.items.len) {
            const arr = _.arrayCache.items[i];
            const filled = if (i < _.arrayPos.items.len) _.arrayPos.items[i] else 0;
            let j: usize = 0;
            while (j < filled) {
                arr[j].deinit(_.allocator);
                j += 1;
            }
            _.allocator.free(arr);
            i += 1;
        }
        _.arrayCache.clearRetainingCapacity();
        _.arrayPos.clearRetainingCapacity();

        _.offset = 0;
        _.bigStrSize = 0;
        _.totalChunkSize = 0;
    }

    /// Sets the `returnBuffers` option (mirrors `parser.setReturnBuffers(bool)`).
    pub fn setReturnBuffers(*_, returnBuffers: bool) {
        _.optionReturnBuffers = returnBuffers;
    }

    /// Sets the `stringNumbers` option (mirrors `parser.setStringNumbers(bool)`).
    pub fn setStringNumbers(*_, stringNumbers: bool) {
        _.optionStringNumbers = stringNumbers;
    }

    /// Emits a parsed reply value to the callback or built-in `replies` list.
    fn emitReply(*_, val: RedisValue): !void {
        if (cb := _.returnReplyCb) {
            cb(_.userData, val);
        } else {
            try _.replies.append(_.allocator, val);
        }
    }

    /// Emits a parsed `ReplyError` to the callback or built-in `replyErrors` list.
    fn emitError(*_, errVal: ReplyError): !void {
        if (cb := _.returnErrorCb) {
            cb(_.userData, errVal);
        } else {
            try _.replyErrors.append(_.allocator, errVal);
        }
    }

    /// Emits a fatal `ParserError` to `returnFatalError`, falling back to `fatalErrors`.
    fn emitFatalError(*_, errVal: ParserError): !void {
        if (cb := _.returnFatalErrorCb) {
            cb(_.userData, errVal);
        } else {
            try _.fatalErrors.append(_.allocator, errVal);
        }
    }

    /// Parses a signed integer terminated by `\r\n` (`parseSimpleNumbers`).
    fn parseSimpleNumbers(*_): i64? {
        const buf = _.buffer ?? return null;
        if (buf.len < 2 || _.offset >= buf.len) {
            return null;
        }
        const limit = buf.len - 1;
        let off = _.offset;
        let number: i64 = 0;
        let sign: i64 = 1;

        if (buf[off] == 45) {
            sign = -1;
            off += 1;
        }

        while (off < limit) {
            const c1 = buf[off];
            off += 1;
            if (c1 == 13) {
                _.offset = off + 1;
                return sign * number;
            }
            number = (number * 10) + @as(i64, @intCast(c1 - 48));
        }
        return null;
    }

    /// Parses an arbitrary-precision integer as a decimal string (`parseStringNumbers`).
    fn parseStringNumbers(*_): !(([]u8)?) {
        const buf = _.buffer ?? return null;
        if (buf.len < 2 || _.offset >= buf.len) {
            return null;
        }
        const limit = buf.len - 1;
        const start = _.offset;
        let off = start;

        if (buf[off] == 45) {
            off += 1;
        }

        while (off < limit) {
            const c1 = buf[off];
            off += 1;
            if (c1 == 13) {
                _.offset = off + 1;
                return try _.allocator.dupe(u8, buf[start .. off - 1]);
            }
        }
        return null;
    }

    /// Parses a `+` simple string up to `\r\n` (`parseSimpleString`).
    fn parseSimpleString(*_): !ParseOutcome {
        const buf = _.buffer ?? return .incomplete;
        if (buf.len < 2 || _.offset >= buf.len) {
            return .incomplete;
        }
        const start = _.offset;
        const limit = buf.len - 1;
        let off = start;

        while (off < limit) {
            const ch = buf[off];
            off += 1;
            if (ch == 13) {
                _.offset = off + 1;
                const slice = try _.allocator.dupe(u8, buf[start .. off - 1]);
                if (_.optionReturnBuffers) {
                    return ParseOutcome{ .value = RedisValue{ .buffer_val = slice } };
                }
                return ParseOutcome{ .value = RedisValue{ .simple_string = slice } };
            }
        }
        return .incomplete;
    }

    /// Parses a length prefix terminated by `\r\n` (`parseLength`), returning negative
    /// values (such as `-1`) for RESP null bulk strings and null arrays.
    fn parseLength(*_): i64? {
        const buf = _.buffer ?? return null;
        if (buf.len < 2 || _.offset >= buf.len) {
            return null;
        }
        const limit = buf.len - 1;
        let off = _.offset;
        let number: i64 = 0;
        let sign: i64 = 1;

        if (buf[off] == 45) {
            sign = -1;
            off += 1;
        }

        while (off < limit) {
            const c1 = buf[off];
            off += 1;
            if (c1 == 13) {
                _.offset = off + 1;
                return sign * number;
            }
            number = (number * 10) + @as(i64, @intCast(c1 - 48));
        }
        return null;
    }

    /// Parses a `:` Redis integer response (`parseInteger`).
    fn parseInteger(*_): !ParseOutcome {
        if (_.optionStringNumbers) {
            const strNum = try _.parseStringNumbers();
            if (s := strNum) {
                return ParseOutcome{ .value = RedisValue{ .string_number = s } };
            }
            return .incomplete;
        }
        if (num := _.parseSimpleNumbers()) {
            return ParseOutcome{ .value = RedisValue{ .integer = num } };
        }
        return .incomplete;
    }

    /// Parses a `$` Redis bulk string response (`parseBulkString`).
    fn parseBulkString(*_): !ParseOutcome {
        const maybeLen = _.parseLength();
        const rawLen = maybeLen ?? return .incomplete;
        if (rawLen < 0) {
            return ParseOutcome{ .value = .null_val };
        }

        const buf = _.buffer ?? return .incomplete;
        const strLen = @as(usize, @intCast(rawLen));
        const endOff = _.offset + strLen;
        if (endOff + 2 > buf.len) {
            _.bigStrSize = endOff + 2;
            _.totalChunkSize = buf.len;
            try _.bufferCache.append(_.allocator, buf);
            return .incomplete;
        }

        const start = _.offset;
        _.offset = endOff + 2;
        const slice = try _.allocator.dupe(u8, buf[start..endOff]);
        if (_.optionReturnBuffers) {
            return ParseOutcome{ .value = RedisValue{ .buffer_val = slice } };
        }
        return ParseOutcome{ .value = RedisValue{ .bulk_string = slice } };
    }

    /// Parses a `-` Redis error response into a `ReplyError` (`parseError`).
    fn parseError(*_): !ParseOutcome {
        const buf = _.buffer ?? return .incomplete;
        if (buf.len < 2 || _.offset >= buf.len) {
            return .incomplete;
        }
        const start = _.offset;
        const limit = buf.len - 1;
        let off = start;

        while (off < limit) {
            const ch = buf[off];
            off += 1;
            if (ch == 13) {
                _.offset = off + 1;
                const re = try ReplyError.init(_.allocator, buf[start .. off - 1]);
                return ParseOutcome{ .value = RedisValue{ .reply_error = re } };
            }
        }
        return .incomplete;
    }

    /// Handles an unrecognized RESP type byte, resets the buffer, and emits `ParserError` (`handleError`).
    fn handleError(*_, typeByte: u8): !ParseOutcome {
        const msg = try std.fmt.allocPrint(
            _.allocator,
            "Protocol error, got \"{c}\" as reply type byte",
            .{typeByte},
        );
        errdefer _.allocator.free(msg);

        const bufSnap = if (b := _.buffer) try _.allocator.dupe(u8, b) else try _.allocator.dupe(u8, "");
        const errOffset = _.offset;

        if (b := _.buffer) {
            _.allocator.free(b);
            _.buffer = null;
        }

        const perr = ParserError{
            message: msg,
            buffer: bufSnap,
            offset: errOffset,
        };
        try _.emitFatalError(perr);
        return .fatal;
    }

    /// Pushes a partially parsed array and its current fill index onto the stack (`pushArrayCache`).
    fn pushArrayCache(*_, arr: []RedisValue, pos: usize): !void {
        try _.arrayCache.append(_.allocator, arr);
        try _.arrayPos.append(_.allocator, pos);
    }

    /// Parses a `*` Redis array response (`parseArray`).
    fn parseArray(*_): !ParseOutcome {
        const maybeLen = _.parseLength();
        const rawLen = maybeLen ?? return .incomplete;
        if (rawLen < 0) {
            return ParseOutcome{ .value = .null_val };
        }
        const arrLen = @as(usize, @intCast(rawLen));
        const responses = try _.allocator.alloc(RedisValue, arrLen);
        return try _.parseArrayElements(responses, 0);
    }

    /// Resumes parsing nested chunked Redis arrays (`parseArrayChunks`).
    fn parseArrayChunks(*_): !ParseOutcome {
        const arrIdx = _.arrayCache.items.len - 1;
        let tmp = _.arrayCache.items[arrIdx];
        _.arrayCache.items.len = arrIdx;
        let pos = _.arrayPos.items[arrIdx];
        _.arrayPos.items.len = arrIdx;

        if (_.arrayCache.items.len > 0) {
            const nested = try _.parseArrayChunks();
            switch (nested) {
                .incomplete => {
                    try _.pushArrayCache(tmp, pos);
                    return .incomplete;
                },
                .fatal => {
                    let j: usize = 0;
                    while (j < pos) {
                        tmp[j].deinit(_.allocator);
                        j += 1;
                    }
                    _.allocator.free(tmp);
                    return .fatal;
                },
                .value => |v| {
                    tmp[pos] = v;
                    pos += 1;
                },
            }
        }
        return try _.parseArrayElements(tmp, pos);
    }

    /// Parses elements of a Redis array starting at index `startIdx` (`parseArrayElements`).
    fn parseArrayElements(*_, responses: []RedisValue, startIdx: usize): !ParseOutcome {
        let i = startIdx;
        while (i < responses.len) {
            if (_.buffer == null) {
                try _.pushArrayCache(responses, i);
                return .incomplete;
            }
            const buf = _.buffer.?;
            const savedOffset = _.offset;
            if (_.offset >= buf.len) {
                try _.pushArrayCache(responses, i);
                return .incomplete;
            }
            const typeByte = buf[_.offset];
            _.offset += 1;
            const outcome = try _.parseType(typeByte);
            switch (outcome) {
                .incomplete => {
                    if (_.arrayCache.items.len == 0 && _.bufferCache.items.len == 0) {
                        _.offset = savedOffset;
                    }
                    try _.pushArrayCache(responses, i);
                    return .incomplete;
                },
                .fatal => {
                    let j: usize = 0;
                    while (j < i) {
                        responses[j].deinit(_.allocator);
                        j += 1;
                    }
                    _.allocator.free(responses);
                    return .fatal;
                },
                .value => |val| {
                    responses[i] = val;
                    i += 1;
                },
            }
        }
        return ParseOutcome{ .value = RedisValue{ .array = responses } };
    }

    /// Dispatches to the appropriate RESP type parser (`parseType`).
    ///
    /// Type bytes: `36` (`$`), `43` (`+`), `42` (`*`), `58` (`:`), `45` (`-`).
    fn parseType(*_, typeByte: u8): !ParseOutcome {
        return switch (typeByte) {
            36 => try _.parseBulkString(),
            43 => try _.parseSimpleString(),
            42 => try _.parseArray(),
            58 => try _.parseInteger(),
            45 => try _.parseError(),
            else => try _.handleError(typeByte),
        };
    }

    /// Concatenates multi-chunk bulk payload bytes from `bufferCache`
    /// (`concatBulkString` / `concatBulkBuffer`).
    fn concatBulkChunks(*_): !RedisValue {
        const list = _.bufferCache.items;
        const oldOffset = _.offset;
        const totalLen = _.bigStrSize - oldOffset - 2;
        let chunks = list.len;
        let endOff = _.bigStrSize - _.totalChunkSize;
        _.offset = endOff;

        if (endOff <= 2) {
            if (chunks == 2) {
                const sliceEnd = list[0].len + endOff - 2;
                const copy = try _.allocator.dupe(u8, list[0][oldOffset..sliceEnd]);
                if (_.optionReturnBuffers) {
                    return RedisValue{ .buffer_val = copy };
                }
                return RedisValue{ .bulk_string = copy };
            }
            chunks -= 1;
            endOff = list[list.len - 2].len + endOff;
        }

        if (_.optionReturnBuffers) {
            _.pool.resize(totalLen);
        }

        let out = try _.allocator.alloc(u8, totalLen);
        let writePos: usize = 0;

        const firstPart = list[0][oldOffset..];
        @memcpy(out[writePos .. writePos + firstPart.len], firstPart);
        writePos += firstPart.len;

        let i: usize = 1;
        while (i < chunks - 1) {
            const part = list[i];
            @memcpy(out[writePos .. writePos + part.len], part);
            writePos += part.len;
            i += 1;
        }

        const lastLen = endOff - 2;
        if (lastLen > 0) {
            @memcpy(out[writePos .. writePos + lastLen], list[i][0..lastLen]);
            writePos += lastLen;
        }

        if (_.optionReturnBuffers) {
            _.pool.offset += writePos;
            return RedisValue{ .buffer_val = out };
        }
        return RedisValue{ .bulk_string = out };
    }

    /// Feeds a chunk of raw RESP2 bytes into the streaming parser (`execute`).
    pub fn execute(*_, chunk: []const u8): !void {
        const ownedChunk = try _.allocator.dupe(u8, chunk);

        if (_.buffer == null) {
            _.buffer = ownedChunk;
            _.offset = 0;
        } else if (_.bigStrSize == 0) {
            const prevBuf = _.buffer.?;
            const oldLength = prevBuf.len;
            const remainingLength = oldLength - _.offset;
            let newBuffer = try _.allocator.alloc(u8, remainingLength + ownedChunk.len);
            @memcpy(newBuffer[0..remainingLength], prevBuf[_.offset..oldLength]);
            @memcpy(newBuffer[remainingLength..], ownedChunk);
            _.allocator.free(prevBuf);
            _.allocator.free(ownedChunk);
            _.buffer = newBuffer;
            _.offset = 0;

            if (_.arrayCache.items.len > 0) {
                const arrOutcome = try _.parseArrayChunks();
                switch (arrOutcome) {
                    .incomplete => { return; },
                    .fatal => { return; },
                    .value => |arrVal| try _.emitReply(arrVal),
                }
            }
        } else if (_.totalChunkSize + ownedChunk.len >= _.bigStrSize) {
            try _.bufferCache.append(_.allocator, ownedChunk);
            let tmp = try _.concatBulkChunks();
            _.bigStrSize = 0;

            // Free all cached chunks except the last one (which is `ownedChunk`, now `_.buffer`).
            const lastIdx = _.bufferCache.items.len - 1;
            let ci: usize = 0;
            while (ci < lastIdx) {
                _.allocator.free(_.bufferCache.items[ci]);
                ci += 1;
            }
            _.bufferCache.clearRetainingCapacity();
            _.buffer = ownedChunk;

            if (_.arrayCache.items.len > 0) {
                _.arrayCache.items[0][_.arrayPos.items[0]] = tmp;
                _.arrayPos.items[0] += 1;
                const arrOutcome = try _.parseArrayChunks();
                switch (arrOutcome) {
                    .incomplete => { return; },
                    .fatal => { return; },
                    .value => |arrVal| {
                        tmp = arrVal;
                    },
                }
            }
            try _.emitReply(tmp);
        } else {
            try _.bufferCache.append(_.allocator, ownedChunk);
            _.totalChunkSize += ownedChunk.len;
            return;
        }

        while (true) {
            const curBuf = _.buffer ?? return;
            if (_.offset >= curBuf.len) {
                break;
            }
            const savedOffset = _.offset;
            const typeByte = curBuf[_.offset];
            _.offset += 1;
            const outcome = try _.parseType(typeByte);
            switch (outcome) {
                .incomplete => {
                    if (_.arrayCache.items.len == 0 && _.bufferCache.items.len == 0) {
                        _.offset = savedOffset;
                    }
                    return;
                },
                .fatal => { return; },
                .value => |val| {
                    if (typeByte == 45) {
                        switch (val) {
                            .reply_error => |re| try _.emitError(re),
                            else => try _.emitReply(val),
                        }
                    } else {
                        try _.emitReply(val);
                    }
                },
            }
        }

        if (doneBuf := _.buffer) {
            _.allocator.free(doneBuf);
            _.buffer = null;
        }
    }
}

/// Alias for `JavascriptRedisParser`.
pub type RedisParser = JavascriptRedisParser;
