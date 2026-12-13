// Type definitions for CP

export fn isNodeBuiltin(name: &[]u8): bool;
export fn isUnenvImplemented(name: &[]u8): bool;
export class Preset {
    alloc: std.mem.Allocator,
    name: []u8,
    alias: std.ArrayList(AliasEntry),
    inject: std.ArrayList(InjectEntry),
    polyfill: std.ArrayList([]u8),
    external: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, name: &[]u8): !Preset;
    fn deinit(_: auto);
    fn setAlias(_: auto, src_key: &[]u8, to: &[]u8): !void;
    fn getAlias(src_key: &[]u8): (&[]u8)?;
    fn setInject(_: auto, global_name: &[]u8, module_path: &[]u8, export_name: (&[]u8)?): !void;
    fn addPolyfill(_: auto, path: &[]u8): !void;
    fn addExternal(_: auto, mod: &[]u8): !void;
    fn isExternal(mod: &[]u8): bool;
    fn mergeFrom(_: auto, other: &Preset): !void;
    fn resolveModule(specifier: &[]u8): &[]u8;
}

export fn presetNode(alloc: std.mem.Allocator): !Preset;
export fn presetNodeless(alloc: std.mem.Allocator): !Preset;
export fn presetCloudflare(alloc: std.mem.Allocator): !Preset;
export fn presetDeno(alloc: std.mem.Allocator): !Preset;
export fn composeEnv(alloc: std.mem.Allocator, presets: &[]&Preset): !Preset;
export class Buffer {
    alloc: std.mem.Allocator,
    data: []u8,
    fn allocZeroed(allocator: std.mem.Allocator, size: usize): !Buffer;
    fn allocFill(allocator: std.mem.Allocator, size: usize, fill_byte: u8): !Buffer;
    fn allocUnsafe(allocator: std.mem.Allocator, size: usize): !Buffer;
    fn fromBytes(allocator: std.mem.Allocator, src: &[]u8): !Buffer;
    fn fromString(allocator: std.mem.Allocator, str: &[]u8, encoding: BufferEncoding): !Buffer;
    fn concat(allocator: std.mem.Allocator, list: &[]&Buffer, total_length: usize?): !Buffer;
    fn compare(a: &Buffer, b: &Buffer): i8;
    fn byteLength(str: &[]u8, encoding: BufferEncoding): usize;
    fn deinit(_: auto);
    fn len(): usize;
    fn equals(other: &Buffer): bool;
    fn toString(allocator: std.mem.Allocator, encoding: BufferEncoding, start: usize, end_opt: usize?): ![]u8;
    fn indexOf(needle: &[]u8, byte_offset: usize): usize?;
    fn lastIndexOf(needle: &[]u8): usize?;
    fn includes(needle: &[]u8, byte_offset: usize): bool;
    fn copyTo(target: &mut Buffer, target_start: usize, source_start: usize, source_end_opt: usize?): usize;
    fn fillByte(_: auto, value: u8, start: usize, end_opt: usize?);
    fn swap16(_: auto): !void;
    fn swap32(_: auto): !void;
    fn swap64(_: auto): !void;
    fn readUInt8(offset: usize): !u8;
    fn readInt8(offset: usize): !i8;
    fn readUInt16LE(offset: usize): !u16;
    fn readUInt16BE(offset: usize): !u16;
    fn readInt16LE(offset: usize): !i16;
    fn readInt16BE(offset: usize): !i16;
    fn readUInt32LE(offset: usize): !u32;
    fn readUInt32BE(offset: usize): !u32;
    fn readInt32LE(offset: usize): !i32;
    fn readInt32BE(offset: usize): !i32;
    fn readBigUInt64LE(offset: usize): !u64;
    fn readBigUInt64BE(offset: usize): !u64;
    fn readFloatLE(offset: usize): !f32;
    fn readFloatBE(offset: usize): !f32;
    fn readDoubleLE(offset: usize): !f64;
    fn readDoubleBE(offset: usize): !f64;
    fn writeUInt8(_: auto, val: u8, offset: usize): !usize;
    fn writeInt8(_: auto, val: i8, offset: usize): !usize;
    fn writeUInt16LE(_: auto, val: u16, offset: usize): !usize;
    fn writeUInt16BE(_: auto, val: u16, offset: usize): !usize;
    fn writeUInt32LE(_: auto, val: u32, offset: usize): !usize;
    fn writeUInt32BE(_: auto, val: u32, offset: usize): !usize;
    fn writeBigUInt64LE(_: auto, val: u64, offset: usize): !usize;
    fn writeBigUInt64BE(_: auto, val: u64, offset: usize): !usize;
    fn writeFloatLE(_: auto, val: f32, offset: usize): !usize;
    fn writeFloatBE(_: auto, val: f32, offset: usize): !usize;
    fn writeDoubleLE(_: auto, val: f64, offset: usize): !usize;
    fn writeDoubleBE(_: auto, val: f64, offset: usize): !usize;
}

