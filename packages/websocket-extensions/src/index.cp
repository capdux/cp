// Source: npm/websocket-extensions@0.3.0 (https://github.com/faye/websocket-extensions-node, Apache-2.0) | Upstream LOC: 604 -> CP LOC: 708 (117.2%)
const std = @import("std");

pub const MESSAGE_OPCODES: [2]u8 = .{ @as(u8, 1), @as(u8, 2) };

pub const ExtensionError = error{
    UnrecognizedOption, InvalidExtensionName, InvalidExtensionType, DuplicateExtension,
    InvalidHeader, InvalidParamValue, UnknownExtension, RsvBitConflict,
    UnacceptableParameters, NoPipeline, OutOfMemory,
};

pub struct RingBuffer<T> {
    allocator: std.mem.Allocator,
    _bufferSize: usize,
    _buffer: []T?,
    _ringOffset: usize = 0,
    _ringSize: usize,
    _head: usize = 0,
    _tail: usize = 0,
    pub length: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, buffer_size: usize) -> !RingBuffer<T> {
        const cap = if (buffer_size == 0) 1 else buffer_size;
        let buf = try allocator.alloc(?T, cap);
        @memset(buf, null);
        return RingBuffer<T>{ .allocator = allocator, ._bufferSize = cap, ._buffer = buf, ._ringSize = cap };
    }
    pub fn deinit(*_) { _.allocator.free(_._buffer); }
    pub fn clear(*_) {
        @memset(_._buffer, null);
        _._ringOffset = 0; _._ringSize = _._bufferSize; _._head = 0; _._tail = 0; _.length = 0;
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
            let new_buf = try _.allocator.alloc(?T, new_size);
            @memcpy(new_buf[0..old_size], _._buffer[0..old_size]);
            @memset(new_buf[old_size..new_size], null);
            _.allocator.free(_._buffer);
            _._tail = old_size;
            _._buffer = new_buf;
            _._bufferSize = new_size;
            if (expandRing) _._ringSize = _._bufferSize;
        }
        _._buffer[_._tail] = value;
        _.length += 1;
        if (_._tail < _._ringSize) _._ringOffset += 1;
        _._tail = (_._tail + 1) % _._bufferSize;
    }
    pub fn peek() -> T? { return if (_.length == 0) null else _._buffer[_._head]; }
    pub fn shift(*_) -> T? {
        if (_.length == 0) return null;
        const value = _._buffer[_._head];
        _._buffer[_._head] = null;
        _.length -= 1;
        _._ringOffset -= 1;
        if (_._ringOffset == 0 and _.length > 0) {
            _._head = _._ringSize; _._ringOffset = _.length; _._ringSize = _._bufferSize;
        } else {
            _._head = (_._head + 1) % _._ringSize;
        }
        return value;
    }
}

pub type PledgeCallback = *const fn (*anyopaque?) void;
pub struct PledgeEntry { pub cb: PledgeCallback, pub ctx: *anyopaque? }

pub struct Pledge {
    pub const QUEUE_SIZE: usize = 4;
    _complete: bool = false,
    _callbacks: RingBuffer<PledgeEntry>,

    pub static fn init(allocator: std.mem.Allocator) -> !Pledge {
        return Pledge{ ._callbacks = try RingBuffer<PledgeEntry>.init(allocator, QUEUE_SIZE) };
    }
    pub fn deinit(*_) { _._callbacks.deinit(); }
    pub fn isComplete() -> bool { return _._complete; }
    pub fn then(*_, cb: PledgeCallback, ctx: *anyopaque?) -> !void {
        if (_._complete) { cb(ctx); } else { try _._callbacks.push(PledgeEntry{ .cb = cb, .ctx = ctx }); }
    }
    pub fn done(*_) {
        _._complete = true;
        while (_._callbacks.length > 0) {
            if (e := _._callbacks.shift()) e.cb(e.ctx);
        }
    }
}

pub struct PledgeAll {
    pub pending: usize,
    pub pledge: Pledge,

    pub static fn init(allocator: std.mem.Allocator, count: usize) -> !PledgeAll {
        let pa = PledgeAll{ .pending = count, .pledge = try Pledge.init(allocator) };
        if (count == 0) pa.pledge.done();
        return pa;
    }
    pub fn deinit(*_) { _.pledge.deinit(); }
    pub fn notifyOne(*_) {
        if (_.pending > 0) {
            _.pending -= 1;
            if (_.pending == 0) _.pledge.done();
        }
    }
}

