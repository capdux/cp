// Source: npm/websocket-extensions@0.3.0 (https://github.com/faye/websocket-extensions-node, Apache-2.0) | Upstream LOC: 604 -> CP LOC: 1364 (225.8%)

const std = @import("std");

/// WebSocket data-frame opcodes (text = 1, binary = 2) that may carry RSV bits.
/// Mirrors `Extensions.MESSAGE_OPCODES = [1, 2]`.
pub const MESSAGE_OPCODES: [2]u8 = .{ @as(u8, 1), @as(u8, 2) };

/// Errors returned by `websocket-extensions` parsing, option validation, and negotiation.
pub const ExtensionError = error{
    UnrecognizedOption,
    InvalidExtensionName,
    InvalidExtensionType,
    DuplicateExtension,
    InvalidHeader,
    InvalidParamValue,
    UnknownExtension,
    RsvBitConflict,
    UnacceptableParameters,
    NoPipeline,
    OutOfMemory,
};

// ============================================================================
// 1. RingBuffer (1:1 port of lib/pipeline/ring_buffer.js)
// ============================================================================

/// Dynamically expanding circular queue mirroring `lib/pipeline/ring_buffer.js`.
pub struct RingBuffer<T> {
    allocator: std.mem.Allocator,
    _bufferSize: usize,
    _buffer: []T?,
    _ringOffset: usize,
    _ringSize: usize,
    _head: usize,
    _tail: usize,
    pub length: usize,

    pub static fn init(allocator: std.mem.Allocator, buffer_size: usize) -> !RingBuffer<T> {
        const cap = if (buffer_size == 0) 1 else buffer_size;
        let buf = try allocator.alloc(T?, cap);
        let i: usize = 0;
        while (i < cap) {
            buf[i] = null;
            i += 1;
        }
        return RingBuffer<T>{
            .allocator = allocator,
            ._bufferSize = cap,
            ._buffer = buf,
            ._ringOffset = 0,
            ._ringSize = cap,
            ._head = 0,
            ._tail = 0,
            .length = 0,
        };
    }

    pub fn deinit(*_) {
        _.allocator.free(_._buffer);
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _._buffer.len) {
            _._buffer[i] = null;
            i += 1;
        }
        _._ringOffset = 0;
        _._ringSize = _._bufferSize;
        _._head = 0;
        _._tail = 0;
        _.length = 0;
    }

    pub fn push(*_, value: T) -> !void {
        let expandBuffer = false;
        let expandRing = false;

        if (_._ringSize < _._bufferSize) {
            expandBuffer = (_._tail == 0);
        } else if (_._ringOffset == _._ringSize) {
            expandBuffer = true;
            expandRing = (_._tail == 0);
        }

        if (expandBuffer) {
            const old_size = _._bufferSize;
            const new_size = old_size * 2;
            let new_buf = try _.allocator.alloc(T?, new_size);
            let i: usize = 0;
            while (i < old_size) {
                new_buf[i] = _._buffer[i];
                i += 1;
            }
            while (i < new_size) {
                new_buf[i] = null;
                i += 1;
            }
            _.allocator.free(_._buffer);
            _._tail = old_size;
            _._buffer = new_buf;
            _._bufferSize = new_size;
            if (expandRing) {
                _._ringSize = _._bufferSize;
            }
        }

        _._buffer[_._tail] = value;
        _.length += 1;
        if (_._tail < _._ringSize) {
            _._ringOffset += 1;
        }
        _._tail = (_._tail + 1) % _._bufferSize;
    }

    pub fn peek() -> T? {
        if (_.length == 0) {
            return null;
        }
        return _._buffer[_._head];
    }

    pub fn shift(*_) -> T? {
        if (_.length == 0) {
            return null;
        }
        const value = _._buffer[_._head];
        _._buffer[_._head] = null;
        _.length -= 1;
        _._ringOffset -= 1;

        if (_._ringOffset == 0 and _.length > 0) {
            _._head = _._ringSize;
            _._ringOffset = _.length;
            _._ringSize = _._bufferSize;
        } else {
            _._head = (_._head + 1) % _._ringSize;
        }
        return value;
    }
}

// ============================================================================
// 2. Pledge (1:1 port of lib/pipeline/pledge.js)
// ============================================================================

/// Callback signature for `Pledge.then`.
pub type PledgeCallback = *const fn (*anyopaque?) void;

pub struct PledgeEntry {
    pub cb: PledgeCallback,
    pub ctx: *anyopaque?,
}

/// Lightweight one-shot completion promise mirroring `lib/pipeline/pledge.js`.
pub struct Pledge {
    pub const QUEUE_SIZE: usize = 4;

    _complete: bool,
    _callbacks: RingBuffer<PledgeEntry>,

    pub static fn init(allocator: std.mem.Allocator) -> !Pledge {
        return Pledge{
            ._complete = false,
            ._callbacks = try RingBuffer<PledgeEntry>.init(allocator, QUEUE_SIZE),
        };
    }

    pub fn deinit(*_) {
        _._callbacks.deinit();
    }

    pub fn isComplete() -> bool {
        return _._complete;
    }

