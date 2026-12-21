// Source: npm/redis-parser@3.0.0 (https://github.com/NodeRedis/node-redis-parser, MIT) | Upstream LOC: 555 -> CP LOC: 470 (84.7%)
const std = @import("std");

pub struct ReplyError {
    message: []u8,
    pub static fn init(allocator: std.mem.Allocator, msg: []const u8): !ReplyError { return ReplyError{ message: try unsafe { allocator.dupe(u8, msg) } }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { unsafe { allocator.free(_.message); } }
}

pub struct ParserError {
    message: []u8,
    buffer: []u8,
    offset: usize,
    pub fn deinit(*_, allocator: std.mem.Allocator) { unsafe { allocator.free(_.message); } unsafe { allocator.free(_.buffer); } }
}

pub const RedisValue = union(enum) {
    null_val,
    simple_string: []u8,
    bulk_string: []u8,
    buffer_val: []u8,
    integer: i64,
    string_number: []u8,
    array: []RedisValue,
    reply_error: ReplyError,

    pub fn isNull(): bool { return switch (_) { .null_val => true, else => false }; }
    pub fn asString(): ([]const u8)? {
        return switch (_) { .simple_string => |s| s, .bulk_string => |s| s, .string_number => |s| s, else => null };
    }
    pub fn asBytes(): ([]const u8)? {
        return switch (_) { .buffer_val => |b| b, .simple_string => |s| s, .bulk_string => |s| s, else => null };
    }
    pub fn asInt(): i64? { return switch (_) { .integer => |n| n, else => null }; }
    pub fn asArray(): ([]const RedisValue)? { return switch (_) { .array => |arr| arr, else => null }; }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .null_val, .integer => {},
            .simple_string => |s| unsafe { allocator.free(s) },
            .bulk_string => |s| unsafe { allocator.free(s) },
            .buffer_val => |b| unsafe { allocator.free(b) },
            .string_number => |s| unsafe { allocator.free(s) },
            .reply_error => |*re| re.deinit(allocator),
            .array => |arr| {
                for (i of 0..arr.len) arr[i].deinit(allocator);
                unsafe { allocator.free(arr); }
            },
        }
    }
};

pub type ReturnReplyFn = *const fn ((*anyopaque)?, RedisValue) void;
pub type ReturnErrorFn = *const fn ((*anyopaque)?, ReplyError) void;
pub type ReturnFatalErrorFn = *const fn ((*anyopaque)?, ParserError) void;

pub struct ParserOptions {
    returnBuffers: bool = false,
    stringNumbers: bool = false,
    returnReply: ReturnReplyFn? = null,
    returnError: ReturnErrorFn? = null,
    returnFatalError: ReturnFatalErrorFn? = null,
    userData: (*anyopaque)? = null,
}

const ParseOutcome = union(enum) { incomplete, fatal, value: RedisValue };

pub struct BufferPoolState {
    capacity: usize = 32 * 1024,
    offset: usize = 0,
    counter: usize = 0,
    notDecreased: usize = 0,

    pub fn resize(*_, length: usize) {
        if (_.capacity < length + _.offset) {
            const multiplier: usize = if (length > 1024 * 1024 * 75) 2 else 3;
            if (_.offset > 1024 * 1024 * 111) _.offset = 1024 * 1024 * 50;
            _.capacity = length * multiplier + _.offset;
            _.offset = 0;
            _.counter += 1;
        }
    }