export class FileShim {
    alloc: std.mem.Allocator,
    name: []u8,
    mime_type: []u8,
    last_modified: i64,
    bytes: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, mime_type: &[]u8, bytes: &[]u8, last_modified: i64): !FileShim;
    fn deinit(_: auto);
    fn size(): usize;
    fn text(): &[]u8;
}

export class UnenvEventEmitter {
    alloc: std.mem.Allocator,
    max_listeners: usize,
    next_id: u64,
    listeners: std.ArrayList(EventListener),
    max_listeners_warned: bool,
    fn init(alloc: std.mem.Allocator): UnenvEventEmitter;
    fn deinit(_: auto);
    fn setMaxListeners(_: auto, n: usize): &mut UnenvEventEmitter;
    fn getMaxListeners(): usize;
    fn addListener(_: auto, event: &[]u8, tag: u32): !u64;
    fn on(_: auto, event: &[]u8, tag: u32): !u64;
    fn once(_: auto, event: &[]u8, tag: u32): !u64;
    fn prependListener(_: auto, event: &[]u8, tag: u32): !u64;
    fn prependOnceListener(_: auto, event: &[]u8, tag: u32): !u64;
    fn removeListenerById(_: auto, id: u64): bool;
    fn off(_: auto, id: u64): bool;
    fn removeAllListeners(_: auto, event: (&[]u8)?): usize;
    fn emit(_: auto, event: &[]u8, payload: &[]u8): !bool;
    fn listenerCount(event: &[]u8): usize;
    fn eventNames(alloc: std.mem.Allocator): !std.ArrayList([]u8);
    fn totalListeners(): usize;
}

export fn httpStatusText(code: u16): &[]u8;
export class IncomingMessage {
    alloc: std.mem.Allocator,
    httpVersion: &[]u8,
    httpVersionMajor: u8,
    httpVersionMinor: u8,
    method: []u8,
    url: []u8,
    headers: std.ArrayList(HttpHeader),
    body: std.ArrayList(u8),
    complete: bool,
    aborted: bool,
    destroyed: bool,
    fn init(alloc: std.mem.Allocator, method: &[]u8, url: &[]u8): !IncomingMessage;
    fn deinit(_: auto);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn pushBody(_: auto, chunk: &[]u8): !void;
    fn finish(_: auto);
    fn destroy(_: auto);
}

export class ServerResponse {
    alloc: std.mem.Allocator,
    statusCode: u16,
    statusMessage: &[]u8,
    headers: std.ArrayList(HttpHeader),
    body: std.ArrayList(u8),
    headersSent: bool,
    writableEnded: bool,
    writableFinished: bool,
    sendDate: bool,
    fn init(alloc: std.mem.Allocator): ServerResponse;
    fn deinit(_: auto);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn hasHeader(name: &[]u8): bool;
    fn removeHeader(_: auto, name: &[]u8): bool;
    fn writeHead(_: auto, status: u16, reason: (&[]u8)?);
    fn write(_: auto, chunk: &[]u8): !void;
    fn end(_: auto, chunk: (&[]u8)?): !void;
    fn bodyText(): &[]u8;
}