    pub fn then(*_, cb: PledgeCallback, ctx: *anyopaque?) -> !void {
        if (_._complete) {
            cb(ctx);
        } else {
            try _._callbacks.push(PledgeEntry{ .cb = cb, .ctx = ctx });
        }
    }

    pub fn done(*_) {
        _._complete = true;
        while (_._callbacks.length > 0) {
            const entry = _._callbacks.shift();
            if (entry != null) {
                entry.?.cb(entry.?.ctx);
            }
        }
    }
}

/// Barrier state backing `Pledge.all(list)`.
pub struct PledgeAll {
    pub pending: usize,
    pub pledge: Pledge,

    pub static fn init(allocator: std.mem.Allocator, count: usize) -> !PledgeAll {
        let pa = PledgeAll{
            .pending = count,
            .pledge = try Pledge.init(allocator),
        };
        if (count == 0) {
            pa.pledge.done();
        }
        return pa;
    }

    pub fn deinit(*_) {
        _.pledge.deinit();
    }

    pub fn notifyOne(*_) {
        if (_.pending > 0) {
            _.pending -= 1;
            if (_.pending == 0) {
                _.pledge.done();
            }
        }
    }
}

fn pledgeAllTick(ctx: *anyopaque?) {
    if (ctx == null) {
        return;
    }
    const pa: *PledgeAll = unsafe { @ptrCast(@alignCast(ctx.?)) };
    pa.notifyOne();
}

/// Attach a slice of `Pledge` pointers to a `PledgeAll` barrier (mirrors `Pledge.all(list)`).
pub fn pledgeAllAttach(pa: *PledgeAll, list: []*Pledge) -> !void {
    if (list.len == 0) {
        pa.pledge.done();
        return;
    }
    let i: usize = list.len;
    while (i > 0) {
        i -= 1;
        try list[i].then(pledgeAllTick, pa);
    }
}

// ============================================================================
// 3. Parser & Offers (1:1 port of lib/parser.js)
// ============================================================================

/// Scalar value for a WebSocket extension parameter (`true`, number, or token string).
pub enum ParamScalarTag {
    Flag,
    Number,
    Str,
}

pub struct ParamScalar {
    pub tag: ParamScalarTag,
    pub flag_val: bool,
    pub num_val: f64,
    pub str_val: ([]u8)?,

    pub static fn flag() -> ParamScalar {
        return ParamScalar{ .tag = .Flag, .flag_val = true, .num_val = 0, .str_val = null };
    }

    pub static fn number(n: f64) -> ParamScalar {
        return ParamScalar{ .tag = .Number, .flag_val = false, .num_val = n, .str_val = null };
    }

    pub static fn text(allocator: std.mem.Allocator, s: []const u8) -> !ParamScalar {
        return ParamScalar{
            .tag = .Str,
            .flag_val = false,
            .num_val = 0,
            .str_val = try allocator.dupe(u8, s),
        };
    }

    pub fn clone(allocator: std.mem.Allocator) -> !ParamScalar {
        return switch (_.tag) {
            .Flag => ParamScalar.flag(),
            .Number => ParamScalar.number(_.num_val),
            .Str => try ParamScalar.text(allocator, _.str_val.?),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.str_val != null) {
            allocator.free(_.str_val.?);
            _.str_val = null;
        }
    }
}

/// Extension parameter entry: preserves single or multi-valued parameters for the same key.
pub struct ParamEntry {
    pub key: []u8,
    pub values: std.ArrayListUnmanaged(ParamScalar),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.key);
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].deinit(allocator);
            i += 1;
        }
        _.values.deinit(allocator);
    }

    pub fn isMulti() -> bool {
        return _.values.items.len > 1;
    }
}

/// Ordered parameter map for a single extension offer or response.
pub struct ParamMap {
    pub entries: std.ArrayListUnmanaged(ParamEntry),

    pub static fn init() -> ParamMap {
        return ParamMap{ .entries = .{} };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit(allocator);
    }

    pub fn find(key: []const u8) -> ParamEntry? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return _.entries.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn addParam(*_, allocator: std.mem.Allocator, key: []const u8, val: ParamScalar) -> !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                try _.entries.items[i].values.append(allocator, val);
                return;
            }
            i += 1;
        }
        let entry = ParamEntry{
            .key = try allocator.dupe(u8, key),
            .values = .{},
        };
        errdefer entry.deinit(allocator);
        try entry.values.append(allocator, val);
        try _.entries.append(allocator, entry);
    }
}

/// Single parsed offer `{ name, params }` stored inside `Offers`.
pub struct OfferEntry {
    pub name: []u8,
    pub params: ParamMap,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
        _.params.deinit(allocator);
    }
}

/// Callback type for `Offers.eachOffer`.
pub type EachOfferCallback = *const fn (*anyopaque?, []const u8, *const ParamMap) void;

/// Collection of parsed extension offers preserving insertion order and lookup by name.
/// 1:1 port of `Offers` in `lib/parser.js`.
pub struct Offers {
    allocator: std.mem.Allocator,
    pub in_order: std.ArrayListUnmanaged(OfferEntry),