    pub fn decrease(*_) {
        if (_.capacity > 50 * 1024) {
            if (_.counter == 1 || _.notDecreased > _.counter * 2) {
                const minSliceLen = _.capacity / 10;
                const sliceLength = if (minSliceLen < _.offset) _.offset else minSliceLen;
                _.offset = 0;
                _.capacity -= sliceLength;
            } else {
                _.notDecreased += 1;
                if (_.counter > 0) _.counter -= 1;
            }
        } else {
            _.counter = 0;
            _.notDecreased = 0;
        }
    }
}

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

    replies: std.ArrayListUnmanaged(RedisValue) = .empty,
    replyErrors: std.ArrayListUnmanaged(ReplyError) = .empty,
    fatalErrors: std.ArrayListUnmanaged(ParserError) = .empty,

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

    pub fn clearCollected(*_) {
        for (i of 0.._.replies.items.len) _.replies.items[i].deinit(_.allocator);
        _.replies.clearRetainingCapacity();
        for (i of 0.._.replyErrors.items.len) _.replyErrors.items[i].deinit(_.allocator);
        _.replyErrors.clearRetainingCapacity();
        for (i of 0.._.fatalErrors.items.len) _.fatalErrors.items[i].deinit(_.allocator);
        _.fatalErrors.clearRetainingCapacity();
    }

    pub fn reset(*_) {
        if (buf := _.buffer) {
            let ownedInCache = false;
            for (c of _.bufferCache.items) if (c.ptr == buf.ptr) { ownedInCache = true; break; }
            if (!ownedInCache) unsafe { _.allocator.free(buf); }
            _.buffer = null;
        }
        for (c of _.bufferCache.items) unsafe { _.allocator.free(c); }
        _.bufferCache.clearRetainingCapacity();
        for (i of 0.._.arrayCache.items.len) {
            const arr = _.arrayCache.items[i];
            const filled = if (i < _.arrayPos.items.len) _.arrayPos.items[i] else 0;
            for (j of 0..filled) arr[j].deinit(_.allocator);
            unsafe { _.allocator.free(arr); }
        }
        _.arrayCache.clearRetainingCapacity();
        _.arrayPos.clearRetainingCapacity();
        _.offset = 0;
        _.bigStrSize = 0;
        _.totalChunkSize = 0;
    }

    pub fn setReturnBuffers(*_, returnBuffers: bool) { _.optionReturnBuffers = returnBuffers; }
    pub fn setStringNumbers(*_, stringNumbers: bool) { _.optionStringNumbers = stringNumbers; }

    fn emitReply(*_, val: RedisValue): !void {
        if (cb := _.returnReplyCb) cb(_.userData, val) else try _.replies.append(_.allocator, val);
    }
    fn emitError(*_, errVal: ReplyError): !void {
        if (cb := _.returnErrorCb) cb(_.userData, errVal) else try _.replyErrors.append(_.allocator, errVal);
    }
    fn emitFatalError(*_, errVal: ParserError): !void {
        if (cb := _.returnFatalErrorCb) cb(_.userData, errVal) else try _.fatalErrors.append(_.allocator, errVal);
    }

    fn readLine(*_): ([]const u8)? {
        const buf = _.buffer ?? return null;
        if (buf.len < 2 || _.offset >= buf.len) return null;
        const start = _.offset;
        const limit = buf.len - 1;
        let off = start;
        while (off < limit) {
            const ch = buf[off];
            off += 1;
            if (ch == 13) {
                _.offset = off + 1;
                return buf[start .. off - 1];
            }
        }
        return null;
    }

    fn parseSimpleNumbers(*_): i64? {
        const buf = _.buffer ?? return null;
        if (buf.len < 2 || _.offset >= buf.len) return null;
        const limit = buf.len - 1;
        let off = _.offset;
        let number: i64 = 0;
        let sign: i64 = 1;
        if (buf[off] == 45) { sign = -1; off += 1; }
        while (off < limit) {
            const c1 = buf[off];
            off += 1;
            if (c1 == 13) { _.offset = off + 1; return sign * number; }
            number = (number * 10) + @as(i64, @intCast(c1 - 48));
        }
        return null;
    }

    fn parseStringNumbers(*_): !(([]u8)?) {
        const line = _.readLine() ?? return null;
        return try unsafe { _.allocator.dupe(u8, line) };
    }

    fn parseSimpleString(*_): !ParseOutcome {
        const line = _.readLine() ?? return .incomplete;
        const slice = try unsafe { _.allocator.dupe(u8, line) };
        if (_.optionReturnBuffers) return ParseOutcome{ .value = RedisValue{ .buffer_val = slice } };
        return ParseOutcome{ .value = RedisValue{ .simple_string = slice } };
    }

    fn parseLength(*_): i64? { return _.parseSimpleNumbers(); }

    fn parseInteger(*_): !ParseOutcome {
        if (_.optionStringNumbers) {
            if (s := try _.parseStringNumbers()) return ParseOutcome{ .value = RedisValue{ .string_number = s } };
            return .incomplete;
        }
        if (num := _.parseSimpleNumbers()) return ParseOutcome{ .value = RedisValue{ .integer = num } };
        return .incomplete;
    }

    fn parseBulkString(*_): !ParseOutcome {
        const rawLen = _.parseLength() ?? return .incomplete;
        if (rawLen < 0) return ParseOutcome{ .value = .null_val };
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
        const slice = try unsafe { _.allocator.dupe(u8, buf[start..endOff]) };
        if (_.optionReturnBuffers) return ParseOutcome{ .value = RedisValue{ .buffer_val = slice } };
        return ParseOutcome{ .value = RedisValue{ .bulk_string = slice } };
    }

    fn parseError(*_): !ParseOutcome {
        const line = _.readLine() ?? return .incomplete;
        const re = try ReplyError.init(_.allocator, line);
        return ParseOutcome{ .value = RedisValue{ .reply_error = re } };
    }

    fn handleError(*_, typeByte: u8): !ParseOutcome {
        const msg = try std.fmt.allocPrint(_.allocator, "Protocol error, got \"{c}\" as reply type byte", .{typeByte});
        errdefer { unsafe { _.allocator.free(msg); } }
        const bufSnap = if (b := _.buffer) try unsafe { _.allocator.dupe(u8, b) } else try unsafe { _.allocator.dupe(u8, "") };
        const errOffset = _.offset;
        if (b := _.buffer) { unsafe { _.allocator.free(b); } _.buffer = null; }
        try _.emitFatalError(ParserError{ message: msg, buffer: bufSnap, offset: errOffset });
        return .fatal;
    }

    fn pushArrayCache(*_, arr: []RedisValue, pos: usize): !void {
        try _.arrayCache.append(_.allocator, arr);
        try _.arrayPos.append(_.allocator, pos);
    }

    fn parseArray(*_): !ParseOutcome {
        const rawLen = _.parseLength() ?? return .incomplete;
        if (rawLen < 0) return ParseOutcome{ .value = .null_val };
        const responses = try unsafe { _.allocator.alloc(RedisValue, @as(usize, @intCast(rawLen))) };
        return try _.parseArrayElements(responses, 0);
    }

    fn parseArrayChunks(*_): !ParseOutcome {
        const arrIdx = _.arrayCache.items.len - 1;
        let tmp = _.arrayCache.items[arrIdx];
        _.arrayCache.items.len = arrIdx;
        let pos = _.arrayPos.items[arrIdx];
        _.arrayPos.items.len = arrIdx;

        if (_.arrayCache.items.len > 0) {
            const nested = try _.parseArrayChunks();
            switch (nested) {
                .incomplete => { try _.pushArrayCache(tmp, pos); return .incomplete; },
                .fatal => {
                    for (j of 0..pos) tmp[j].deinit(_.allocator);
                    unsafe { _.allocator.free(tmp); }
                    return .fatal;
                },
                .value => |v| { tmp[pos] = v; pos += 1; },
            }
        }
        return try _.parseArrayElements(tmp, pos);
    }

    fn parseArrayElements(*_, responses: []RedisValue, startIdx: usize): !ParseOutcome {
        let i = startIdx;
        while (i < responses.len) {
            if (_.buffer == null) { try _.pushArrayCache(responses, i); return .incomplete; }
            const buf = _.buffer.?;
            const savedOffset = _.offset;
            if (_.offset >= buf.len) { try _.pushArrayCache(responses, i); return .incomplete; }
            const typeByte = buf[_.offset];
            _.offset += 1;
            const outcome = try _.parseType(typeByte);
            switch (outcome) {
                .incomplete => {
                    if (_.arrayCache.items.len == 0 && _.bufferCache.items.len == 0) _.offset = savedOffset;
                    try _.pushArrayCache(responses, i);
                    return .incomplete;
                },
                .fatal => {
                    for (j of 0..i) responses[j].deinit(_.allocator);
                    unsafe { _.allocator.free(responses); }
                    return .fatal;
                },
                .value => |val| { responses[i] = val; i += 1; },
            }
        }
        return ParseOutcome{ .value = RedisValue{ .array = responses } };
    }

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
                const copy = try unsafe { _.allocator.dupe(u8, list[0][oldOffset..sliceEnd]) };
                if (_.optionReturnBuffers) return RedisValue{ .buffer_val = copy };
                return RedisValue{ .bulk_string = copy };
            }
            chunks -= 1;
            endOff = list[list.len - 2].len + endOff;
        }
        if (_.optionReturnBuffers) _.pool.resize(totalLen);

        let out = try unsafe { _.allocator.alloc(u8, totalLen) };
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

    pub fn execute(*_, chunk: []const u8): !void {
        const ownedChunk = try unsafe { _.allocator.dupe(u8, chunk) };
        if (_.buffer == null) {
            _.buffer = ownedChunk;
            _.offset = 0;
        } else if (_.bigStrSize == 0) {
            const prevBuf = _.buffer.?;
            const remainingLength = prevBuf.len - _.offset;
            let newBuffer = try unsafe { _.allocator.alloc(u8, remainingLength + ownedChunk.len) };
            @memcpy(newBuffer[0..remainingLength], prevBuf[_.offset..prevBuf.len]);
            @memcpy(newBuffer[remainingLength..], ownedChunk);
            unsafe { _.allocator.free(prevBuf); }
            unsafe { _.allocator.free(ownedChunk); }
            _.buffer = newBuffer;
            _.offset = 0;
            if (_.arrayCache.items.len > 0) {
                switch (try _.parseArrayChunks()) {
                    .incomplete, .fatal => { return; },
                    .value => |arrVal| try _.emitReply(arrVal),
                }
            }
        } else if (_.totalChunkSize + ownedChunk.len >= _.bigStrSize) {
            try _.bufferCache.append(_.allocator, ownedChunk);
            let tmp = try _.concatBulkChunks();
            _.bigStrSize = 0;
            const lastIdx = _.bufferCache.items.len - 1;
            for (ci of 0..lastIdx) unsafe { _.allocator.free(_.bufferCache.items[ci]); }
            _.bufferCache.clearRetainingCapacity();
            _.buffer = ownedChunk;
            if (_.arrayCache.items.len > 0) {
                _.arrayCache.items[0][_.arrayPos.items[0]] = tmp;
                _.arrayPos.items[0] += 1;
                switch (try _.parseArrayChunks()) {
                    .incomplete, .fatal => { return; },
                    .value => |arrVal| tmp = arrVal,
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
            if (_.offset >= curBuf.len) break;
            const savedOffset = _.offset;
            const typeByte = curBuf[_.offset];
            _.offset += 1;
            switch (try _.parseType(typeByte)) {
                .incomplete => {
                    if (_.arrayCache.items.len == 0 && _.bufferCache.items.len == 0) _.offset = savedOffset;
                    return;
                },
                .fatal => { return; },
                .value => |val| {
                    if (typeByte == 45) {
                        switch (val) {
                            .reply_error => |re| try _.emitError(re),
                            else => try _.emitReply(val),
                        }
                    } else try _.emitReply(val);
                },
            }
        }
        if (doneBuf := _.buffer) { unsafe { _.allocator.free(doneBuf); } _.buffer = null; }
    }
}

pub type RedisParser = JavascriptRedisParser;