export fn responseToFetchResult(alloc: std.mem.Allocator, res: &ServerResponse): !FetchCallResult;
export fn platform(): &[]u8;
export fn arch(): &[]u8;
export fn machine(): &[]u8;
export fn endianness(): &[]u8;
export fn osType(): &[]u8;
export fn release(): &[]u8;
export fn version(): &[]u8;
export fn hostname(): &[]u8;
export fn homedir(): &[]u8;
export fn tmpdir(): &[]u8;
export fn totalmem(): u64;
export fn freemem(): u64;
export fn uptime(): u64;
export fn availableParallelism(): usize;
export fn loadavg(): [3]f64;
export fn userInfo(): UserInfo;
export fn signalName(sig: i32): &[]u8;
export class Readable {
    alloc: std.mem.Allocator,
    chunks: std.ArrayList([]u8),
    read_idx: usize,
    ended: bool,
    destroyed: bool,
    paused: bool,
    highWaterMark: usize,
    fn init(alloc: std.mem.Allocator): Readable;
    fn deinit(_: auto);
    fn push(_: auto, chunk: (&[]u8)?): !bool;
    fn read(_: auto): (&[]u8)?;
    fn pause(_: auto);
    fn resumeStream(_: auto);
    fn isPaused(): bool;
    fn destroy(_: auto);
    fn bufferedBytes(): usize;
    fn pipeTo(_: auto, dest: &mut Writable): !usize;
}

export class Writable {
    alloc: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    writableEnded: bool,
    writableFinished: bool,
    destroyed: bool,
    corked: usize,
    highWaterMark: usize,
    fn init(alloc: std.mem.Allocator): Writable;
    fn deinit(_: auto);
    fn cork(_: auto);
    fn uncork(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto, chunk: (&[]u8)?): !void;
    fn destroy(_: auto);
    fn writtenBytes(): &[]u8;
}

export class Duplex {
    readable: Readable,
    writable: Writable,
    allowHalfOpen: bool,
    fn init(alloc: std.mem.Allocator): Duplex;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn read(_: auto): (&[]u8)?;
    fn end(_: auto, chunk: (&[]u8)?): !void;
}

export class Transform {
    duplex: Duplex,
    uppercase: bool,
    fn init(alloc: std.mem.Allocator, uppercase: bool): Transform;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !bool;
    fn end(_: auto): !void;
    fn read(_: auto): (&[]u8)?;
}

export fn consumeText(alloc: std.mem.Allocator, stream: &mut Readable): ![]u8;
export class StringDecoder {
    alloc: std.mem.Allocator,
    pending: [4]u8,
    pending_len: usize,
    encoding: &[]u8,
    fn init(alloc: std.mem.Allocator, encoding: &[]u8): StringDecoder;
    fn write(_: auto, input: &[]u8): ![]u8;
    fn end(_: auto, input: (&[]u8)?): ![]u8;
}

export class ProcessShim {
    alloc: std.mem.Allocator,
    env: std.ArrayList(EnvKV),
    argv: std.ArrayList([]u8),
    _cwd: []u8,
    title: []u8,
    pid: i32,
    ppid: i32,
    exitCode: i32,
    platform: &[]u8,
    arch: &[]u8,
    version: &[]u8,
    versions: ProcessVersions,
    _umask: u32,
    start_ns: i128,
    next_tick_queue: std.ArrayList(u32),
    fn init(alloc: std.mem.Allocator): !ProcessShim;
    fn deinit(_: auto);
    fn setEnv(_: auto, key: &[]u8, value: &[]u8): !void;
    fn getEnv(key: &[]u8): (&[]u8)?;
    fn deleteEnv(_: auto, key: &[]u8): bool;
    fn cwd(): &[]u8;
    fn chdir(_: auto, dir: &[]u8): !void;
    fn umask(_: auto, mask: u32?): u32;
    fn nextTick(_: auto, task_tag: u32): !void;
    fn drainNextTicks(_: auto): usize;
    fn hrtimeBigint(now_ns: i128): u64;
    fn memoryUsage(): MemoryUsage;
}

export class AsyncHook {
    id: u64,
    enabled: bool,
    init_calls: u64,
    before_calls: u64,
    after_calls: u64,
    destroy_calls: u64,
    fn create(id: u64): AsyncHook;
    fn enable(_: auto): &mut AsyncHook;
    fn disable(_: auto): &mut AsyncHook;
    fn triggerInit(_: auto);
    fn triggerBefore(_: auto);
    fn triggerAfter(_: auto);
    fn triggerDestroy(_: auto);
}

export class AsyncLocalStorage {
    alloc: std.mem.Allocator,
    stack: std.ArrayList([]u8),
    enabled: bool,
    fn init(alloc: std.mem.Allocator): AsyncLocalStorage;
    fn deinit(_: auto);
    fn enterWith(_: auto, store: &[]u8): !void;
    fn runEnter(_: auto, store: &[]u8): !void;
    fn runExit(_: auto);
    fn getStore(): (&[]u8)?;
    fn disable(_: auto);
}