    pub static fn init(allocator: std.mem.Allocator) -> Offers {
        return Offers{
            .allocator = allocator,
            .in_order = .{},
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.in_order.items.len) {
            _.in_order.items[i].deinit(_.allocator);
            i += 1;
        }
        _.in_order.deinit(_.allocator);
    }

    pub fn push(*_, name: []const u8, params: ParamMap) -> !void {
        const dup_name = try _.allocator.dupe(u8, name);
        errdefer _.allocator.free(dup_name);
        try _.in_order.append(_.allocator, OfferEntry{
            .name = dup_name,
            .params = params,
        });
    }

    pub fn eachOffer(cb: EachOfferCallback, ctx: *anyopaque?) {
        let i: usize = 0;
        while (i < _.in_order.items.len) {
            cb(ctx, _.in_order.items[i].name, &_.in_order.items[i].params);
            i += 1;
        }
    }

    pub fn byName(allocator: std.mem.Allocator, name: []const u8) -> !std.ArrayListUnmanaged(*const ParamMap) {
        let out: std.ArrayListUnmanaged(*const ParamMap) = .{};
        let i: usize = 0;
        while (i < _.in_order.items.len) {
            if (std.mem.eql(u8, _.in_order.items[i].name, name)) {
                try out.append(allocator, &_.in_order.items[i].params);
            }
            i += 1;
        }
        return out;
    }

    pub fn toArray() -> []const OfferEntry {
        return _.in_order.items;
    }
}

