// Type definitions for CP

export class RingBuffer {
    allocator: std.mem.Allocator,
    _bufferSize: usize,
    _buffer: []T?,
    _ringOffset: usize,
    _ringSize: usize,
    _head: usize,
    _tail: usize,
    length: usize,
    fn init(allocator: std.mem.Allocator, buffer_size: usize): !RingBuffer<T>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn push(_: auto, value: T): !void;
    fn peek(): T?;
    fn shift(_: auto): T?;
}

export class PledgeEntry {
    cb: PledgeCallback,
    ctx: (&mut anyopaque)?,
}

export class Pledge {
    _complete: bool,
    _callbacks: RingBuffer<PledgeEntry>,
    fn init(allocator: std.mem.Allocator): !Pledge;
    fn deinit(_: auto);
    fn isComplete(): bool;
    fn then(_: auto, cb: PledgeCallback, ctx: (&mut anyopaque)?): !void;
    fn done(_: auto);
}

export class PledgeAll {
    pending: usize,
    pledge: Pledge,
    fn init(allocator: std.mem.Allocator, count: usize): !PledgeAll;
    fn deinit(_: auto);
    fn notifyOne(_: auto);
}

export fn pledgeAllTick(ctx: (&mut anyopaque)?);
export fn pledgeAllAttach(pa: &mut PledgeAll, list: []&mut Pledge): !void;
export enum ParamScalarTag {
    Flag,
    Number,
    Str
}