export class AsyncResource {
    alloc: std.mem.Allocator,
    resource_type: []u8,
    async_id: u64,
    trigger_async_id: u64,
    destroyed: bool,
    fn init(alloc: std.mem.Allocator, resource_type: &[]u8, async_id: u64, trigger_id: u64): !AsyncResource;
    fn deinit(_: auto);
    fn asyncId(): u64;
    fn triggerAsyncId(): u64;
    fn emitDestroy(_: auto): &mut AsyncResource;
}

export fn isIPv4(input: &[]u8): bool;
export fn isIPv6(input: &[]u8): bool;
export fn isIP(input: &[]u8): u8;
export class NetSocket {
    alloc: std.mem.Allocator,
    remoteAddress: ([]u8)?,
    remotePort: u16,
    localAddress: &[]u8,
    localPort: u16,
    connecting: bool,
    destroyed: bool,
    bytesRead: u64,
    bytesWritten: u64,
    timeout_ms: u64,
    keep_alive: bool,
    no_delay: bool,
    fn init(alloc: std.mem.Allocator): NetSocket;
    fn deinit(_: auto);
    fn connect(_: auto, port: u16, host: &[]u8): !void;
    fn setTimeout(_: auto, ms: u64): &mut NetSocket;
    fn setNoDelay(_: auto, enable: bool): &mut NetSocket;
    fn setKeepAlive(_: auto, enable: bool): &mut NetSocket;
    fn destroy(_: auto);
}