/// RFC 2616 / RFC 6455 token character predicate: `[!#$%&'*+\-.^_`|~0-9A-Za-z]`.
pub fn isTokenChar(ch: u8) -> bool {
    if ((ch >= '0' and ch <= '9') or (ch >= 'A' and ch <= 'Z') or (ch >= 'a' and ch <= 'z')) {
        return true;
    }
    return switch (ch) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

/// Return `true` if `s` is a non-empty valid RFC 2616 token (`!NOTOKEN.test(s)`).
pub fn isValidToken(s: []const u8) -> bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (!isTokenChar(s[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Exact match for upstream `NUMBER = /^-?(0|[1-9][0-9]*)(\.[0-9]+)?$/`.
pub fn isNumberString(s: []const u8) -> bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    if (s[i] == '-') {
        i += 1;
        if (i >= s.len) {
            return false;
        }
    }
    if (s[i] == '0') {
        i += 1;
    } else if (s[i] >= '1' and s[i] <= '9') {
        i += 1;
        while (i < s.len and s[i] >= '0' and s[i] <= '9') {
            i += 1;
        }
    } else {
        return false;
    }
    if (i == s.len) {
        return true;
    }
    if (s[i] != '.') {
        return false;
    }
    i += 1;
    if (i >= s.len) {
        return false;
    }
    while (i < s.len) {
        if (s[i] < '0' or s[i] > '9') {
            return false;
        }
        i += 1;
    }
    return true;
}

fn skipLws(s: []const u8, start: usize) -> usize {
    // Mirrors `LWS = /[ \t]*(?:\r\n[ \t]+)*/`
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t')) {
        i += 1;
    }
    while (i + 2 < s.len and s[i] == '\r' and s[i + 1] == '\n' and (s[i + 2] == ' ' or s[i + 2] == '\t')) {
        i += 2;
        while (i < s.len and (s[i] == ' ' or s[i] == '\t')) {
            i += 1;
        }
    }
    return i;
}

fn readToken(s: []const u8, start: usize) -> usize {
    let i = start;
    while (i < s.len and isTokenChar(s[i])) {
        i += 1;
    }
    return i;
}

fn isQdText(ch: u8) -> bool {
    // [^\x00-\x08\x0a-\x1f\x7f"\\]
    if (ch <= 0x08) {
        return false;
    }
    if (ch >= 0x0a and ch <= 0x1f) {
        return false;
    }
    if (ch == 0x7f or ch == '"' or ch == '\\') {
        return false;
    }
    return true;
}

/// RFC 6455 `Sec-WebSocket-Extensions` header parser and serializer (`lib/parser.js`).
pub struct Parser {
    /// Parse a `Sec-WebSocket-Extensions` header string into an `Offers` collection.
    pub static fn parseHeader(allocator: std.mem.Allocator, header_opt: ([]const u8)?) -> !Offers {
        let offers = Offers.init(allocator);
        errdefer offers.deinit();

        if (header_opt == null) {
            return offers;
        }
        const header = header_opt.?;
        if (header.len == 0) {
            return offers;
        }

        let pos: usize = 0;
        while (true) {
            const name_end = readToken(header, pos);
            if (name_end == pos) {
                return ExtensionError.InvalidHeader;
            }
            const ext_name = header[pos..name_end];
            pos = name_end;

            let params = ParamMap.init();
            errdefer params.deinit(allocator);

            while (true) {
                const after_lws = skipLws(header, pos);
                if (after_lws >= header.len or header[after_lws] != ';') {
                    break;
                }
                pos = skipLws(header, after_lws + 1);
                const key_end = readToken(header, pos);
                if (key_end == pos) {
                    return ExtensionError.InvalidHeader;
                }
                const key = header[pos..key_end];
                pos = key_end;

                const eq_pos = skipLws(header, pos);
                if (eq_pos < header.len and header[eq_pos] == '=') {
                    pos = skipLws(header, eq_pos + 1);
                    if (pos >= header.len) {
                        return ExtensionError.InvalidHeader;
                    }
                    if (header[pos] == '"') {
                        pos += 1;
                        let unescaped: std.ArrayListUnmanaged(u8) = .{};
                        defer unescaped.deinit(allocator);
                        let closed = false;
                        while (pos < header.len) {
                            const ch = header[pos];
                            if (ch == '"') {
                                pos += 1;
                                closed = true;
                                break;
                            } else if (ch == '\\') {
                                if (pos + 1 >= header.len or header[pos + 1] > 0x7f) {
                                    return ExtensionError.InvalidHeader;
                                }
                                try unescaped.append(allocator, header[pos + 1]);
                                pos += 2;
                            } else if (isQdText(ch)) {
                                try unescaped.append(allocator, ch);
                                pos += 1;
                            } else {
                                return ExtensionError.InvalidHeader;
                            }
                        }
                        if (!closed) {
                            return ExtensionError.InvalidHeader;
                        }
                        const scalar = if (isNumberString(unescaped.items))
                            ParamScalar.number(std.fmt.parseFloat(f64, unescaped.items) catch 0)
                        else
                            try ParamScalar.text(allocator, unescaped.items);
                        try params.addParam(allocator, key, scalar);
                    } else {
                        const val_end = readToken(header, pos);
                        if (val_end == pos) {
                            return ExtensionError.InvalidHeader;
                        }
                        const raw_val = header[pos..val_end];
                        pos = val_end;
                        const scalar = if (isNumberString(raw_val))
                            ParamScalar.number(std.fmt.parseFloat(f64, raw_val) catch 0)
                        else
                            try ParamScalar.text(allocator, raw_val);
                        try params.addParam(allocator, key, scalar);
                    }
                } else {
                    try params.addParam(allocator, key, ParamScalar.flag());
                }
            }

            try offers.push(ext_name, params);

            const sep_pos = skipLws(header, pos);
            if (sep_pos == header.len) {
                break;
            }
            if (header[sep_pos] != ',') {
                return ExtensionError.InvalidHeader;
            }
            pos = skipLws(header, sep_pos + 1);
            if (pos >= header.len) {
                return ExtensionError.InvalidHeader;
            }
        }

        return offers;
    }

    /// Serialize an extension name and parameter map into `name; k1; k2=v2` format.
    pub static fn serializeParams(allocator: std.mem.Allocator, name: []const u8, params: *const ParamMap) -> ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);

        try out.appendSlice(allocator, name);
        let i: usize = 0;
        while (i < params.entries.items.len) {
            const entry = &params.entries.items[i];
            let j: usize = 0;
            while (j < entry.values.items.len) {
                const val = &entry.values.items[j];
                try out.appendSlice(allocator, "; ");
                switch (val.tag) {
                    .Flag => {
                        try out.appendSlice(allocator, entry.key);
                    },
                    .Number => {
                        const formatted = try std.fmt.allocPrint(allocator, "{s}={d}", .{ entry.key, val.num_val });
                        defer allocator.free(formatted);
                        try out.appendSlice(allocator, formatted);
                    },
                    .Str => {
                        const s = val.str_val.?;
                        if (!isValidToken(s)) {
                            return ExtensionError.InvalidParamValue;
                        }
                        try out.appendSlice(allocator, entry.key);
                        try out.append(allocator, '=');
                        try out.appendSlice(allocator, s);
                    },
                }
                j += 1;
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// 4. Extension, Session, Frame & Message Types
// ============================================================================

/// WebSocket frame header bits inspected by `Extensions.validFrameRsv`.
pub struct WebSocketFrame {
    pub opcode: u8,
    pub rsv1: bool,
    pub rsv2: bool,
    pub rsv3: bool,
}

/// WebSocket message passed through `processIncomingMessage` / `processOutgoingMessage`.
pub struct WebSocketMessage {
    pub rsv1: bool,
    pub rsv2: bool,
    pub rsv3: bool,
    pub opcode: u8,
    pub data: []const u8,
}

/// Callback invoked when a pipeline finishes processing a message.
pub type MessageCallback = *const fn (*anyopaque?, ([]const u8)?, (*WebSocketMessage)?) void;

/// Callback invoked when `Extensions.close` finishes draining all sessions.
pub type CloseCallback = *const fn (*anyopaque?) void;

/// Options passed to `Extensions.init(options)`.
pub struct ExtensionOptions {
    pub maxLength: usize?,

    pub static fn default() -> ExtensionOptions {
        return ExtensionOptions{ .maxLength = null };
    }
}

pub type GenerateOfferFn = *const fn (*anyopaque?, std.mem.Allocator) anyerror!std.ArrayListUnmanaged(ParamMap);
pub type ActivateFn = *const fn (*anyopaque?, *const ParamMap) bool;
pub type GenerateResponseFn = *const fn (*anyopaque?, std.mem.Allocator) anyerror!ParamMap;
pub type ProcessMessageFn = *const fn (*anyopaque?, *WebSocketMessage) ([]const u8)?;
pub type SessionCloseFn = *const fn (*anyopaque?) void;
pub type CreateClientSessionFn = *const fn (*anyopaque?, ExtensionOptions) ExtensionSession?;
pub type CreateServerSessionFn = *const fn (*anyopaque?, []const *const ParamMap, ExtensionOptions) ExtensionSession?;

/// Per-connection session created by an `ExtensionDef`.
pub struct ExtensionSession {
    pub ctx: *anyopaque?,
    pub generateOfferFn: GenerateOfferFn?,
    pub activateFn: ActivateFn?,
    pub generateResponseFn: GenerateResponseFn?,
    pub processIncomingFn: ProcessMessageFn?,
    pub processOutgoingFn: ProcessMessageFn?,
    pub closeFn: SessionCloseFn?,

    pub fn close() {
        if (_.closeFn != null) {
            _.closeFn.?( _.ctx );
        }
    }
}

/// Extension descriptor registered via `Extensions.add(ext)`.
pub struct ExtensionDef {
    pub name: []const u8,
    pub ext_type: []const u8,
    pub rsv1: bool,
    pub rsv2: bool,
    pub rsv3: bool,
    pub ctx: *anyopaque?,
    pub createClientSessionFn: CreateClientSessionFn?,
    pub createServerSessionFn: CreateServerSessionFn?,
}

// ============================================================================
// 5. Functor, Cell & Pipeline (1:1 port of lib/pipeline/*.js)
// ============================================================================

pub struct FunctorRecord {
    pub err_msg: ([]const u8)?,
    pub message: (*WebSocketMessage)?,
    pub cb: MessageCallback,
    pub ctx: *anyopaque?,
    pub done: bool,
}

/// Ordered per-direction invocation queue mirroring `lib/pipeline/functor.js`.
pub struct Functor {
    pub const QUEUE_SIZE: usize = 8;

    _session: ExtensionSession,
    _is_incoming: bool,
    _queue: RingBuffer<FunctorRecord>,
    _stopped: bool,
    pub pending: usize,

    pub static fn init(allocator: std.mem.Allocator, session: ExtensionSession, is_incoming: bool) -> !Functor {
        return Functor{
            ._session = session,
            ._is_incoming = is_incoming,
            ._queue = try RingBuffer<FunctorRecord>.init(allocator, QUEUE_SIZE),
            ._stopped = false,
            .pending = 0,
        };
    }

    pub fn deinit(*_) {
        _._queue.deinit();
    }

    pub fn call(*_, err_msg: ([]const u8)?, message: (*WebSocketMessage)?, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_._stopped) {
            return;
        }
        let rec = FunctorRecord{
            .err_msg = err_msg,
            .message = message,
            .cb = cb,
            .ctx = ctx,
            .done = false,
        };
        if (rec.err_msg != null) {
            rec.done = true;
            try _._queue.push(rec);
            _._stop();
            _._flushQueue();
            return;
        }

        let proc_err: ([]const u8)? = null;
        if (message != null) {
            if (_._is_incoming and _._session.processIncomingFn != null) {
                proc_err = _._session.processIncomingFn.?( _._session.ctx, message.? );
            } else if (!_._is_incoming and _._session.processOutgoingFn != null) {
                proc_err = _._session.processOutgoingFn.?( _._session.ctx, message.? );
            }
        }

        if (proc_err != null) {
            rec.err_msg = proc_err;
            rec.message = null;
            rec.done = true;
            try _._queue.push(rec);
            _._stop();
            _._flushQueue();
        } else {
            rec.done = true;
            try _._queue.push(rec);
            _._flushQueue();
        }
    }

    fn _stop(*_) {
        _.pending = _._queue.length;
        _._stopped = true;
    }

    fn _flushQueue(*_) {
        while (_._queue.length > 0) {
            const top = _._queue.peek();
            if (top == null or !top.?.done) {
                break;
            }
            const rec = _._queue.shift().?;
            if (rec.err_msg != null) {
                _.pending = 0;
                _._queue.clear();
            } else if (_.pending > 0) {
                _.pending -= 1;
            }
            rec.cb(rec.ctx, rec.err_msg, rec.message);
        }
    }
}

/// Extension pipeline cell wrapping incoming & outgoing `Functor`s (`lib/pipeline/cell.js`).
pub struct Cell {
    allocator: std.mem.Allocator,
    pub ext: ExtensionDef,
    pub session: ExtensionSession?,
    pub incoming_functor: Functor,
    pub outgoing_functor: Functor,
    pub closed: Pledge?,

    pub static fn init(allocator: std.mem.Allocator, ext: ExtensionDef, session: ExtensionSession) -> !Cell {
        return Cell{
            .allocator = allocator,
            .ext = ext,
            .session = session,
            .incoming_functor = try Functor.init(allocator, session, true),
            .outgoing_functor = try Functor.init(allocator, session, false),
            .closed = null,
        };
    }

    pub fn deinit(*_) {
        _.incoming_functor.deinit();
        _.outgoing_functor.deinit();
        if (_.closed != null) {
            _.closed.?.deinit();
        }
    }

    pub fn pending(*_, is_incoming: bool) {
        if (is_incoming) {
            if (!_.incoming_functor._stopped) {
                _.incoming_functor.pending += 1;
            }
        } else {
            if (!_.outgoing_functor._stopped) {
                _.outgoing_functor.pending += 1;
            }
        }
    }

    pub fn incoming(*_, err_msg: ([]const u8)?, message: (*WebSocketMessage)?, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        try _.incoming_functor.call(err_msg, message, cb, ctx);
        _._doClose();
    }

    pub fn outgoing(*_, err_msg: ([]const u8)?, message: (*WebSocketMessage)?, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        try _.outgoing_functor.call(err_msg, message, cb, ctx);
        _._doClose();
    }

    pub fn close(*_) -> !*Pledge {
        if (_.closed == null) {
            _.closed = try Pledge.init(_.allocator);
        }
        _._doClose();
        return &_.closed.?;
    }

    fn _doClose(*_) {
        if (_.closed == null) {
            return;
        }
        if (_.incoming_functor.pending + _.outgoing_functor.pending != 0) {
            return;
        }
        if (_.session != null) {
            _.session.?.close();
            _.session = null;
        }
        _.closed.?.done();
    }
}

/// Active session pair `[ext, session]`.
pub struct SessionRecord {
    pub ext: ExtensionDef,
    pub session: ExtensionSession,
}

struct StepCapture {
    pub err_msg: ([]const u8)?,
    pub msg: (*WebSocketMessage)?,
}

fn captureStepCb(ctx: *anyopaque?, err_msg: ([]const u8)?, msg: (*WebSocketMessage)?) {
    if (ctx == null) {
        return;
    }
    const cap: *StepCapture = unsafe { @ptrCast(@alignCast(ctx.?)) };
    cap.err_msg = err_msg;
    cap.msg = msg;
}

/// Bi-directional extension processing pipeline (`lib/pipeline/index.js`).
pub struct Pipeline {
    allocator: std.mem.Allocator,
    pub cells: std.ArrayListUnmanaged(Cell),
    pub stopped_incoming: bool,
    pub stopped_outgoing: bool,

    pub static fn init(allocator: std.mem.Allocator, sessions: []const SessionRecord) -> !Pipeline {
        let cells: std.ArrayListUnmanaged(Cell) = .{};
        errdefer {
            let k: usize = 0;
            while (k < cells.items.len) {
                cells.items[k].deinit();
                k += 1;
            }
            cells.deinit(allocator);
        }
        let i: usize = 0;
        while (i < sessions.len) {
            try cells.append(allocator, try Cell.init(allocator, sessions[i].ext, sessions[i].session));
            i += 1;
        }
        return Pipeline{
            .allocator = allocator,
            .cells = cells,
            .stopped_incoming = false,
            .stopped_outgoing = false,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.cells.items.len) {
            _.cells.items[i].deinit();
            i += 1;
        }
        _.cells.deinit(_.allocator);
    }

    pub fn processIncomingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_.stopped_incoming) {
            return;
        }
        let n = _.cells.items.len;
        while (n > 0) {
            n -= 1;
            _.cells.items[n].pending(true);
        }
        let cur_err: ([]const u8)? = null;
        let cur_msg: (*WebSocketMessage)? = message;
        let idx: usize = _.cells.items.len;
        while (idx > 0) {
            idx -= 1;
            let cap = StepCapture{ .err_msg = null, .msg = null };
            try _.cells.items[idx].incoming(cur_err, cur_msg, captureStepCb, &cap);
            if (cap.err_msg != null) {
                _.stopped_incoming = true;
            }
            cur_err = cap.err_msg;
            cur_msg = cap.msg;
        }
        cb(ctx, cur_err, cur_msg);
    }

    pub fn processOutgoingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_.stopped_outgoing) {
            return;
        }
        let n = _.cells.items.len;
        while (n > 0) {
            n -= 1;
            _.cells.items[n].pending(false);
        }
        let cur_err: ([]const u8)? = null;
        let cur_msg: (*WebSocketMessage)? = message;
        let idx: usize = 0;
        while (idx < _.cells.items.len) {
            let cap = StepCapture{ .err_msg = null, .msg = null };
            try _.cells.items[idx].outgoing(cur_err, cur_msg, captureStepCb, &cap);
            if (cap.err_msg != null) {
                _.stopped_outgoing = true;
            }
            cur_err = cap.err_msg;
            cur_msg = cap.msg;
        }
        cb(ctx, cur_err, cur_msg);
    }

    pub fn close(*_, cb: CloseCallback?, ctx: *anyopaque?) -> !void {
        _.stopped_incoming = true;
        _.stopped_outgoing = true;

        let pledges: std.ArrayListUnmanaged(*Pledge) = .{};
        defer pledges.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.cells.items.len) {
            const p = try _.cells.items[i].close();
            try pledges.append(_.allocator, p);
            i += 1;
        }
        if (cb != null) {
            let all_p = try PledgeAll.init(_.allocator, pledges.items.len);
            defer all_p.deinit();
            try pledgeAllAttach(&all_p, pledges.items);
            try all_p.pledge.then(cb.?, ctx);
        }
    }
}