fn pledgeAllTick(ctx: *anyopaque?) {
    if (ctx == null) return;
    const pa: *PledgeAll = unsafe { @ptrCast(@alignCast(ctx.?)) };
    pa.notifyOne();
}

pub fn pledgeAllAttach(pa: *PledgeAll, list: []*Pledge) -> !void {
    if (list.len == 0) { pa.pledge.done(); return; }
    let i: usize = list.len;
    while (i > 0) { i -= 1; try list[i].then(pledgeAllTick, pa); }
}

pub enum ParamScalarTag { Flag, Number, Str }

pub struct ParamScalar {
    pub tag: ParamScalarTag,
    pub flag_val: bool = false,
    pub num_val: f64 = 0,
    pub str_val: ([]u8)? = null,

    pub static fn flag() -> ParamScalar { return ParamScalar{ .tag = .Flag, .flag_val = true }; }
    pub static fn number(n: f64) -> ParamScalar { return ParamScalar{ .tag = .Number, .num_val = n }; }
    pub static fn text(allocator: std.mem.Allocator, s: []const u8) -> !ParamScalar {
        return ParamScalar{ .tag = .Str, .str_val = try allocator.dupe(u8, s) };
    }
    pub fn clone(allocator: std.mem.Allocator) -> !ParamScalar {
        return switch (_.tag) {
            .Flag => ParamScalar.flag(),
            .Number => ParamScalar.number(_.num_val),
            .Str => try ParamScalar.text(allocator, _.str_val.?),
        };
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.str_val) { allocator.free(s); _.str_val = null; }
    }
}

pub struct ParamEntry {
    pub key: []u8,
    pub values: std.ArrayListUnmanaged(ParamScalar) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.key);
        for (*v of _.values.items) v.deinit(allocator);
        _.values.deinit(allocator);
    }
    pub fn isMulti() -> bool { return _.values.items.len > 1; }
}

pub struct ParamMap {
    pub entries: std.ArrayListUnmanaged(ParamEntry) = .empty,

    pub static fn init() -> ParamMap { return ParamMap{}; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(allocator);
        _.entries.deinit(allocator);
    }
    pub fn find(key: []const u8) -> ParamEntry? {
        for (e of _.entries.items) { if (std.mem.eql(u8, e.key, key)) return e; }
        return null;
    }
    pub fn addParam(*_, allocator: std.mem.Allocator, key: []const u8, val: ParamScalar) -> !void {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) { try e.values.append(allocator, val); return; }
        }
        let entry = ParamEntry{ .key = try allocator.dupe(u8, key) };
        errdefer entry.deinit(allocator);
        try entry.values.append(allocator, val);
        try _.entries.append(allocator, entry);
    }
}

pub struct OfferEntry {
    pub name: []u8,
    pub params: ParamMap,
    pub fn deinit(*_, allocator: std.mem.Allocator) { allocator.free(_.name); _.params.deinit(allocator); }
}

pub type EachOfferCallback = *const fn (*anyopaque?, []const u8, *const ParamMap) void;

pub struct Offers {
    allocator: std.mem.Allocator,
    pub in_order: std.ArrayListUnmanaged(OfferEntry) = .empty,

    pub static fn init(allocator: std.mem.Allocator) -> Offers { return Offers{ .allocator = allocator }; }
    pub fn deinit(*_) {
        for (*e of _.in_order.items) e.deinit(_.allocator);
        _.in_order.deinit(_.allocator);
    }
    pub fn push(*_, name: []const u8, params: ParamMap) -> !void {
        const dup_name = try _.allocator.dupe(u8, name);
        errdefer _.allocator.free(dup_name);
        try _.in_order.append(_.allocator, OfferEntry{ .name = dup_name, .params = params });
    }
    pub fn eachOffer(cb: EachOfferCallback, ctx: *anyopaque?) {
        for (e of _.in_order.items) cb(ctx, e.name, &e.params);
    }
    pub fn byName(allocator: std.mem.Allocator, name: []const u8) -> !std.ArrayListUnmanaged(*const ParamMap) {
        let out: std.ArrayListUnmanaged(*const ParamMap) = .empty;
        let i: usize = 0;
        while (i < _.in_order.items.len) { if (std.mem.eql(u8, _.in_order.items[i].name, name)) try out.append(allocator, &_.in_order.items[i].params); i += 1; }
        return out;
    }
    pub fn toArray() -> []const OfferEntry { return _.in_order.items; }
}