export class ParamScalar {
    tag: ParamScalarTag,
    flag_val: bool,
    num_val: f64,
    str_val: ([]u8)?,
    fn flag(): ParamScalar;
    fn number(n: f64): ParamScalar;
    fn text(allocator: std.mem.Allocator, s: &[]u8): !ParamScalar;
    fn clone(allocator: std.mem.Allocator): !ParamScalar;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParamEntry {
    key: []u8,
    values: std.ArrayListUnmanaged(ParamScalar),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isMulti(): bool;
}

export class ParamMap {
    entries: std.ArrayListUnmanaged(ParamEntry),
    fn init(): ParamMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn find(key: &[]u8): ParamEntry?;
    fn addParam(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: ParamScalar): !void;
}

export class OfferEntry {
    name: []u8,
    params: ParamMap,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Offers {
    allocator: std.mem.Allocator,
    in_order: std.ArrayListUnmanaged(OfferEntry),
    fn init(allocator: std.mem.Allocator): Offers;
    fn deinit(_: auto);
    fn push(_: auto, name: &[]u8, params: ParamMap): !void;
    fn eachOffer(cb: EachOfferCallback, ctx: (&mut anyopaque)?);
    fn byName(allocator: std.mem.Allocator, name: &[]u8): !std.ArrayListUnmanaged(*const ParamMap);
    fn toArray(): &[]OfferEntry;
}

export fn isTokenChar(ch: u8): bool;
export fn isValidToken(s: &[]u8): bool;
export fn isNumberString(s: &[]u8): bool;
export fn skipLws(s: &[]u8, start: usize): usize;
export fn readToken(s: &[]u8, start: usize): usize;
export fn isQdText(ch: u8): bool;
export class Parser {
    fn parseHeader(allocator: std.mem.Allocator, header_opt: (&[]u8)?): !Offers;
    fn serializeParams(allocator: std.mem.Allocator, name: &[]u8, params: &ParamMap): ![]u8;
}

export class WebSocketFrame {
    opcode: u8,
    rsv1: bool,
    rsv2: bool,
    rsv3: bool,
}

export class WebSocketMessage {
    rsv1: bool,
    rsv2: bool,
    rsv3: bool,
    opcode: u8,
    data: &[]u8,
}

export class ExtensionOptions {
    maxLength: usize?,
    fn default(): ExtensionOptions;
}

export class ExtensionSession {
    ctx: (&mut anyopaque)?,
    generateOfferFn: GenerateOfferFn?,
    activateFn: ActivateFn?,
    generateResponseFn: GenerateResponseFn?,
    processIncomingFn: ProcessMessageFn?,
    processOutgoingFn: ProcessMessageFn?,
    closeFn: SessionCloseFn?,
    fn close();
}

export class ExtensionDef {
    name: &[]u8,
    ext_type: &[]u8,
    rsv1: bool,
    rsv2: bool,
    rsv3: bool,
    ctx: (&mut anyopaque)?,
    createClientSessionFn: CreateClientSessionFn?,
    createServerSessionFn: CreateServerSessionFn?,
}

export class FunctorRecord {
    err_msg: (&[]u8)?,
    message: (&mut WebSocketMessage)?,
    cb: MessageCallback,
    ctx: (&mut anyopaque)?,
    done: bool,
}

export class Functor {
    _session: ExtensionSession,
    _is_incoming: bool,
    _queue: RingBuffer<FunctorRecord>,
    _stopped: bool,
    pending: usize,
    fn init(allocator: std.mem.Allocator, session: ExtensionSession, is_incoming: bool): !Functor;
    fn deinit(_: auto);
    fn call(_: auto, err_msg: (&[]u8)?, message: (&mut WebSocketMessage)?, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn _stop(_: auto);
    fn _flushQueue(_: auto);
}

export class Cell {
    allocator: std.mem.Allocator,
    ext: ExtensionDef,
    session: ExtensionSession?,
    incoming_functor: Functor,
    outgoing_functor: Functor,
    closed: Pledge?,
    fn init(allocator: std.mem.Allocator, ext: ExtensionDef, session: ExtensionSession): !Cell;
    fn deinit(_: auto);
    fn pending(_: auto, is_incoming: bool);
    fn incoming(_: auto, err_msg: (&[]u8)?, message: (&mut WebSocketMessage)?, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn outgoing(_: auto, err_msg: (&[]u8)?, message: (&mut WebSocketMessage)?, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn close(_: auto): !&mut Pledge;
    fn _doClose(_: auto);
}

export class SessionRecord {
    ext: ExtensionDef,
    session: ExtensionSession,
}

export class StepCapture {
    err_msg: (&[]u8)?,
    msg: (&mut WebSocketMessage)?,
}

export fn captureStepCb(ctx: (&mut anyopaque)?, err_msg: (&[]u8)?, msg: (&mut WebSocketMessage)?);
export class Pipeline {
    allocator: std.mem.Allocator,
    cells: std.ArrayListUnmanaged(Cell),
    stopped_incoming: bool,
    stopped_outgoing: bool,
    fn init(allocator: std.mem.Allocator, sessions: &[]SessionRecord): !Pipeline;
    fn deinit(_: auto);
    fn processIncomingMessage(_: auto, message: &mut WebSocketMessage, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn processOutgoingMessage(_: auto, message: &mut WebSocketMessage, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn close(_: auto, cb: CloseCallback?, ctx: (&mut anyopaque)?): !void;
}

export fn validateOptionKeys(keys: &[]&[]u8, valid_keys: &[]&[]u8): !void;
export class Extensions {
    allocator: std.mem.Allocator,
    _rsv1: (&[]u8)?,
    _rsv2: (&[]u8)?,
    _rsv3: (&[]u8)?,
    options: ExtensionOptions,
    _inOrder: std.ArrayListUnmanaged(ExtensionDef),
    _sessions: std.ArrayListUnmanaged(SessionRecord),
    _pipeline: Pipeline?,
    fn init(allocator: std.mem.Allocator, options: ExtensionOptions?): Extensions;
    fn deinit(_: auto);
    fn add(_: auto, ext: ExtensionDef): !void;
    fn generateOffer(_: auto): !([]u8)?;
    fn activate(_: auto, header: (&[]u8)?): !void;
    fn generateResponse(_: auto, header: (&[]u8)?): !([]u8)?;
    fn validFrameRsv(frame: WebSocketFrame): bool;
    fn processIncomingMessage(_: auto, message: &mut WebSocketMessage, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn processOutgoingMessage(_: auto, message: &mut WebSocketMessage, cb: MessageCallback, ctx: (&mut anyopaque)?): !void;
    fn close(_: auto, cb: CloseCallback?, ctx: (&mut anyopaque)?): !void;
    fn findSessionRecord(name: &[]u8): SessionRecord?;
    fn _reserve(_: auto, ext: ExtensionDef);
    fn _reserved(ext: ExtensionDef): u8;
}