// ============================================================================
// 6. Extensions Manager (1:1 port of lib/websocket_extensions.js)
// ============================================================================

/// Validate an array of option key names against `valid_keys` (`Extensions.validateOptions`).
pub fn validateOptionKeys(keys: []const []const u8, valid_keys: []const []const u8) -> !void {
    let i: usize = 0;
    while (i < keys.len) {
        let found = false;
        let j: usize = 0;
        while (j < valid_keys.len) {
            if (std.mem.eql(u8, keys[i], valid_keys[j])) {
                found = true;
                break;
            }
            j += 1;
        }
        if (!found) {
            return ExtensionError.UnrecognizedOption;
        }
        i += 1;
    }
}

/// Generic WebSocket extension negotiation & message processing manager.
/// 1:1 port of `Extensions` in `npm/websocket-extensions@0.3.0`.
pub struct Extensions {
    allocator: std.mem.Allocator,
    _rsv1: ([]const u8)?,
    _rsv2: ([]const u8)?,
    _rsv3: ([]const u8)?,
    pub options: ExtensionOptions,
    _inOrder: std.ArrayListUnmanaged(ExtensionDef),
    _sessions: std.ArrayListUnmanaged(SessionRecord),
    _pipeline: Pipeline?,

    pub static fn init(allocator: std.mem.Allocator, options: ExtensionOptions?) -> Extensions {
        return Extensions{
            .allocator = allocator,
            ._rsv1 = null,
            ._rsv2 = null,
            ._rsv3 = null,
            .options = if (options != null) options.? else ExtensionOptions.default(),
            ._inOrder = .{},
            ._sessions = .{},
            ._pipeline = null,
        };
    }

