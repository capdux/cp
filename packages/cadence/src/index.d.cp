// Type definitions for CP

export enum ErrorKind {
    InvalidInput,
    IoError,
    QueueFull,
    Disconnected,
    EncodingError,
    InvalidAddress
}

export class MetricError {
    kind: ErrorKind,
    desc: &[]u8,
    code: i32,
    fn init(kind: ErrorKind, desc: &[]u8): MetricError;
    fn withCode(kind: ErrorKind, desc: &[]u8, code: i32): MetricError;
    fn invalidInput(desc: &[]u8): MetricError;
    fn ioError(desc: &[]u8): MetricError;
    fn queueFull(desc: &[]u8): MetricError;
    fn disconnected(desc: &[]u8): MetricError;
    fn invalidAddress(desc: &[]u8): MetricError;
    fn isInvalidInput(): bool;
    fn isIoError(): bool;
    fn isQueueFull(): bool;
    fn kindName(): &[]u8;
}

export enum MetricType {
    Counter,
    Timer,
    Gauge,
    Meter,
    Histogram,
    Distribution,
    Set
}

export class MetricRepr {
    buf: []u8,
    allocator: std.mem.Allocator,
    metric_type: MetricType,
    fn fromOwned(alloc: std.mem.Allocator, buf: []u8, metric_type: MetricType): MetricRepr;
    fn fromCopy(alloc: std.mem.Allocator, s: &[]u8, metric_type: MetricType): !MetricRepr;
    fn asMetricStr(): &[]u8;
    fn metricType(): MetricType;
    fn len(): usize;
    fn eqlStr(other: &[]u8): bool;
    fn clone(alloc: std.mem.Allocator): !MetricRepr;
    fn deinit(_: auto);
}

export class Counter {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Counter;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !Counter;
    fn asMetricStr(): &[]u8;
    fn eql(other: Counter): bool;
    fn deinit(_: auto);
}

export class Timer {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Timer;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !Timer;
    fn asMetricStr(): &[]u8;
    fn eql(other: Timer): bool;
    fn deinit(_: auto);
}

export class Gauge {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Gauge;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !Gauge;
    fn asMetricStr(): &[]u8;
    fn eql(other: Gauge): bool;
    fn deinit(_: auto);
}

export class Meter {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Meter;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !Meter;
    fn asMetricStr(): &[]u8;
    fn eql(other: Meter): bool;
    fn deinit(_: auto);
}

export class Histogram {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Histogram;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !Histogram;
    fn asMetricStr(): &[]u8;
    fn eql(other: Histogram): bool;
    fn deinit(_: auto);
}

export class Distribution {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): Distribution;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !Distribution;
    fn asMetricStr(): &[]u8;
    fn eql(other: Distribution): bool;
    fn deinit(_: auto);
}

export class SetMetric {
    repr: MetricRepr,
    fn fromOwned(alloc: std.mem.Allocator, wire: []u8): SetMetric;
    fn fromStr(alloc: std.mem.Allocator, wire: &[]u8): !SetMetric;
    fn asMetricStr(): &[]u8;
    fn eql(other: SetMetric): bool;
    fn deinit(_: auto);
}

export class ParsedMetric {
    name: &[]u8,
    raw_value: &[]u8,
    metric_type: MetricType,
    sampling_rate: (&[]u8)?,
    tags_raw: (&[]u8)?,
    container_id: (&[]u8)?,
    timestamp: u64?,
}

export fn parseMetricLine(line: &[]u8): ParsedMetric?;
export class TagEntry {
    key: (&[]u8)?,
    value: &[]u8,
}