pub fn isTokenChar(ch: u8) -> bool {
    if (std.ascii.isAlphanumeric(ch)) return true;
    return switch (ch) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

pub fn isValidToken(s: []const u8) -> bool {
    if (s.len == 0) return false;
    for (ch of s) { if (!isTokenChar(ch)) return false; }
    return true;
}

pub fn isNumberString(s: []const u8) -> bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[i] == '-') { i += 1; if (i >= s.len) return false; }
    if (s[i] == '0') {
        i += 1;
    } else if (s[i] >= '1' and s[i] <= '9') {
        i += 1;
        while (i < s.len and std.ascii.isDigit(s[i])) i += 1;
    } else {
        return false;
    }
    if (i == s.len) return true;
    if (s[i] != '.') return false;
    i += 1;
    if (i >= s.len) return false;
    while (i < s.len) { if (!std.ascii.isDigit(s[i])) return false; i += 1; }
    return true;
}

fn skipLws(s: []const u8, start: usize) -> usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t')) i += 1;
    while (i + 2 < s.len and s[i] == '\r' and s[i + 1] == '\n' and (s[i + 2] == ' ' or s[i + 2] == '\t')) {
        i += 2;
        while (i < s.len and (s[i] == ' ' or s[i] == '\t')) i += 1;
    }
    return i;
}

fn readToken(s: []const u8, start: usize) -> usize {
    let i = start;
    while (i < s.len and isTokenChar(s[i])) i += 1;
    return i;
}

fn isQdText(ch: u8) -> bool {
    return !(ch <= 0x08 or (ch >= 0x0a and ch <= 0x1f) or ch == 0x7f or ch == '"' or ch == '\\');
}

fn parseScalar(allocator: std.mem.Allocator, raw: []const u8) -> !ParamScalar {
    if (isNumberString(raw)) return ParamScalar.number(std.fmt.parseFloat(f64, raw) catch 0);
    return try ParamScalar.text(allocator, raw);
}

pub struct Parser {
    pub static fn parseHeader(allocator: std.mem.Allocator, header_opt: ([]const u8)?) -> !Offers {
        let offers = Offers.init(allocator);
        errdefer offers.deinit();
        const header = header_opt orelse return offers;
        if (header.len == 0) return offers;
        let pos: usize = 0;
        while (true) {
            const name_end = readToken(header, pos);
            if (name_end == pos) return ExtensionError.InvalidHeader;
            const ext_name = header[pos..name_end];
            pos = name_end;
            let params = ParamMap.init();
            errdefer params.deinit(allocator);
            while (true) {
                const after_lws = skipLws(header, pos);
                if (after_lws >= header.len or header[after_lws] != ';') break;
                pos = skipLws(header, after_lws + 1);
                const key_end = readToken(header, pos);
                if (key_end == pos) return ExtensionError.InvalidHeader;
                const key = header[pos..key_end];
                pos = key_end;
                const eq_pos = skipLws(header, pos);
                if (eq_pos < header.len and header[eq_pos] == '=') {
                    pos = skipLws(header, eq_pos + 1);
                    if (pos >= header.len) return ExtensionError.InvalidHeader;
                    if (header[pos] == '"') {
                        pos += 1;
                        let unescaped: std.ArrayListUnmanaged(u8) = .empty;
                        defer unescaped.deinit(allocator);
                        let closed = false;
                        while (pos < header.len) {
                            const ch = header[pos];
                            if (ch == '"') { pos += 1; closed = true; break; }
                            if (ch == '\\') {
                                if (pos + 1 >= header.len or header[pos + 1] > 0x7f) return ExtensionError.InvalidHeader;
                                try unescaped.append(allocator, header[pos + 1]);
                                pos += 2;
                            } else if (isQdText(ch)) {
                                try unescaped.append(allocator, ch);
                                pos += 1;
                            } else {
                                return ExtensionError.InvalidHeader;
                            }
                        }
                        if (!closed) return ExtensionError.InvalidHeader;
                        try params.addParam(allocator, key, try parseScalar(allocator, unescaped.items));
                    } else {
                        const val_end = readToken(header, pos);
                        if (val_end == pos) return ExtensionError.InvalidHeader;
                        try params.addParam(allocator, key, try parseScalar(allocator, header[pos..val_end]));
                        pos = val_end;
                    }
                } else {
                    try params.addParam(allocator, key, ParamScalar.flag());
                }
            }
            try offers.push(ext_name, params);
            const sep_pos = skipLws(header, pos);
            if (sep_pos == header.len) break;
            if (header[sep_pos] != ',') return ExtensionError.InvalidHeader;
            pos = skipLws(header, sep_pos + 1);
            if (pos >= header.len) return ExtensionError.InvalidHeader;
        }
        return offers;
    }