    pub fn deinit(*_) {
        if (_._pipeline != null) {
            _._pipeline.?.deinit();
            _._pipeline = null;
        }
        _._inOrder.deinit(_.allocator);
        _._sessions.deinit(_.allocator);
    }

    /// Register an extension (`Extensions.prototype.add`).
    pub fn add(*_, ext: ExtensionDef) -> !void {
        if (ext.name.len == 0) {
            return ExtensionError.InvalidExtensionName;
        }
        if (!std.mem.eql(u8, ext.ext_type, "permessage")) {
            return ExtensionError.InvalidExtensionType;
        }
        let i: usize = 0;
        while (i < _._inOrder.items.len) {
            if (std.mem.eql(u8, _._inOrder.items[i].name, ext.name)) {
                return ExtensionError.DuplicateExtension;
            }
            i += 1;
        }
        try _._inOrder.append(_.allocator, ext);
    }

    /// Generate a client `Sec-WebSocket-Extensions` offer header (`Extensions.prototype.generateOffer`).
    pub fn generateOffer(*_) -> !([]u8)? {
        _._sessions.clearRetainingCapacity();
        let parts: std.ArrayListUnmanaged([]u8) = .{};
        defer {
            let k: usize = 0;
            while (k < parts.items.len) {
                _.allocator.free(parts.items[k]);
                k += 1;
            }
            parts.deinit(_.allocator);
        }

        let i: usize = 0;
        while (i < _._inOrder.items.len) {
            const ext = _._inOrder.items[i];
            if (ext.createClientSessionFn != null) {
                const sess_opt = ext.createClientSessionFn.?( ext.ctx, _.options );
                if (sess_opt != null) {
                    const sess = sess_opt.?;
                    try _._sessions.append(_.allocator, SessionRecord{ .ext = ext, .session = sess });
                    if (sess.generateOfferFn != null) {
                        let offer_list = try sess.generateOfferFn.?( sess.ctx, _.allocator );
                        defer {
                            let m: usize = 0;
                            while (m < offer_list.items.len) {
                                offer_list.items[m].deinit(_.allocator);
                                m += 1;
                            }
                            offer_list.deinit(_.allocator);
                        }
                        let j: usize = 0;
                        while (j < offer_list.items.len) {
                            const serialized = try Parser.serializeParams(_.allocator, ext.name, &offer_list.items[j]);
                            try parts.append(_.allocator, serialized);
                            j += 1;
                        }
                    }
                }
            }
            i += 1;
        }

        if (parts.items.len == 0) {
            return null;
        }
        return try std.mem.join(_.allocator, ", ", parts.items);
    }