export fn pathIsAbsolute(p: &[]u8): bool;
export fn pathNormalize(alloc: std.mem.Allocator, p: &[]u8): ![]u8;
export fn pathJoin(alloc: std.mem.Allocator, parts: &[]&[]u8): ![]u8;
export fn pathDirname(p: &[]u8): &[]u8;
export fn pathBasename(p: &[]u8, ext: (&[]u8)?): &[]u8;
export fn pathExtname(p: &[]u8): &[]u8;
export fn pathParse(p: &[]u8): ParsedPath;
export fn timingSafeEqual(a: &[]u8, b: &[]u8): !bool;
export fn fillRandomBytes(seed: u64, buf: []u8);
export fn randomUUID(alloc: std.mem.Allocator, seed: u64): ![]u8;
export fn hashDigestHex(alloc: std.mem.Allocator, algo: HashAlgorithm, data: &[]u8): ![]u8;
export fn hmacSha256Hex(alloc: std.mem.Allocator, key: &[]u8, data: &[]u8): ![]u8;
export fn bytesToHex(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export class MIMEType {
    alloc: std.mem.Allocator,
    media_type: []u8,
    subtype: []u8,
    params: std.ArrayList(MimeParam),
    fn parse(alloc: std.mem.Allocator, input: &[]u8): !MIMEType;
    fn deinit(_: auto);
    fn setParam(_: auto, key: &[]u8, value: &[]u8): !void;
    fn getParam(key: &[]u8): (&[]u8)?;
    fn essence(alloc: std.mem.Allocator): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn utilFormat(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]&[]u8): ![]u8;
export fn isDate(k: ValueKind): bool;
export fn isRegExp(k: ValueKind): bool;
export fn isUint8Array(k: ValueKind): bool;
export fn isArrayBuffer(k: ValueKind): bool;
export fn isPromise(k: ValueKind): bool;
export fn isMap(k: ValueKind): bool;
export fn isSet(k: ValueKind): bool;
export fn fileURLToPath(alloc: std.mem.Allocator, url: &[]u8): ![]u8;
export fn pathToFileURL(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn isBuiltin(id: &[]u8): bool;
export fn noop();
export fn notImplemented(name: &[]u8): !void;
export class MockProxy {
    name: &[]u8,
    access_count: u64,
    fn init(name: &[]u8): MockProxy;
    fn access(_: auto, prop: &[]u8): &[]u8;
}

export class DebugLogger {
    namespace: &[]u8,
    enabled: bool,
    log_count: u64,
    fn init(namespace: &[]u8, enabled: bool): DebugLogger;
    fn log(_: auto, msg: &[]u8): bool;
}

export fn lookupMimeExtension(ext: &[]u8): (&[]u8)?;
export class ConsolaShim {
    level: u8,
    messages_logged: u64,
    fn init(level: u8): ConsolaShim;
    fn emit(_: auto, lvl: u8, msg: &[]u8): bool;
}

export fn readUIntLE(buf: &[]u8, offset: usize, byte_length: usize): !u64;
export fn readUIntBE(buf: &[]u8, offset: usize, byte_length: usize): !u64;
export fn readIntLE(buf: &[]u8, offset: usize, byte_length: usize): !i64;
export fn readIntBE(buf: &[]u8, offset: usize, byte_length: usize): !i64;
export fn writeUIntLE(buf: []u8, value: u64, offset: usize, byte_length: usize): !usize;
export fn writeUIntBE(buf: []u8, value: u64, offset: usize, byte_length: usize): !usize;
export fn writeIntLE(buf: []u8, value: i64, offset: usize, byte_length: usize): !usize;
export fn writeIntBE(buf: []u8, value: i64, offset: usize, byte_length: usize): !usize;
export fn readIeee754Float(buf: &[]u8, offset: usize, is_le: bool): !f32;
export fn writeIeee754Float(buf: []u8, value: f32, offset: usize, is_le: bool): !void;
export fn readIeee754Double(buf: &[]u8, offset: usize, is_le: bool): !f64;
export fn writeIeee754Double(buf: []u8, value: f64, offset: usize, is_le: bool): !void;
export fn base64ByteLength(b64: &[]u8): usize;
export fn base64ToByteArray(alloc: std.mem.Allocator, b64: &[]u8): ![]u8;
export fn base64FromByteArray(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn transcodeBuffer(alloc: std.mem.Allocator, src: &Buffer, from_enc: BufferEncoding, to_enc: BufferEncoding): !Buffer;
export fn isUtf8Bytes(bytes: &[]u8): bool;
export fn isAsciiBytes(bytes: &[]u8): bool;
export fn bufferSubarray(alloc: std.mem.Allocator, src: &Buffer, start: usize, end_opt: usize?): !Buffer;
export fn bufferWriteString(target: &mut Buffer, str: &[]u8, offset: usize, max_len_opt: usize?): usize;
export class WebReadableStream {
    alloc: std.mem.Allocator,
    queue: std.ArrayList([]u8),
    read_pos: usize,
    state: WebStreamState,
    locked: bool,
    high_water_mark: usize,
    cancel_reason: ([]u8)?,
    fn init(alloc: std.mem.Allocator, high_water_mark: usize): WebReadableStream;
    fn deinit(_: auto);
    fn enqueue(_: auto, chunk: &[]u8): !void;
    fn close(_: auto);
    fn setError(_: auto, reason: &[]u8): !void;
    fn desiredSize(): isize;
    fn lockReader(_: auto): !void;
    fn releaseReaderLock(_: auto);
    fn readNext(_: auto): ReadResult;
    fn cancel(_: auto, reason: &[]u8): !void;
    fn tee(_: auto, alloc: std.mem.Allocator): ![2]WebReadableStream;
    fn pipeTo(_: auto, dest: &mut WebWritableStream): !usize;
}

export class WebWritableStream {
    alloc: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    closed: bool,
    aborted: bool,
    locked: bool,
    high_water_mark: usize,
    fn init(alloc: std.mem.Allocator, high_water_mark: usize): WebWritableStream;
    fn deinit(_: auto);
    fn lockWriter(_: auto): !void;
    fn releaseWriterLock(_: auto);
    fn write(_: auto, chunk: &[]u8): !void;
    fn close(_: auto);
    fn abort(_: auto);
    fn data(): &[]u8;
}

export class WebTransformStream {
    readable: WebReadableStream,
    writable: WebWritableStream,
    strip_bom: bool,
    bom_checked: bool,
    fn init(alloc: std.mem.Allocator, strip_bom: bool): WebTransformStream;
    fn deinit(_: auto);
    fn pushChunk(_: auto, chunk: &[]u8): !void;
    fn finish(_: auto);
}

export class VirtualFs {
    alloc: std.mem.Allocator,
    nodes: std.ArrayList(VirtualNode),
    clock_ms: i64,
    fn init(alloc: std.mem.Allocator): !VirtualFs;
    fn deinit(_: auto);
    fn findIndex(norm_path: &[]u8): usize?;
    fn existsSync(raw_path: &[]u8): !bool;
    fn access(raw_path: &[]u8): !void;
    fn mkdir(_: auto, raw_path: &[]u8, recursive: bool): !void;
    fn writeFile(_: auto, raw_path: &[]u8, data: &[]u8): !void;
    fn appendFile(_: auto, raw_path: &[]u8, data: &[]u8): !void;
    fn readFile(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;
    fn stat(raw_path: &[]u8): !FsStats;
    fn chmod(_: auto, raw_path: &[]u8, mode: u32): !void;
    fn copyFile(_: auto, src_path: &[]u8, dst_path: &[]u8): !void;
    fn rename(_: auto, old_path: &[]u8, new_path: &[]u8): !void;
    fn unlink(_: auto, raw_path: &[]u8): !void;
    fn readdir(alloc: std.mem.Allocator, raw_dir: &[]u8): !std.ArrayList([]u8);
    fn nodeCount(): usize;
}

export class URLSearchParams {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(SearchParam),
    fn init(alloc: std.mem.Allocator): URLSearchParams;
    fn parse(alloc: std.mem.Allocator, query: &[]u8): !URLSearchParams;
    fn deinit(_: auto);
    fn append(_: auto, name: &[]u8, value: &[]u8): !void;
    fn set(_: auto, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
    fn delete(_: auto, name: &[]u8): usize;
    fn size(): usize;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class ParsedUrl {
    alloc: std.mem.Allocator,
    protocol: []u8,
    username: []u8,
    password: []u8,
    hostname: []u8,
    port: []u8,
    pathname: []u8,
    search: []u8,
    hash: []u8,
    searchParams: URLSearchParams,
    fn parse(alloc: std.mem.Allocator, input: &[]u8): !ParsedUrl;
    fn deinit(_: auto);
    fn origin(alloc: std.mem.Allocator): ![]u8;
    fn href(alloc: std.mem.Allocator): ![]u8;
}

export fn appendUrlEncoded(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn urlDecode(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export class FetchHeaders {
    alloc: std.mem.Allocator,
    items: std.ArrayList(HttpHeader),
    fn init(alloc: std.mem.Allocator): FetchHeaders;
    fn deinit(_: auto);
    fn set(_: auto, name: &[]u8, value: &[]u8): !void;
    fn append(_: auto, name: &[]u8, value: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
    fn delete(_: auto, name: &[]u8): bool;
    fn count(): usize;
}

export class AbortSignal {
    aborted: bool,
    reason: &[]u8,
    fn init(): AbortSignal;
    fn throwIfAborted(): !void;
}

export class AbortController {
    signal: AbortSignal,
    fn init(): AbortController;
    fn abort(_: auto, reason: &[]u8);
}

export class FetchRequest {
    alloc: std.mem.Allocator,
    url: []u8,
    method: []u8,
    headers: FetchHeaders,
    body: []u8,
    bodyUsed: bool,
    fn init(alloc: std.mem.Allocator, url: &[]u8, method: &[]u8, body: &[]u8): !FetchRequest;
    fn deinit(_: auto);
    fn text(_: auto): &[]u8;
}

export class FetchResponse {
    alloc: std.mem.Allocator,
    status: u16,
    statusText: &[]u8,
    headers: FetchHeaders,
    body: []u8,
    bodyUsed: bool,
    redirected: bool,
    fn init(alloc: std.mem.Allocator, status: u16, body: &[]u8): !FetchResponse;
    fn jsonResponse(alloc: std.mem.Allocator, status: u16, json_body: &[]u8): !FetchResponse;
    fn redirect(alloc: std.mem.Allocator, location: &[]u8, status: u16): !FetchResponse;
    fn deinit(_: auto);
    fn ok(): bool;
    fn text(_: auto): &[]u8;
}

export class LocalFetchRouter {
    alloc: std.mem.Allocator,
    routes: std.ArrayList(StaticRoute),
    request_count: u64,
    fn init(alloc: std.mem.Allocator): LocalFetchRouter;
    fn deinit(_: auto);
    fn register(_: auto, method: &[]u8, path: &[]u8, status: u16, body: &[]u8, ct: &[]u8): !void;
    fn fetch(_: auto, req: &FetchRequest): !FetchResponse;
}