    pub static fn serializeParams(allocator: std.mem.Allocator, name: []const u8, params: *const ParamMap) -> ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, name);
        for (entry of params.entries.items) {
            for (val of entry.values.items) {
                try out.appendSlice(allocator, "; ");
                switch (val.tag) {
                    .Flag => try out.appendSlice(allocator, entry.key),
                    .Number => {
                        const fmt = try std.fmt.allocPrint(allocator, "{s}={d}", .{ entry.key, val.num_val });
                        defer allocator.free(fmt);
                        try out.appendSlice(allocator, fmt);
                    },
                    .Str => {
                        const s = val.str_val.?;
                        if (!isValidToken(s)) return ExtensionError.InvalidParamValue;
                        try out.appendSlice(allocator, entry.key);
                        try out.append(allocator, '=');
                        try out.appendSlice(allocator, s);
                    },
                }
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}

pub struct WebSocketFrame { pub opcode: u8, pub rsv1: bool, pub rsv2: bool, pub rsv3: bool }
pub struct WebSocketMessage { pub rsv1: bool, pub rsv2: bool, pub rsv3: bool, pub opcode: u8, pub data: []const u8 }
pub type MessageCallback = *const fn (*anyopaque?, ([]const u8)?, (*WebSocketMessage)?) void;
pub type CloseCallback = *const fn (*anyopaque?) void;
pub struct ExtensionOptions {
    pub maxLength: usize? = null,
    pub static fn default() -> ExtensionOptions { return ExtensionOptions{}; }
}

pub type GenerateOfferFn = *const fn (*anyopaque?, std.mem.Allocator) anyerror!std.ArrayListUnmanaged(ParamMap);
pub type ActivateFn = *const fn (*anyopaque?, *const ParamMap) bool;
pub type GenerateResponseFn = *const fn (*anyopaque?, std.mem.Allocator) anyerror!ParamMap;
pub type ProcessMessageFn = *const fn (*anyopaque?, *WebSocketMessage) ([]const u8)?;
pub type SessionCloseFn = *const fn (*anyopaque?) void;
pub type CreateClientSessionFn = *const fn (*anyopaque?, ExtensionOptions) ExtensionSession?;
pub type CreateServerSessionFn = *const fn (*anyopaque?, []const *const ParamMap, ExtensionOptions) ExtensionSession?;

pub struct ExtensionSession {
    pub ctx: *anyopaque?,
    pub generateOfferFn: GenerateOfferFn?,
    pub activateFn: ActivateFn?,
    pub generateResponseFn: GenerateResponseFn?,
    pub processIncomingFn: ProcessMessageFn?,
    pub processOutgoingFn: ProcessMessageFn?,
    pub closeFn: SessionCloseFn?,
    pub fn close() { if (f := _.closeFn) f(_.ctx); }
}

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

pub struct FunctorRecord {
    pub err_msg: ([]const u8)?,
    pub message: (*WebSocketMessage)?,
    pub cb: MessageCallback,
    pub ctx: *anyopaque?,
    pub done: bool = false,
}

pub struct Functor {
    pub const QUEUE_SIZE: usize = 8;
    _session: ExtensionSession,
    _is_incoming: bool,
    _queue: RingBuffer<FunctorRecord>,
    _stopped: bool = false,
    pub pending: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, session: ExtensionSession, is_incoming: bool) -> !Functor {
        return Functor{ ._session = session, ._is_incoming = is_incoming, ._queue = try RingBuffer<FunctorRecord>.init(allocator, QUEUE_SIZE) };
    }
    pub fn deinit(*_) { _._queue.deinit(); }
    pub fn call(*_, err_msg: ([]const u8)?, message: (*WebSocketMessage)?, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_._stopped) return;
        let rec = FunctorRecord{ .err_msg = err_msg, .message = message, .cb = cb, .ctx = ctx, .done = true };
        if (rec.err_msg != null) {
            try _._queue.push(rec); _._stop(); _._flushQueue(); return;
        }
        let proc_err: ([]const u8)? = null;
        if (msg := message) {
            if (_._is_incoming and _._session.processIncomingFn != null) {
                proc_err = _._session.processIncomingFn.?(_._session.ctx, msg);
            } else if (!_._is_incoming and _._session.processOutgoingFn != null) {
                proc_err = _._session.processOutgoingFn.?(_._session.ctx, msg);
            }
        }
        if (proc_err != null) { rec.err_msg = proc_err; rec.message = null; }
        try _._queue.push(rec);
        if (proc_err != null) _._stop();
        _._flushQueue();
    }
    fn _stop(*_) { _.pending = _._queue.length; _._stopped = true; }
    fn _flushQueue(*_) {
        while (_._queue.length > 0) {
            const top = _._queue.peek();
            if (top == null or !top.?.done) break;
            const rec = _._queue.shift().?;
            if (rec.err_msg != null) { _.pending = 0; _._queue.clear(); } else if (_.pending > 0) { _.pending -= 1; }
            rec.cb(rec.ctx, rec.err_msg, rec.message);
        }
    }
}