    /// Activate client extensions from a server `Sec-WebSocket-Extensions` response header.
    pub fn activate(*_, header: ([]const u8)?) -> !void {
        let responses = try Parser.parseHeader(_.allocator, header);
        defer responses.deinit();

        let active: std.ArrayListUnmanaged(SessionRecord) = .{};
        errdefer active.deinit(_.allocator);

        let i: usize = 0;
        while (i < responses.in_order.items.len) {
            const entry = &responses.in_order.items[i];
            const rec_opt = _.findSessionRecord(entry.name);
            if (rec_opt == null) {
                return ExtensionError.UnknownExtension;
            }
            const rec = rec_opt.?;
            if (_._reserved(rec.ext) != 0) {
                return ExtensionError.RsvBitConflict;
            }
            if (rec.session.activateFn == null or !rec.session.activateFn.?( rec.session.ctx, &entry.params )) {
                return ExtensionError.UnacceptableParameters;
            }
            _._reserve(rec.ext);
            try active.append(_.allocator, rec);
            i += 1;
        }

        _._sessions.deinit(_.allocator);
        _._sessions = active;
        if (_._pipeline != null) {
            _._pipeline.?.deinit();
        }
        _._pipeline = try Pipeline.init(_.allocator, _._sessions.items);
    }

    /// Generate a server `Sec-WebSocket-Extensions` response header from a client offer header.
    pub fn generateResponse(*_, header: ([]const u8)?) -> !([]u8)? {
        let offers = try Parser.parseHeader(_.allocator, header);
        defer offers.deinit();

        let active: std.ArrayListUnmanaged(SessionRecord) = .{};
        errdefer active.deinit(_.allocator);

        let parts: std.ArrayListUnmanaged([]u8) = .{};
        defer {
            let k: usize = 0;
            while (k < parts.items.len) {
                _.allocator.free(parts.items[k]);
                k += 1;
            }
            parts.deinit(_.allocator);
        }

        let i: usize = 0;
        while (i < _._inOrder.items.len) {
            const ext = _._inOrder.items[i];
            let matching = try offers.byName(_.allocator, ext.name);
            defer matching.deinit(_.allocator);

            if (matching.items.len > 0 and _._reserved(ext) == 0 and ext.createServerSessionFn != null) {
                const sess_opt = ext.createServerSessionFn.?( ext.ctx, matching.items, _.options );
                if (sess_opt != null) {
                    const sess = sess_opt.?;
                    _._reserve(ext);
                    try active.append(_.allocator, SessionRecord{ .ext = ext, .session = sess });
                    if (sess.generateResponseFn != null) {
                        let resp_params = try sess.generateResponseFn.?( sess.ctx, _.allocator );
                        defer resp_params.deinit(_.allocator);
                        const serialized = try Parser.serializeParams(_.allocator, ext.name, &resp_params);
                        try parts.append(_.allocator, serialized);
                    }
                }
            }
            i += 1;
        }

        _._sessions.deinit(_.allocator);
        _._sessions = active;
        if (_._pipeline != null) {
            _._pipeline.?.deinit();
        }
        _._pipeline = try Pipeline.init(_.allocator, _._sessions.items);

        if (parts.items.len == 0) {
            return null;
        }
        return try std.mem.join(_.allocator, ", ", parts.items);
    }

