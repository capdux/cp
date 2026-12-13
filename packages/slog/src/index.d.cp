// Type definitions for CP

export enum Level {
    critical,
    err,
    warning,
    info,
    debug,
    trace
}

export enum FilterLevel {
    off,
    critical,
    err,
    warning,
    info,
    debug,
    trace
}

export fn staticMaxLevel(): FilterLevel;
export enum FlushErrorKind {
    unsupported,
    io_error,
    custom
}

export class FlushError {
    kind: FlushErrorKind,
    detail: &[]u8,
    fn unsupported(): FlushError;
    fn ioError(msg: &[]u8): FlushError;
    fn custom(msg: &[]u8): FlushError;
    fn isUnsupported(): bool;
    fn message(): &[]u8;
}

export class DuplicateDrainFlushError {
    first_err: FlushError?,
    second_err: FlushError?,
    fn init(e1: FlushError?, e2: FlushError?): DuplicateDrainFlushError;
    fn hasError(): bool;
    fn bothFailed(): bool;
}

export enum MutexDrainErrorKind {
    mutex_poisoned,
    inner_error
}

export class MutexDrainError {
    kind: MutexDrainErrorKind,
    detail: &[]u8,
    fn poisoned(): MutexDrainError;
    fn inner(msg: &[]u8): MutexDrainError;
    fn isPoisoned(): bool;
}

export class Key {
    data: &[]u8,
    owned: ([]u8)?,
    fn fromStatic(s: &[]u8): Key;
    fn fromOwned(buf: []u8): Key;
    fn cloneOwned(alloc: std.mem.Allocator, s: &[]u8): !Key;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isOwned(): bool;
    fn eql(other: Key): bool;
    fn eqlStr(s: &[]u8): bool;
    fn cmp(other: Key): i8;
    fn hash(): u64;
    fn clone(alloc: std.mem.Allocator): !Key;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum BytesKind {
    plain,
    hex,
    base64
}

export enum LogValueTag {
    none_val,
    unit_val,
    bool_val,
    char_val,
    i8_val,
    u8_val,
    i16_val,
    u16_val,
    i32_val,
    u32_val,
    i64_val,
    u64_val,
    i128_val,
    u128_val,
    isize_val,
    usize_val,
    f32_val,
    f64_val,
    str_val,
    bytes_val,
    err_val
}

export class LogValue {
    tag: LogValueTag,
    b_val: bool,
    c_val: u21,
    i_val: i128,
    u_val: u128,
    f_val: f64,
    s_val: &[]u8,
    bytes_kind: BytesKind,
    fn base(t: LogValueTag): LogValue;
    fn none(): LogValue;
    fn unit(): LogValue;
    fn fromBool(v: bool): LogValue;
    fn fromChar(v: u21): LogValue;
    fn fromI8(v: i8): LogValue;
    fn fromU8(v: u8): LogValue;
    fn fromI16(v: i16): LogValue;
    fn fromU16(v: u16): LogValue;
    fn fromI32(v: i32): LogValue;
    fn fromU32(v: u32): LogValue;
    fn fromI64(v: i64): LogValue;
    fn fromU64(v: u64): LogValue;
    fn fromI128(v: i128): LogValue;
    fn fromU128(v: u128): LogValue;
    fn fromIsize(v: isize): LogValue;
    fn fromUsize(v: usize): LogValue;
    fn fromF32(v: f32): LogValue;
    fn fromF64(v: f64): LogValue;
    fn fromStr(v: &[]u8): LogValue;
    fn fromBytes(v: &[]u8, kind: BytesKind): LogValue;
    fn fromError(msg: &[]u8): LogValue;
    fn isNone(): bool;
    fn isUnit(): bool;
    fn eql(other: LogValue): bool;
    fn formatText(alloc: std.mem.Allocator): ![]u8;
    fn appendJson(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8)): !void;
}