pub struct Cell {
    allocator: std.mem.Allocator,
    pub ext: ExtensionDef,
    pub session: ExtensionSession?,
    pub incoming_functor: Functor,
    pub outgoing_functor: Functor,
    pub closed: Pledge? = null,

    pub static fn init(allocator: std.mem.Allocator, ext: ExtensionDef, session: ExtensionSession) -> !Cell {
        return Cell{
            .allocator = allocator, .ext = ext, .session = session,
            .incoming_functor = try Functor.init(allocator, session, true),
            .outgoing_functor = try Functor.init(allocator, session, false),
        };
    }
    pub fn deinit(*_) {
        _.incoming_functor.deinit();
        _.outgoing_functor.deinit();
        if (_.closed != null) _.closed.?.deinit();
    }
    pub fn pending(*_, is_incoming: bool) {
        if (is_incoming) { if (!_.incoming_functor._stopped) _.incoming_functor.pending += 1; }
        else { if (!_.outgoing_functor._stopped) _.outgoing_functor.pending += 1; }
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
        if (_.closed == null) _.closed = try Pledge.init(_.allocator);
        _._doClose();
        return &_.closed.?;
    }
    fn _doClose(*_) {
        if (_.closed == null or _.incoming_functor.pending + _.outgoing_functor.pending != 0) return;
        if (_.session != null) { _.session.?.close(); _.session = null; }
        _.closed.?.done();
    }
}

pub struct SessionRecord { pub ext: ExtensionDef, pub session: ExtensionSession }
struct StepCapture { pub err_msg: ([]const u8)? = null, pub msg: (*WebSocketMessage)? = null }

fn captureStepCb(ctx: *anyopaque?, err_msg: ([]const u8)?, msg: (*WebSocketMessage)?) {
    if (ctx == null) return;
    const cap: *StepCapture = unsafe { @ptrCast(@alignCast(ctx.?)) };
    cap.err_msg = err_msg; cap.msg = msg;
}

pub struct Pipeline {
    allocator: std.mem.Allocator,
    pub cells: std.ArrayListUnmanaged(Cell),
    pub stopped_incoming: bool = false,
    pub stopped_outgoing: bool = false,