    /// Validate whether a WebSocket frame's RSV1/2/3 bits are allowed by active extensions.
    pub fn validFrameRsv(frame: WebSocketFrame) -> bool {
        let allow_rsv1 = false;
        let allow_rsv2 = false;
        let allow_rsv3 = false;

        if (frame.opcode == MESSAGE_OPCODES[0] or frame.opcode == MESSAGE_OPCODES[1]) {
            let i: usize = 0;
            while (i < _._sessions.items.len) {
                const ext = _._sessions.items[i].ext;
                allow_rsv1 = allow_rsv1 or ext.rsv1;
                allow_rsv2 = allow_rsv2 or ext.rsv2;
                allow_rsv3 = allow_rsv3 or ext.rsv3;
                i += 1;
            }
        }

        return (allow_rsv1 or !frame.rsv1) and
            (allow_rsv2 or !frame.rsv2) and
            (allow_rsv3 or !frame.rsv3);
    }

    pub fn processIncomingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_._pipeline == null) {
            return ExtensionError.NoPipeline;
        }
        try _._pipeline.?.processIncomingMessage(message, cb, ctx);
    }

    pub fn processOutgoingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_._pipeline == null) {
            return ExtensionError.NoPipeline;
        }
        try _._pipeline.?.processOutgoingMessage(message, cb, ctx);
    }

    pub fn close(*_, cb: CloseCallback?, ctx: *anyopaque?) -> !void {
        if (_._pipeline == null) {
            if (cb != null) {
                cb.?( ctx );
            }
            return;
        }
        try _._pipeline.?.close(cb, ctx);
    }

    fn findSessionRecord(name: []const u8) -> SessionRecord? {
        let i: usize = 0;
        while (i < _._sessions.items.len) {
            if (std.mem.eql(u8, _._sessions.items[i].ext.name, name)) {
                return _._sessions.items[i];
            }
            i += 1;
        }
        return null;
    }

    fn _reserve(*_, ext: ExtensionDef) {
        if (_._rsv1 == null and ext.rsv1) {
            _._rsv1 = ext.name;
        }
        if (_._rsv2 == null and ext.rsv2) {
            _._rsv2 = ext.name;
        }
        if (_._rsv3 == null and ext.rsv3) {
            _._rsv3 = ext.name;
        }
    }

    fn _reserved(ext: ExtensionDef) -> u8 {
        if (_._rsv1 != null and ext.rsv1) {
            return 1;
        }
        if (_._rsv2 != null and ext.rsv2) {
            return 2;
        }
        if (_._rsv3 != null and ext.rsv3) {
            return 3;
        }
        return 0;
    }
}