export fn appendJsonEscapedString(alloc: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export class SingleKV {
    key: Key,
    value: LogValue,
    fn init(k: Key, v: LogValue): SingleKV;
    fn str(k: &[]u8, v: &[]u8): SingleKV;
    fn int(k: &[]u8, v: i64): SingleKV;
    fn uint(k: &[]u8, v: u64): SingleKV;
    fn float(k: &[]u8, v: f64): SingleKV;
    fn flag(k: &[]u8, v: bool): SingleKV;
    fn err(k: &[]u8, msg: &[]u8): SingleKV;
    fn bytes(k: &[]u8, data: &[]u8, kind: BytesKind): SingleKV;
    fn none(k: &[]u8): SingleKV;
    fn keyStr(): &[]u8;
    fn eql(other: SingleKV): bool;
    fn clone(alloc: std.mem.Allocator): !SingleKV;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BorrowedKV {
    items: &[]SingleKV,
    fn empty(): BorrowedKV;
    fn fromSlice(slice: &[]SingleKV): BorrowedKV;
    fn len(): usize;
    fn isEmpty(): bool;
    fn at(index: usize): SingleKV?;
    fn find(key_name: &[]u8): LogValue?;
}

export class OwnedKV {
    items: std.ArrayListUnmanaged(SingleKV),
    fn init(): OwnedKV;
    fn fromSlice(alloc: std.mem.Allocator, slice: &[]SingleKV): !OwnedKV;
    fn push(_: auto, alloc: std.mem.Allocator, kv: SingleKV): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]SingleKV;
    fn asBorrowed(): BorrowedKV;
    fn clone(alloc: std.mem.Allocator): !OwnedKV;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OwnedKVList {
    items: std.ArrayListUnmanaged(SingleKV),
    depth_count: usize,
    fn init(): OwnedKVList;
    fn fromSlice(alloc: std.mem.Allocator, slice: &[]SingleKV): !OwnedKVList;
    fn extend(alloc: std.mem.Allocator, extra: &[]SingleKV): !OwnedKVList;
    fn append(_: auto, alloc: std.mem.Allocator, kv: SingleKV): !void;
    fn len(): usize;
    fn depth(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]SingleKV;
    fn findLast(key_name: &[]u8): LogValue?;
    fn clone(alloc: std.mem.Allocator): !OwnedKVList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FnValue {
    func: LazyValueFn,
    ctx: usize,
    fn init(func: LazyValueFn, ctx: usize): FnValue;
    fn evaluate(): LogValue;
}

export class ErrorValue {
    description: &[]u8,
    cause: (&[]u8)?,
    fn init(desc: &[]u8): ErrorValue;
    fn withCause(desc: &[]u8, cause_msg: &[]u8): ErrorValue;
    fn toLogValue(): LogValue;
    fn formatChain(alloc: std.mem.Allocator): ![]u8;
}

export class RecordLocation {
    file: &[]u8,
    line: u32,
    column: u32,
    function: &[]u8,
    module: &[]u8,
    fn init(file_path: &[]u8, line_num: u32, col_num: u32, func_name: &[]u8, mod_path: &[]u8): RecordLocation;
    fn empty(): RecordLocation;
    fn isEmpty(): bool;
    fn eql(other: RecordLocation): bool;
    fn formatShort(alloc: std.mem.Allocator): ![]u8;
}

export class RecordStatic {
    location: RecordLocation,
    level: Level,
    tag: &[]u8,
    fn init(loc: RecordLocation, lv: Level, tag_str: &[]u8): RecordStatic;
    fn simple(lv: Level): RecordStatic;
}

export class Record {
    rstatic: RecordStatic,
    msg_text: &[]u8,
    kv_list: BorrowedKV,
    fn init(rstatic: RecordStatic, msg_text: &[]u8, kv_list: BorrowedKV): Record;
    fn simple(lv: Level, msg_text: &[]u8, kvs: &[]SingleKV): Record;
    fn level(): Level;
    fn msg(): &[]u8;
    fn tag(): &[]u8;
    fn location(): RecordLocation;
    fn file(): &[]u8;
    fn line(): u32;
    fn column(): u32;
    fn function(): &[]u8;
    fn module(): &[]u8;
    fn kv(): BorrowedKV;
    fn kvCount(): usize;
    fn findKv(key_name: &[]u8): LogValue?;
    fn isEnabledFor(filter_level: FilterLevel): bool;
}

export class TextSerializer {
    buf: std.ArrayListUnmanaged(u8),
    count: usize,
    separator: &[]u8,
    fn init(): TextSerializer;
    fn withSeparator(sep: &[]u8): TextSerializer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reset(_: auto);
    fn asSlice(): &[]u8;
    fn emittedCount(): usize;
    fn emitValue(_: auto, alloc: std.mem.Allocator, k: Key, v: LogValue): !void;
    fn emitBool(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: bool): !void;
    fn emitChar(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u21): !void;
    fn emitI8(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: i8): !void;
    fn emitU8(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u8): !void;
    fn emitI16(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: i16): !void;
    fn emitU16(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u16): !void;
    fn emitI32(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: i32): !void;
    fn emitU32(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u32): !void;
    fn emitI64(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: i64): !void;
    fn emitU64(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u64): !void;
    fn emitI128(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: i128): !void;
    fn emitU128(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u128): !void;
    fn emitIsize(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: isize): !void;
    fn emitUsize(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: usize): !void;
    fn emitF32(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: f32): !void;
    fn emitF64(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: f64): !void;
    fn emitStr(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: &[]u8): !void;
    fn emitUnit(_: auto, alloc: std.mem.Allocator, k: &[]u8): !void;
    fn emitNone(_: auto, alloc: std.mem.Allocator, k: &[]u8): !void;
    fn emitBytes(_: auto, alloc: std.mem.Allocator, k: &[]u8, data: &[]u8, kind: BytesKind): !void;
    fn emitSingleKv(_: auto, alloc: std.mem.Allocator, kv: SingleKV): !void;
    fn emitBorrowedKv(_: auto, alloc: std.mem.Allocator, kvs: BorrowedKV): !void;
    fn emitOwnedKvList(_: auto, alloc: std.mem.Allocator, kvs: OwnedKVList): !void;
    fn formatRecord(_: auto, alloc: std.mem.Allocator, rec: Record, logger_kvs: OwnedKVList): ![]u8;
}

export class JsonSerializer {
    buf: std.ArrayListUnmanaged(u8),
    count: usize,
    fn init(): JsonSerializer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reset(_: auto);
    fn asSlice(): &[]u8;
    fn emittedCount(): usize;
    fn emitValue(_: auto, alloc: std.mem.Allocator, k: Key, v: LogValue): !void;
    fn emitStr(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: &[]u8): !void;
    fn emitI64(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: i64): !void;
    fn emitU64(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: u64): !void;
    fn emitBool(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: bool): !void;
    fn emitF64(_: auto, alloc: std.mem.Allocator, k: &[]u8, v: f64): !void;
    fn formatRecord(_: auto, alloc: std.mem.Allocator, rec: Record, logger_kvs: OwnedKVList): ![]u8;
}

export class CountingSerializer {
    field_count: usize,
    key_bytes: usize,
    fn init(): CountingSerializer;
    fn emitKv(_: auto, kv: SingleKV);
    fn emitAll(_: auto, logger_kvs: OwnedKVList, rec_kvs: BorrowedKV);
    fn reset(_: auto);
}

export class CollectedField {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CollectingSerializer {
    fields: std.ArrayListUnmanaged(CollectedField),
    fn init(): CollectingSerializer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn emitValue(_: auto, alloc: std.mem.Allocator, k: Key, v: LogValue): !void;
    fn emitAll(_: auto, alloc: std.mem.Allocator, logger_kvs: OwnedKVList, rec_kvs: BorrowedKV): !void;
    fn len(): usize;
    fn findLast(key_name: &[]u8): (&[]u8)?;
}

export enum DrainFormat {
    text,
    json
}

export class Drain {
    ctx: usize,
    log_fn: DrainLogFn,
    enabled_fn: DrainEnabledFn,
    flush_fn: DrainFlushFn,
    fn init(ctx: usize, log_fn: DrainLogFn, enabled_fn: DrainEnabledFn, flush_fn: DrainFlushFn): Drain;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
}

export class Discard {
    _pad: u8,
    fn init(): Discard;
    fn asDrain(): Drain;
    fn log(_alloc: std.mem.Allocator, _rec: Record, _kvs: OwnedKVList): !void;
    fn isEnabled(_level: Level): bool;
    fn flush(): !void;
}

export class BufferDrain {
    output: std.ArrayListUnmanaged(u8),
    format: DrainFormat,
    record_count: usize,
    flushed_count: usize,
    fn init(format: DrainFormat): BufferDrain;
    fn text(): BufferDrain;
    fn json(): BufferDrain;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
    fn asSlice(): &[]u8;
    fn count(): usize;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(_level: Level): bool;
    fn flush(_: auto): !void;
    fn asDrain(_: auto): Drain;
}

export class CapturedRecord {
    level: Level,
    msg: []u8,
    tag: []u8,
    kv_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MemoryDrain {
    records: std.ArrayListUnmanaged(CapturedRecord),
    max_records: usize,
    fn init(): MemoryDrain;
    fn withCapacityLimit(limit: usize): MemoryDrain;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn at(index: usize): CapturedRecord?;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn flush(_: auto): !void;
    fn asDrain(_: auto): Drain;
}

export class FdDrain {
    fd: i32,
    format: DrainFormat,
    fn init(fd: i32, format: DrainFormat): FdDrain;
    fn stderr(format: DrainFormat): FdDrain;
    fn stdout(format: DrainFormat): FdDrain;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn asDrain(_: auto): Drain;
}

export class LevelFilter {
    inner: Drain,
    max_level: FilterLevel,
    fn init(inner: Drain, level: Level): LevelFilter;
    fn fromFilterLevel(inner: Drain, level: FilterLevel): LevelFilter;
    fn isEnabled(level: Level): bool;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class Filter {
    inner: Drain,
    predicate: RecordPredicateFn,
    fn init(inner: Drain, predicate: RecordPredicateFn): Filter;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class Duplicate {
    first: Drain,
    second: Drain,
    fn init(d1: Drain, d2: Drain): Duplicate;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class Fuse {
    inner: Drain,
    tripped: bool,
    fn init(inner: Drain): Fuse;
    fn isTripped(): bool;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(_: auto): !void;
    fn asDrain(_: auto): Drain;
}

export class IgnoreResult {
    inner: Drain,
    ignored_errors: usize,
    fn init(inner: Drain): IgnoreResult;
    fn ignoredErrorCount(): usize;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(_: auto): !void;
    fn asDrain(_: auto): Drain;
}

export class MutexDrain {
    inner: Drain,
    poisoned: bool,
    lock_count: usize,
    fn init(inner: Drain): MutexDrain;
    fn isPoisoned(): bool;
    fn markPoisoned(_: auto);
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(_: auto): !void;
    fn asDrain(_: auto): Drain;
}

export class Logger {
    drain: Drain,
    kv_list: OwnedKVList,
    fn root(alloc: std.mem.Allocator, drain: Drain, kvs: &[]SingleKV): !Logger;
    fn rootEmpty(drain: Drain): Logger;
    fn discard(): Logger;
    fn newChild(alloc: std.mem.Allocator, extra: &[]SingleKV): !Logger;
    fn withKv(alloc: std.mem.Allocator, kv: SingleKV): !Logger;
    fn clone(alloc: std.mem.Allocator): !Logger;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn list(): OwnedKVList;
    fn kvCount(): usize;
    fn scopeDepth(): usize;
    fn log(alloc: std.mem.Allocator, rec: Record): !void;
    fn logFull(alloc: std.mem.Allocator, level: Level, msg: &[]u8, tag: &[]u8, loc: RecordLocation, kvs: &[]SingleKV): !void;
    fn logWith(alloc: std.mem.Allocator, level: Level, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn crit(alloc: std.mem.Allocator, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn err(alloc: std.mem.Allocator, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn warn(alloc: std.mem.Allocator, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn info(alloc: std.mem.Allocator, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn debug(alloc: std.mem.Allocator, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn trace(alloc: std.mem.Allocator, msg: &[]u8, kvs: &[]SingleKV): !void;
    fn critMsg(alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn errMsg(alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn warnMsg(alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn infoMsg(alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn debugMsg(alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn traceMsg(alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn isEnabled(level: Level): bool;
    fn isCritEnabled(): bool;
    fn isErrEnabled(): bool;
    fn isWarnEnabled(): bool;
    fn isInfoEnabled(): bool;
    fn isDebugEnabled(): bool;
    fn isTraceEnabled(): bool;
    fn flush(): !void;
}

export class MapError {
    inner: Drain,
    mapper: MapErrorFn,
    fn init(inner: Drain, mapper: MapErrorFn): MapError;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class RuntimeLevelFilter {
    inner: Drain,
    current_level: FilterLevel,
    dropped_count: usize,
    fn init(inner: Drain, initial: FilterLevel): RuntimeLevelFilter;
    fn setLevel(_: auto, level: FilterLevel);
    fn getLevel(): FilterLevel;
    fn droppedCount(): usize;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class SamplingDrain {
    inner: Drain,
    sample_rate: u64,
    always_pass_errors: bool,
    seen: u64,
    forwarded: u64,
    fn init(inner: Drain, sample_rate: u64, always_pass_errors: bool): SamplingDrain;
    fn seenCount(): u64;
    fn forwardedCount(): u64;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class TagFilterDrain {
    inner: Drain,
    required_prefix: &[]u8,
    exact_match: bool,
    fn exact(inner: Drain, tag: &[]u8): TagFilterDrain;
    fn prefix(inner: Drain, tag_prefix: &[]u8): TagFilterDrain;
    fn matches(tag: &[]u8): bool;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class RingBufferDrain {
    slots: []CapturedRecord,
    occupied: []bool,
    cap: usize,
    head: usize,
    count: usize,
    total_logged: u64,
    fn init(alloc: std.mem.Allocator, cap_limit: usize): !RingBufferDrain;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn capacity(): usize;
    fn totalLogged(): u64;
    fn getOldest(index: usize): CapturedRecord?;
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn asDrain(_: auto): Drain;
}

export class FanoutDrain {
    sinks: [8]Drain,
    sink_count: usize,
    fn init(): FanoutDrain;
    fn addSink(_: auto, sink: Drain): bool;
    fn len(): usize;
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class PushFnValueSerializer {
    emitted_value: LogValue?,
    was_called: bool,
    fn init(): PushFnValueSerializer;
    fn emit(_: auto, val: LogValue): !void;
    fn emitStr(_: auto, s: &[]u8): !void;
    fn emitI64(_: auto, v: i64): !void;
    fn emitU64(_: auto, v: u64): !void;
    fn emitBool(_: auto, v: bool): !void;
    fn finish(): LogValue;
}

export class PushFnValue {
    cb: PushValueCallback,
    ctx: usize,
    fn init(cb: PushValueCallback, ctx: usize): PushFnValue;
    fn evaluate(rec: Record): !LogValue;
}

export fn levelAnsiColor(lv: Level): &[]u8;
export fn formatCompact(alloc: std.mem.Allocator, rec: Record, logger_kvs: OwnedKVList, use_color: bool): ![]u8;
export fn formatJsonPretty(alloc: std.mem.Allocator, rec: Record, logger_kvs: OwnedKVList): ![]u8;
export class ModuleRule {
    module_prefix: []u8,
    max_level: FilterLevel,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnvFilterSpec {
    default_level: FilterLevel,
    rules: std.ArrayListUnmanaged(ModuleRule),
    fn init(default_level: FilterLevel): EnvFilterSpec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parse(alloc: std.mem.Allocator, spec: &[]u8): !EnvFilterSpec;
    fn addRule(_: auto, alloc: std.mem.Allocator, module_prefix: &[]u8, level: FilterLevel): !void;
    fn levelForModule(module_path: &[]u8): FilterLevel;
    fn accepts(module_path: &[]u8, level: Level): bool;
    fn ruleCount(): usize;
}

export class ModuleLevelFilter {
    inner: Drain,
    spec: EnvFilterSpec,
    fn init(inner: Drain, spec: EnvFilterSpec): ModuleLevelFilter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export class LogStats {
    critical: u64,
    err: u64,
    warning: u64,
    info: u64,
    debug: u64,
    trace: u64,
    errors_from_sink: u64,
    fn zero(): LogStats;
    fn recordLevel(_: auto, lv: Level);
    fn total(): u64;
    fn countFor(lv: Level): u64;
    fn errorSeverityCount(): u64;
    fn reset(_: auto);
}

export class StatsDrain {
    inner: Drain,
    stats: LogStats,
    fn init(inner: Drain): StatsDrain;
    fn snapshot(): LogStats;
    fn reset(_: auto);
    fn log(_: auto, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void;
    fn isEnabled(level: Level): bool;
    fn flush(): !void;
    fn asDrain(_: auto): Drain;
}

export fn kvStr(k: &[]u8, v: &[]u8): SingleKV;
export fn kvInt(k: &[]u8, v: i64): SingleKV;
export fn kvUint(k: &[]u8, v: u64): SingleKV;
export fn kvFloat(k: &[]u8, v: f64): SingleKV;
export fn kvBool(k: &[]u8, v: bool): SingleKV;
export fn kvErr(k: &[]u8, msg: &[]u8): SingleKV;
export fn kvBytes(k: &[]u8, data: &[]u8, kind: BytesKind): SingleKV;
export fn discardLogger(): Logger;