export class MetricFormatter {
    allocator: std.mem.Allocator,
    prefix: &[]u8,
    key: &[]u8,
    val: MetricValue,
    metric_type: MetricType,
    tags: std.ArrayList(TagEntry),
    timestamp: u64?,
    sampling_rate: f64?,
    container_id: (&[]u8)?,
    base_size: usize,
    kv_size: usize,
    fn init(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue, metric_type: MetricType): MetricFormatter;
    fn counter(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn timer(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn gauge(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn meter(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn histogram(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn distribution(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn set(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue): MetricFormatter;
    fn withTag(_: auto, key: &[]u8, value: &[]u8): !void;
    fn withTagValue(_: auto, value: &[]u8): !void;
    fn withTimestamp(_: auto, ts: u64);
    fn withSamplingRate(_: auto, rate: f64);
    fn withContainerId(_: auto, cid: &[]u8);
    fn sizeHint(): usize;
    fn validate(): MetricError?;
    fn format(): ![]u8;
    fn deinit(_: auto);
}

export fn normalizePrefix(alloc: std.mem.Allocator, raw_prefix: &[]u8): ![]u8;
export fn formatSimpleMetric(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, val: MetricValue, metric_type: MetricType): ![]u8;
export class ByteWriter {
    ctx: &mut anyopaque,
    write_fn: &(&mut anyopaque, &[]u8) => usize ! CadenceError,
    flush_fn: &(&mut anyopaque) => void ! CadenceError,
    fn write(data: &[]u8): usize ! CadenceError;
    fn flush(): void ! CadenceError;
}

export class MultiLineWriter {
    allocator: std.mem.Allocator,
    inner: ByteWriter,
    buf: []u8,
    pos: usize,
    total_written: u64,
    flush_count: u64,
    fn init(alloc: std.mem.Allocator, inner: ByteWriter, buf_cap: usize): !MultiLineWriter;
    fn capacity(): usize;
    fn bufferedLen(): usize;
    fn remainingCapacity(): usize;
    fn bufferedBytes(): &[]u8;
    fn totalBytesWritten(): u64;
    fn flushCount(): u64;
    fn write(_: auto, data: &[]u8): usize ! CadenceError;
    fn writeMetricLine(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flushBuffer(_: auto): void ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn deinit(_: auto);
}

export class SyncQueue {
    allocator: std.mem.Allocator,
    mutex: std.Thread.Mutex,
    buf: [][]u8,
    head: usize,
    len: usize,
    max_capacity: usize?,
    closed: bool,
    dropped_count: u64,
    enqueued_count: u64,
    dequeued_count: u64,
    fn init(alloc: std.mem.Allocator, max_capacity: usize?): !SyncQueue;
    fn growLocked(_: auto): !void;
    fn pushCopy(_: auto, payload: &[]u8): void ! CadenceError;
    fn tryPop(_: auto): ([]u8)?;
    fn count(_: auto): usize;
    fn isEmpty(_: auto): bool;
    fn isFull(_: auto): bool;
    fn maxCapacity(): usize?;
    fn droppedCount(_: auto): u64;
    fn enqueuedCount(_: auto): u64;
    fn close(_: auto);
    fn isClosed(_: auto): bool;
    fn deinit(_: auto);
}

export class SocketStatsSnapshot {
    packets_sent: u64,
    bytes_sent: u64,
    packets_dropped: u64,
    bytes_dropped: u64,
    packets_blocked: u64,
    bytes_blocked: u64,
    fn zero(): SocketStatsSnapshot;
    fn totalPacketsAttempted(): u64;
    fn totalBytesAttempted(): u64;
}

export class SocketStats {
    packets_sent: std.atomic.Value(u64),
    bytes_sent: std.atomic.Value(u64),
    packets_dropped: std.atomic.Value(u64),
    bytes_dropped: std.atomic.Value(u64),
    packets_blocked: std.atomic.Value(u64),
    bytes_blocked: std.atomic.Value(u64),
    fn init(): SocketStats;
    fn recordSent(_: auto, byte_count: usize);
    fn recordDropped(_: auto, byte_count: usize);
    fn recordBlocked(_: auto, byte_count: usize);
    fn snapshot(): SocketStatsSnapshot;
    fn reset(_: auto);
}

export class SinkStats {
    socket: SocketStatsSnapshot,
    queue_len: usize,
    queue_dropped: u64,
    flush_count: u64,
    fn zero(): SinkStats;
    fn fromSocket(sock: SocketStatsSnapshot): SinkStats;
}

export class MetricSink {
    ctx: &mut anyopaque,
    emit_fn: &(&mut anyopaque, &[]u8) => usize ! CadenceError,
    flush_fn: &(&mut anyopaque) => void ! CadenceError,
    stats_fn: &(&mut anyopaque) => SinkStats,
    fn emit(metric: &[]u8): usize ! CadenceError;
    fn flush(): void ! CadenceError;
    fn stats(): SinkStats;
}

export class NopMetricSink {
    emitted: u64,
    fn init(): NopMetricSink;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn stats(): SinkStats;
    fn emittedCount(): u64;
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class ErrorMetricSink {
    err_kind: ErrorKind,
    fail_on_emit: bool,
    fail_on_flush: bool,
    attempts: u64,
    fn init(kind: ErrorKind): ErrorMetricSink;
    fn alwaysIoError(): ErrorMetricSink;
    fn toError(): CadenceError;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn stats(): SinkStats;
    fn attemptCount(): u64;
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class MemoryMetricSink {
    allocator: std.mem.Allocator,
    entries: std.ArrayList([]u8),
    sock_stats: SocketStats,
    flushes: u64,
    fn init(alloc: std.mem.Allocator): MemoryMetricSink;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn stats(): SinkStats;
    fn len(): usize;
    fn get(index: usize): (&[]u8)?;
    fn last(): (&[]u8)?;
    fn clear(_: auto);
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class SpyReceiver {
    queue: &mut SyncQueue,
    allocator: std.mem.Allocator,
    fn tryRecv(_: auto): ([]u8)?;
    fn freePayload(payload: []u8);
    fn pendingCount(_: auto): usize;
    fn isEmpty(_: auto): bool;
}

export class SpyMetricSink {
    allocator: std.mem.Allocator,
    queue: &mut SyncQueue,
    sock_stats: SocketStats,
    flushes: u64,
    fn init(alloc: std.mem.Allocator, capacity: usize?): !SpyMetricSink;
    fn receiver(_: auto): SpyReceiver;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn stats(_: auto): SinkStats;
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class BufferedSpyMetricSink {
    allocator: std.mem.Allocator,
    queue: &mut SyncQueue,
    sock_stats: &mut SocketStats,
    adapter: &mut SpyQueueWriter,
    writer: MultiLineWriter,
    fn init(alloc: std.mem.Allocator, queue_capacity: usize?, buffer_size: usize): !BufferedSpyMetricSink;
    fn receiver(_: auto): SpyReceiver;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn bufferedLen(): usize;
    fn stats(_: auto): SinkStats;
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class QueuingMetricSinkBuilder {
    wrapped: MetricSink,
    capacity: usize?,
    error_handler: SinkErrorHandler?,
    error_ctx: (&mut anyopaque)?,
    auto_flush_on_drain: bool,
    fn init(wrapped: MetricSink): QueuingMetricSinkBuilder;
    fn withCapacity(_: auto, cap: usize): &mut QueuingMetricSinkBuilder;
    fn withErrorHandler(_: auto, handler: SinkErrorHandler, ctx: (&mut anyopaque)?): &mut QueuingMetricSinkBuilder;
    fn withAutoFlush(_: auto, enabled: bool): &mut QueuingMetricSinkBuilder;
    fn build(alloc: std.mem.Allocator): !QueuingMetricSink;
}

export class QueuingMetricSink {
    allocator: std.mem.Allocator,
    wrapped: MetricSink,
    queue: SyncQueue,
    error_handler: SinkErrorHandler?,
    error_ctx: (&mut anyopaque)?,
    auto_flush_on_drain: bool,
    forwarded_count: u64,
    error_count: u64,
    fn fromSink(alloc: std.mem.Allocator, wrapped: MetricSink): !QueuingMetricSink;
    fn withCapacity(alloc: std.mem.Allocator, wrapped: MetricSink, capacity: usize): !QueuingMetricSink;
    fn builder(wrapped: MetricSink): QueuingMetricSinkBuilder;
    fn initFull(alloc: std.mem.Allocator, wrapped: MetricSink, capacity: usize?, error_handler: SinkErrorHandler?, error_ctx: (&mut anyopaque)?, auto_flush_on_drain: bool): !QueuingMetricSink;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn drainOne(_: auto): bool;
    fn drainBatch(_: auto, max_items: usize): usize;
    fn drainAll(_: auto): usize;
    fn flush(_: auto): void ! CadenceError;
    fn stats(_: auto): SinkStats;
    fn queuedCount(_: auto): usize;
    fn forwardedCount(): u64;
    fn errorCount(): u64;
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class SocketAddress {
    ip: IpAddr,
    port: u16,
    fn init(ip: IpAddr, port: u16): SocketAddress;
    fn localhost(port: u16): SocketAddress;
    fn defaultStatsd(): SocketAddress;
    fn eql(other: SocketAddress): bool;
    fn parse(addr_str: &[]u8): SocketAddress ! CadenceError;
    fn formatBuf(buf: []u8): &[]u8 ! CadenceError;
}

export fn resolveHostPort(host: &[]u8, port: u16): SocketAddress ! CadenceError;
export class UdpMetricSinkBuilder {
    target: SocketAddress,
    non_blocking: bool,
    transport_fn: DatagramTransportFn?,
    transport_ctx: (&mut anyopaque)?,
    fn init(target: SocketAddress): UdpMetricSinkBuilder;
    fn fromHostPort(host: &[]u8, port: u16): UdpMetricSinkBuilder ! CadenceError;
    fn withNonBlocking(_: auto, enabled: bool): &mut UdpMetricSinkBuilder;
    fn withTransport(_: auto, cb: DatagramTransportFn, ctx: (&mut anyopaque)?): &mut UdpMetricSinkBuilder;
    fn build(): UdpMetricSink;
}

export class UdpMetricSink {
    target: SocketAddress,
    non_blocking: bool,
    transport_fn: DatagramTransportFn?,
    transport_ctx: (&mut anyopaque)?,
    sock_stats: SocketStats,
    flushes: u64,
    open: bool,
    fn fromAddr(target: SocketAddress): UdpMetricSink;
    fn fromHostPort(host: &[]u8, port: u16): UdpMetricSink ! CadenceError;
    fn localhostDefault(): UdpMetricSink;
    fn builder(target: SocketAddress): UdpMetricSinkBuilder;
    fn targetAddr(): SocketAddress;
    fn isNonBlocking(): bool;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn stats(): SinkStats;
    fn close(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class BufferedUdpMetricSinkBuilder {
    target: SocketAddress,
    capacity: usize,
    non_blocking: bool,
    transport_fn: DatagramTransportFn?,
    transport_ctx: (&mut anyopaque)?,
    fn init(target: SocketAddress): BufferedUdpMetricSinkBuilder;
    fn withCapacity(_: auto, cap: usize): &mut BufferedUdpMetricSinkBuilder;
    fn withNonBlocking(_: auto, enabled: bool): &mut BufferedUdpMetricSinkBuilder;
    fn withTransport(_: auto, cb: DatagramTransportFn, ctx: (&mut anyopaque)?): &mut BufferedUdpMetricSinkBuilder;
    fn build(alloc: std.mem.Allocator): !BufferedUdpMetricSink;
}

export class BufferedUdpMetricSink {
    allocator: std.mem.Allocator,
    udp: &mut UdpMetricSink,
    adapter: &mut UdpWriterAdapter,
    writer: MultiLineWriter,
    fn fromAddr(alloc: std.mem.Allocator, target: SocketAddress): !BufferedUdpMetricSink;
    fn withCapacity(alloc: std.mem.Allocator, target: SocketAddress, buf_cap: usize): !BufferedUdpMetricSink;
    fn builder(target: SocketAddress): BufferedUdpMetricSinkBuilder;
    fn initFull(alloc: std.mem.Allocator, target: SocketAddress, buf_cap: usize, non_blocking: bool, transport_fn: DatagramTransportFn?, transport_ctx: (&mut anyopaque)?): !BufferedUdpMetricSink;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn bufferedLen(): usize;
    fn capacity(): usize;
    fn stats(): SinkStats;
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class UnixMetricSink {
    allocator: std.mem.Allocator,
    path: []u8,
    transport_fn: UnixTransportFn?,
    transport_ctx: (&mut anyopaque)?,
    sock_stats: SocketStats,
    flushes: u64,
    open: bool,
    fn init(alloc: std.mem.Allocator, socket_path: &[]u8): !UnixMetricSink;
    fn withTransport(alloc: std.mem.Allocator, socket_path: &[]u8, cb: UnixTransportFn, ctx: (&mut anyopaque)?): !UnixMetricSink;
    fn socketPath(): &[]u8;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn stats(): SinkStats;
    fn close(_: auto);
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class BufferedUnixMetricSink {
    allocator: std.mem.Allocator,
    unix: &mut UnixMetricSink,
    adapter: &mut UnixWriterAdapter,
    writer: MultiLineWriter,
    fn init(alloc: std.mem.Allocator, socket_path: &[]u8): !BufferedUnixMetricSink;
    fn withCapacity(alloc: std.mem.Allocator, socket_path: &[]u8, capacity: usize, transport_fn: UnixTransportFn?, transport_ctx: (&mut anyopaque)?): !BufferedUnixMetricSink;
    fn emit(_: auto, metric: &[]u8): usize ! CadenceError;
    fn flush(_: auto): void ! CadenceError;
    fn bufferedLen(): usize;
    fn stats(): SinkStats;
    fn deinit(_: auto);
    fn vtableEmit(ctx: &mut anyopaque, metric: &[]u8): usize ! CadenceError;
    fn vtableFlush(ctx: &mut anyopaque): void ! CadenceError;
    fn vtableStats(ctx: &mut anyopaque): SinkStats;
    fn asSink(_: auto): MetricSink;
}

export class OwnedTag {
    key: ([]u8)?,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MetricBuilder {
    client: &mut StatsdClient,
    formatter: MetricFormatter,
    deferred_err: CadenceError?,
    fn init(client: &mut StatsdClient, key: &[]u8, val: MetricValue, metric_type: MetricType): MetricBuilder;
    fn withTag(_: auto, key: &[]u8, value: &[]u8): &mut MetricBuilder;
    fn withTagValue(_: auto, value: &[]u8): &mut MetricBuilder;
    fn withSamplingRate(_: auto, rate: f64): &mut MetricBuilder;
    fn withContainerId(_: auto, cid: &[]u8): &mut MetricBuilder;
    fn withTimestamp(_: auto, ts: u64): &mut MetricBuilder;
    fn trySendRaw(_: auto): []u8 ! CadenceError;
    fn trySend(_: auto): void ! CadenceError;
    fn send(_: auto);
    fn deinit(_: auto);
}

export class StatsdClientBuilder {
    allocator: std.mem.Allocator,
    raw_prefix: &[]u8,
    sink: MetricSink,
    default_tags: std.ArrayList(OwnedTag),
    default_container_id: ([]u8)?,
    error_handler: ClientErrorHandler?,
    error_ctx: (&mut anyopaque)?,
    fn init(alloc: std.mem.Allocator, prefix: &[]u8, sink: MetricSink): StatsdClientBuilder;
    fn withTag(_: auto, key: &[]u8, value: &[]u8): !&mut StatsdClientBuilder;
    fn withTagValue(_: auto, value: &[]u8): !&mut StatsdClientBuilder;
    fn withContainerId(_: auto, cid: &[]u8): !&mut StatsdClientBuilder;
    fn withErrorHandler(_: auto, handler: ClientErrorHandler, ctx: (&mut anyopaque)?): &mut StatsdClientBuilder;
    fn build(_: auto): !StatsdClient;
    fn deinit(_: auto);
}

export class StatsdClient {
    allocator: std.mem.Allocator,
    prefix: []u8,
    sink: MetricSink,
    default_tags: std.ArrayList(OwnedTag),
    default_container_id: ([]u8)?,
    error_handler: ClientErrorHandler?,
    error_ctx: (&mut anyopaque)?,
    fn fromSink(alloc: std.mem.Allocator, prefix: &[]u8, sink: MetricSink): !StatsdClient;
    fn builder(alloc: std.mem.Allocator, prefix: &[]u8, sink: MetricSink): StatsdClientBuilder;
    fn prefixStr(): &[]u8;
    fn handleError(err: CadenceError);
    fn flush(): void ! CadenceError;
    fn stats(): SinkStats;
    fn countWithTags(_: auto, key: &[]u8, value: i64): MetricBuilder;
    fn count(_: auto, key: &[]u8, value: i64): Counter ! CadenceError;
    fn incr(_: auto, key: &[]u8): Counter ! CadenceError;
    fn incrWithTags(_: auto, key: &[]u8): MetricBuilder;
    fn decr(_: auto, key: &[]u8): Counter ! CadenceError;
    fn decrWithTags(_: auto, key: &[]u8): MetricBuilder;
    fn timeWithTags(_: auto, key: &[]u8, value_ms: u64): MetricBuilder;
    fn time(_: auto, key: &[]u8, value_ms: u64): Timer ! CadenceError;
    fn timeF64WithTags(_: auto, key: &[]u8, value_ms: f64): MetricBuilder;
    fn timeF64(_: auto, key: &[]u8, value_ms: f64): Timer ! CadenceError;
    fn timeDurationNs(_: auto, key: &[]u8, duration_ns: u64): Timer ! CadenceError;
    fn gaugeWithTags(_: auto, key: &[]u8, value: u64): MetricBuilder;
    fn gauge(_: auto, key: &[]u8, value: u64): Gauge ! CadenceError;
    fn gaugeF64WithTags(_: auto, key: &[]u8, value: f64): MetricBuilder;
    fn gaugeF64(_: auto, key: &[]u8, value: f64): Gauge ! CadenceError;
    fn meterWithTags(_: auto, key: &[]u8, value: u64): MetricBuilder;
    fn meter(_: auto, key: &[]u8, value: u64): Meter ! CadenceError;
    fn mark(_: auto, key: &[]u8): Meter ! CadenceError;
    fn markWithTags(_: auto, key: &[]u8): MetricBuilder;
    fn histogramWithTags(_: auto, key: &[]u8, value: u64): MetricBuilder;
    fn histogram(_: auto, key: &[]u8, value: u64): Histogram ! CadenceError;
    fn histogramF64WithTags(_: auto, key: &[]u8, value: f64): MetricBuilder;
    fn histogramF64(_: auto, key: &[]u8, value: f64): Histogram ! CadenceError;
    fn histogramPackedWithTags(_: auto, key: &[]u8, values: &[]u64): MetricBuilder;
    fn histogramPacked(_: auto, key: &[]u8, values: &[]u64): Histogram ! CadenceError;
    fn distributionWithTags(_: auto, key: &[]u8, value: u64): MetricBuilder;
    fn distribution(_: auto, key: &[]u8, value: u64): Distribution ! CadenceError;
    fn distributionF64WithTags(_: auto, key: &[]u8, value: f64): MetricBuilder;
    fn distributionF64(_: auto, key: &[]u8, value: f64): Distribution ! CadenceError;
    fn distributionPackedWithTags(_: auto, key: &[]u8, values: &[]u64): MetricBuilder;
    fn distributionPacked(_: auto, key: &[]u8, values: &[]u64): Distribution ! CadenceError;
    fn setWithTags(_: auto, key: &[]u8, value: i64): MetricBuilder;
    fn set(_: auto, key: &[]u8, value: i64): SetMetric ! CadenceError;
    fn deinit(_: auto);
}

export class Duration {
    secs: u64,
    nanos: u32,
    fn fromSecs(s: u64): Duration;
    fn fromMillis(ms: u64): Duration;
    fn fromMicros(us: u64): Duration;
    fn fromNanos(ns: u64): Duration;
    fn asMillis(): u64;
    fn asMillisF64(): f64;
    fn asNanos(): u64;
    fn asSecsF64(): f64;
}

export fn sanitizeWireToken(alloc: std.mem.Allocator, raw: &[]u8, replacement: u8): ![]u8;
export fn isValidMetricKey(key: &[]u8): bool;
export fn formatPackedDurations(alloc: std.mem.Allocator, prefix: &[]u8, key: &[]u8, durations: &[]Duration, metric_type: MetricType): ![]u8;
export fn joinMetricDatagram(alloc: std.mem.Allocator, lines: &[]&[]u8): ![]u8;
export fn replayDatagram(datagram: &[]u8, sink: MetricSink): usize ! CadenceError;
export class MetricBatch {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    line_count: usize,
    fn init(alloc: std.mem.Allocator): MetricBatch;
    fn pushLine(_: auto, line: &[]u8): !void;
    fn pushMetric(_: auto, prefix: &[]u8, key: &[]u8, val: MetricValue, metric_type: MetricType): !void;
    fn asDatagram(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn flushAsDatagram(_: auto, sink: MetricSink): usize ! CadenceError;
    fn clear(_: auto);
    fn deinit(_: auto);
}

export enum AlertType {
    Error,
    Warning,
    Info,
    Success
}

export enum EventPriority {
    Normal,
    Low
}

export enum ServiceCheckStatus {
    Ok,
    Warning,
    Critical,
    Unknown
}

export class EventFormatter {
    allocator: std.mem.Allocator,
    title: &[]u8,
    text: &[]u8,
    timestamp: u64?,
    hostname: (&[]u8)?,
    aggregation_key: (&[]u8)?,
    priority: EventPriority?,
    source_type: (&[]u8)?,
    alert_type: AlertType?,
    tags: std.ArrayList(TagEntry),
    fn init(alloc: std.mem.Allocator, title: &[]u8, text: &[]u8): EventFormatter;
    fn withTimestamp(_: auto, ts: u64): &mut EventFormatter;
    fn withHostname(_: auto, host: &[]u8): &mut EventFormatter;
    fn withAggregationKey(_: auto, agg_key: &[]u8): &mut EventFormatter;
    fn withPriority(_: auto, prio: EventPriority): &mut EventFormatter;
    fn withSourceType(_: auto, src: &[]u8): &mut EventFormatter;
    fn withAlertType(_: auto, alert: AlertType): &mut EventFormatter;
    fn withTag(_: auto, key: &[]u8, value: &[]u8): !&mut EventFormatter;
    fn withTagValue(_: auto, value: &[]u8): !&mut EventFormatter;
    fn format(): ![]u8;
    fn emitTo(sink: MetricSink): usize ! CadenceError;
    fn deinit(_: auto);
}

export class ServiceCheckFormatter {
    allocator: std.mem.Allocator,
    name: &[]u8,
    status: ServiceCheckStatus,
    timestamp: u64?,
    hostname: (&[]u8)?,
    note: (&[]u8)?,
    tags: std.ArrayList(TagEntry),
    fn init(alloc: std.mem.Allocator, name: &[]u8, status: ServiceCheckStatus): ServiceCheckFormatter;
    fn withTimestamp(_: auto, ts: u64): &mut ServiceCheckFormatter;
    fn withHostname(_: auto, host: &[]u8): &mut ServiceCheckFormatter;
    fn withMessage(_: auto, msg: &[]u8): &mut ServiceCheckFormatter;
    fn withTag(_: auto, key: &[]u8, value: &[]u8): !&mut ServiceCheckFormatter;
    fn format(): ![]u8;
    fn emitTo(sink: MetricSink): usize ! CadenceError;
    fn deinit(_: auto);
}

export class TimingSummary {
    count: u64,
    sum: f64,
    min: f64,
    max: f64,
    fn init(first: f64): TimingSummary;
    fn observe(_: auto, val: f64);
    fn mean(): f64;
}

export class MetricAggregator {
    allocator: std.mem.Allocator,
    prefix: []u8,
    counters: std.ArrayList(CounterSlot),
    gauges: std.ArrayList(GaugeSlot),
    timings: std.ArrayList(TimingSlot),
    sets: std.ArrayList(SetSlot),
    flushes: u64,
    fn init(alloc: std.mem.Allocator, prefix: &[]u8): !MetricAggregator;
    fn count(_: auto, key: &[]u8, delta: i64): !void;
    fn incr(_: auto, key: &[]u8): !void;
    fn gauge(_: auto, key: &[]u8, value: f64): !void;
    fn timing(_: auto, key: &[]u8, ms: f64): !void;
    fn set(_: auto, key: &[]u8, member: i64): !void;
    fn getCounter(key: &[]u8): i64?;
    fn getGauge(key: &[]u8): f64?;
    fn getTiming(key: &[]u8): TimingSummary?;
    fn getSetCardinality(key: &[]u8): usize?;
    fn flushTo(_: auto, sink: MetricSink): usize ! CadenceError;
    fn flushCount(): u64;
    fn clear(_: auto);
    fn deinit(_: auto);
}