    pub static fn init(allocator: std.mem.Allocator, sessions: []const SessionRecord) -> !Pipeline {
        let cells: std.ArrayListUnmanaged(Cell) = .empty;
        errdefer { for (*c of cells.items) c.deinit(); cells.deinit(allocator); }
        for (s of sessions) try cells.append(allocator, try Cell.init(allocator, s.ext, s.session));
        return Pipeline{ .allocator = allocator, .cells = cells };
    }
    pub fn deinit(*_) {
        for (*c of _.cells.items) c.deinit();
        _.cells.deinit(_.allocator);
    }
    pub fn processIncomingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_.stopped_incoming) return;
        for (*c of _.cells.items) c.pending(true);
        let cur_err: ([]const u8)? = null;
        let cur_msg: (*WebSocketMessage)? = message;
        let idx: usize = _.cells.items.len;
        while (idx > 0) {
            idx -= 1;
            let cap = StepCapture{};
            try _.cells.items[idx].incoming(cur_err, cur_msg, captureStepCb, &cap);
            if (cap.err_msg != null) _.stopped_incoming = true;
            cur_err = cap.err_msg; cur_msg = cap.msg;
        }
        cb(ctx, cur_err, cur_msg);
    }
    pub fn processOutgoingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_.stopped_outgoing) return;
        for (*c of _.cells.items) c.pending(false);
        let cur_err: ([]const u8)? = null;
        let cur_msg: (*WebSocketMessage)? = message;
        for (*c of _.cells.items) {
            let cap = StepCapture{};
            try c.outgoing(cur_err, cur_msg, captureStepCb, &cap);
            if (cap.err_msg != null) _.stopped_outgoing = true;
            cur_err = cap.err_msg; cur_msg = cap.msg;
        }
        cb(ctx, cur_err, cur_msg);
    }
    pub fn close(*_, cb: CloseCallback?, ctx: *anyopaque?) -> !void {
        _.stopped_incoming = true;
        _.stopped_outgoing = true;
        let pledges: std.ArrayListUnmanaged(*Pledge) = .empty;
        defer pledges.deinit(_.allocator);
        for (*c of _.cells.items) try pledges.append(_.allocator, try c.close());
        if (cb != null) {
            let all_p = try PledgeAll.init(_.allocator, pledges.items.len);
            defer all_p.deinit();
            try pledgeAllAttach(&all_p, pledges.items);
            try all_p.pledge.then(cb.?, ctx);
        }
    }
}

pub fn validateOptionKeys(keys: []const []const u8, valid_keys: []const []const u8) -> !void {
    for (k of keys) {
        let found = false;
        for (vk of valid_keys) { if (std.mem.eql(u8, k, vk)) { found = true; break; } }
        if (!found) return ExtensionError.UnrecognizedOption;
    }
}

pub struct Extensions {
    allocator: std.mem.Allocator,
    _rsv1: ([]const u8)? = null,
    _rsv2: ([]const u8)? = null,
    _rsv3: ([]const u8)? = null,
    pub options: ExtensionOptions,
    _inOrder: std.ArrayListUnmanaged(ExtensionDef) = .empty,
    _sessions: std.ArrayListUnmanaged(SessionRecord) = .empty,
    _pipeline: Pipeline? = null,

    pub static fn init(allocator: std.mem.Allocator, options: ExtensionOptions?) -> Extensions {
        return Extensions{ .allocator = allocator, .options = options ?? ExtensionOptions.default() };
    }
    pub fn deinit(*_) {
        if (_._pipeline != null) { _._pipeline.?.deinit(); _._pipeline = null; }
        _._inOrder.deinit(_.allocator);
        _._sessions.deinit(_.allocator);
    }
    pub fn add(*_, ext: ExtensionDef) -> !void {
        if (ext.name.len == 0) return ExtensionError.InvalidExtensionName;
        if (!std.mem.eql(u8, ext.ext_type, "permessage")) return ExtensionError.InvalidExtensionType;
        for (e of _._inOrder.items) { if (std.mem.eql(u8, e.name, ext.name)) return ExtensionError.DuplicateExtension; }
        try _._inOrder.append(_.allocator, ext);
    }
    pub fn generateOffer(*_) -> !([]u8)? {
        _._sessions.clearRetainingCapacity();
        let parts: std.ArrayListUnmanaged([]u8) = .empty;
        defer { for (p of parts.items) _.allocator.free(p); parts.deinit(_.allocator); }
        for (ext of _._inOrder.items) {
            if (create := ext.createClientSessionFn) {
                if (sess := create(ext.ctx, _.options)) {
                    try _._sessions.append(_.allocator, SessionRecord{ .ext = ext, .session = sess });
                    if (gen := sess.generateOfferFn) {
                        let offer_list = try gen(sess.ctx, _.allocator);
                        defer { for (*o of offer_list.items) o.deinit(_.allocator); offer_list.deinit(_.allocator); }
                        for (o of offer_list.items) try parts.append(_.allocator, try Parser.serializeParams(_.allocator, ext.name, &o));
                    }
                }
            }
        }
        return if (parts.items.len == 0) null else try std.mem.join(_.allocator, ", ", parts.items);
    }
    pub fn activate(*_, header: ([]const u8)?) -> !void {
        let responses = try Parser.parseHeader(_.allocator, header);
        defer responses.deinit();
        let active: std.ArrayListUnmanaged(SessionRecord) = .empty;
        errdefer active.deinit(_.allocator);
        for (entry of responses.in_order.items) {
            const rec = _.findSessionRecord(entry.name) orelse return ExtensionError.UnknownExtension;
            if (_._reserved(rec.ext) != 0) return ExtensionError.RsvBitConflict;
            if (rec.session.activateFn == null or !rec.session.activateFn.?(rec.session.ctx, &entry.params)) return ExtensionError.UnacceptableParameters;
            _._reserve(rec.ext);
            try active.append(_.allocator, rec);
        }
        _._sessions.deinit(_.allocator);
        _._sessions = active;
        if (_._pipeline != null) _._pipeline.?.deinit();
        _._pipeline = try Pipeline.init(_.allocator, _._sessions.items);
    }
    pub fn generateResponse(*_, header: ([]const u8)?) -> !([]u8)? {
        let offers = try Parser.parseHeader(_.allocator, header);
        defer offers.deinit();
        let active: std.ArrayListUnmanaged(SessionRecord) = .empty;
        errdefer active.deinit(_.allocator);
        let parts: std.ArrayListUnmanaged([]u8) = .empty;
        defer { for (p of parts.items) _.allocator.free(p); parts.deinit(_.allocator); }
        for (ext of _._inOrder.items) {
            let matching = try offers.byName(_.allocator, ext.name);
            defer matching.deinit(_.allocator);
            if (matching.items.len > 0 and _._reserved(ext) == 0 and ext.createServerSessionFn != null) {
                if (sess := ext.createServerSessionFn.?(ext.ctx, matching.items, _.options)) {
                    _._reserve(ext);
                    try active.append(_.allocator, SessionRecord{ .ext = ext, .session = sess });
                    if (gen := sess.generateResponseFn) {
                        let resp_params = try gen(sess.ctx, _.allocator);
                        defer resp_params.deinit(_.allocator);
                        try parts.append(_.allocator, try Parser.serializeParams(_.allocator, ext.name, &resp_params));
                    }
                }
            }
        }
        _._sessions.deinit(_.allocator);
        _._sessions = active;
        if (_._pipeline != null) _._pipeline.?.deinit();
        _._pipeline = try Pipeline.init(_.allocator, _._sessions.items);
        return if (parts.items.len == 0) null else try std.mem.join(_.allocator, ", ", parts.items);
    }
    pub fn validFrameRsv(frame: WebSocketFrame) -> bool {
        let r1 = false; let r2 = false; let r3 = false;
        if (frame.opcode == MESSAGE_OPCODES[0] or frame.opcode == MESSAGE_OPCODES[1]) {
            for (s of _._sessions.items) { r1 = r1 or s.ext.rsv1; r2 = r2 or s.ext.rsv2; r3 = r3 or s.ext.rsv3; }
        }
        return (r1 or !frame.rsv1) and (r2 or !frame.rsv2) and (r3 or !frame.rsv3);
    }
    pub fn processIncomingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_._pipeline == null) return ExtensionError.NoPipeline;
        try _._pipeline.?.processIncomingMessage(message, cb, ctx);
    }
    pub fn processOutgoingMessage(*_, message: *WebSocketMessage, cb: MessageCallback, ctx: *anyopaque?) -> !void {
        if (_._pipeline == null) return ExtensionError.NoPipeline;
        try _._pipeline.?.processOutgoingMessage(message, cb, ctx);
    }
    pub fn close(*_, cb: CloseCallback?, ctx: *anyopaque?) -> !void {
        if (_._pipeline == null) { if (cb != null) cb.?(ctx); return; }
        try _._pipeline.?.close(cb, ctx);
    }
    fn findSessionRecord(name: []const u8) -> SessionRecord? {
        for (s of _._sessions.items) { if (std.mem.eql(u8, s.ext.name, name)) return s; }
        return null;
    }
    fn _reserve(*_, ext: ExtensionDef) {
        if (_._rsv1 == null and ext.rsv1) _._rsv1 = ext.name;
        if (_._rsv2 == null and ext.rsv2) _._rsv2 = ext.name;
        if (_._rsv3 == null and ext.rsv3) _._rsv3 = ext.name;
    }
    fn _reserved(ext: ExtensionDef) -> u8 {
        if (_._rsv1 != null and ext.rsv1) return 1;
        if (_._rsv2 != null and ext.rsv2) return 2;
        if (_._rsv3 != null and ext.rsv3) return 3;
        return 0;
    }
}
