// Type definitions for CP

import { NanFunctionCallbackFn } from "./callbacks.cp";
import { NanValue } from "./value.cp";
export class NanExportEntry {
    name: &[]u8,
    value: NanValue,
    function_cb: NanFunctionCallbackFn?,
}

export class NanCleanupHook {
    callback: NanCleanupHookFn,
    arg: usize,
    active: bool,
}

export class NanAddonModule {
    module_name: &[]u8,
    abi_version: u32,
    context_aware: bool,
    worker_thread_id: u32,
    exports: std.ArrayList(NanExportEntry),
    cleanup_hooks: std.ArrayList(NanCleanupHook),
    initialized: bool,
    fn init(name: &[]u8, abi_version: u32, worker_thread_id: u32): NanAddonModule;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn exportMethod(_: auto, allocator: std.mem.Allocator, name: &[]u8, cb: NanFunctionCallbackFn): !void;
    fn exportValue(_: auto, allocator: std.mem.Allocator, name: &[]u8, val: NanValue): !void;
    fn findExport(name: &[]u8): NanExportEntry?;
    fn exportCount(): usize;
    fn addCleanupHook(_: auto, allocator: std.mem.Allocator, cb: NanCleanupHookFn, arg: usize): !void;
    fn runCleanupHooks(_: auto);
}

export enum NanPromiseState {
    pending,
    fulfilled,
    rejected
}

export class NanPromiseResolver {
    state: NanPromiseState,
    result: NanValue,
    fn init(): NanPromiseResolver;
    fn resolve(_: auto, val: NanValue): bool;
    fn reject(_: auto, err_val: NanValue): bool;
    fn isPending(): bool;
    fn isFulfilled(): bool;
    fn isRejected(): bool;
}

export class NanMicrotask {
    callback: NanMicrotaskFn,
    data: usize,
}

export class NanMicrotaskQueue {
    pending: std.ArrayList(NanMicrotask),
    executed_total: u64,
    fn init(): NanMicrotaskQueue;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enqueue(_: auto, allocator: std.mem.Allocator, cb: NanMicrotaskFn, data: usize): !void;
    fn performCheckpoint(_: auto): usize;
}

import { NanValue } from "./value.cp";
import { NanObjectStore } from "./object_store.cp";
import { nanStrictEquals, nanToString } from "./converters.cp";
export fn arrayIndexOf(store: &mut NanObjectStore, arr_id: u64, target: NanValue, from_index: usize): usize?;
export fn arrayLastIndexOf(store: &mut NanObjectStore, arr_id: u64, target: NanValue): usize?;
export fn arrayIncludes(store: &mut NanObjectStore, arr_id: u64, target: NanValue): bool;
export fn arraySlice(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, start: usize, end: usize): !NanValue;
export fn arrayConcat(store: &mut NanObjectStore, allocator: std.mem.Allocator, a_id: u64, b_id: u64): !NanValue;
export fn arrayReverse(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64): !void;
export fn arrayFill(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, fill_val: NanValue, start: usize, end: usize): !void;
export fn arrayJoin(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, sep: &[]u8): ![]u8;
export fn arrayShift(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64): !NanValue;
export fn arrayMap(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, f: &(NanValue, usize) => NanValue): !NanValue;
export fn arrayFilter(store: &mut NanObjectStore, allocator: std.mem.Allocator, arr_id: u64, pred: &(NanValue, usize) => bool): !NanValue;
import { NanCallback } from "./callbacks.cp";
import { NanValue } from "./value.cp";
export enum NanWorkState {
    pending,
    queued,
    executing,
    completed_ok,
    completed_error,
    destroyed
}

export class NanAsyncResource {
    name: &[]u8,
    async_id: u64,
    trigger_async_id: u64,
    active: bool,
    invocations: u64,
    fn init(name: &[]u8, async_id: u64, trigger_id: u64): NanAsyncResource;
    fn runInAsyncScope(_: auto, target: NanValue, cb: &mut NanCallback, args: &[]NanValue): NanValue?;
    fn destroy(_: auto);
}

export class NanProgressEvent {
    step: u64,
    total: u64,
    payload: &[]u8,
}

export class NanAsyncWorker {
    resource: NanAsyncResource,
    state: NanWorkState,
    callback: NanCallback,
    execute_fn: NanWorkerExecuteFn?,
    error_msg: &[]u8,
    user_data: usize,
    result_value: NanValue,
    progress_events: std.ArrayList(NanProgressEvent),
    fn init(resource_name: &[]u8, async_id: u64, cb: NanCallback, exec_fn: NanWorkerExecuteFn?): NanAsyncWorker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setErrorMessage(_: auto, msg: &[]u8);
    fn errorMessage(): &[]u8;
    fn hasError(): bool;
    fn sendProgress(_: auto, allocator: std.mem.Allocator, step: u64, total: u64, payload: &[]u8): !void;
    fn runSync(_: auto): NanValue?;
}

export class NanAsyncWorkQueue {
    queued_count: u64,
    completed_count: u64,
    failed_count: u64,
    fn init(): NanAsyncWorkQueue;
    fn queueAndDrain(_: auto, worker: &mut NanAsyncWorker): NanValue?;
}

export class NanBigIntI64Result {
    value: i64,
    lossless: bool,
}

export class NanBigIntU64Result {
    value: u64,
    lossless: bool,
}

export class NanBigInt {
    sign_bit: bool,
    word_count: usize,
    words: [4]u64,
    fn fromI64(v: i64): NanBigInt;
    fn fromU64(v: u64): NanBigInt;
    fn fromWords(sign_bit: bool, words: &[]u64): NanBigInt;
    fn isZero(): bool;
    fn isNegative(): bool;
    fn int64Value(): NanBigIntI64Result;
    fn uint64Value(): NanBigIntU64Result;
    fn eql(other: NanBigInt): bool;
    fn toHexString(allocator: std.mem.Allocator): ![]u8;
}

export fn isSafeIntegerF64(v: f64): bool;
export fn isSafeIntegerI64(v: i64): bool;
export enum NanEncoding {
    ascii,
    utf8,
    base64,
    ucs2,
    binary,
    hex,
    buffer
}

export enum NanTypedArrayKind {
    int8_array,
    uint8_array,
    uint8_clamped_array,
    int16_array,
    uint16_array,
    int32_array,
    uint32_array,
    float32_array,
    float64_array,
    bigint64_array,
    biguint64_array,
    data_view
}

export fn typedArrayElementSize(kind: NanTypedArrayKind): usize;
export class NanBuffer {
    data: []u8,
    owned: bool,
    fn alloc(allocator: std.mem.Allocator, size: usize): !NanBuffer;
    fn copyFrom(allocator: std.mem.Allocator, src: &[]u8): !NanBuffer;
    fn takeOwned(buf: []u8): NanBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn length(): usize;
    fn asSlice(): &[]u8;
    fn slice(start: usize, end: usize): &[]u8;
    fn writeByte(_: auto, idx: usize, val: u8): bool;
    fn readU32LE(offset: usize): u32?;
    fn writeU32LE(_: auto, offset: usize, val: u32): bool;
}

export class NanTypedArrayView {
    kind: NanTypedArrayKind,
    bytes: &[]u8,
    byte_offset: usize,
    byte_length: usize,
    fn init(kind: NanTypedArrayKind, backing: &[]u8, byte_offset: usize, byte_length: usize): NanTypedArrayView;
    fn length(): usize;
    fn byteLength(): usize;
    fn readF64(index: usize): f64?;
    fn readI32(index: usize): i32?;
}

export fn nanDecodeBytesLength(input: &[]u8, enc: NanEncoding): usize;
export fn nanEncode(allocator: std.mem.Allocator, bytes: &[]u8, enc: NanEncoding): ![]u8;
export fn nanDecode(allocator: std.mem.Allocator, text: &[]u8, enc: NanEncoding): ![]u8;
export fn encodeHexLower(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexNibble(c: u8): u8?;
export fn decodeHex(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn encodeBase64Std(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn decodeBase64Std(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
import { NanMaybeLocal, NanValue } from "./value.cp";
export class NanReturnValue {
    value: NanValue,
    is_set: bool,
    fn init(): NanReturnValue;
    fn set(_: auto, val: NanValue);
    fn setBool(_: auto, v: bool);
    fn setInt32(_: auto, v: i32);
    fn setUint32(_: auto, v: u32);
    fn setNumber(_: auto, v: f64);
    fn setString(_: auto, s: &[]u8);
    fn setNull(_: auto);
    fn setUndefined(_: auto);
    fn setEmptyString(_: auto);
    fn get(): NanValue;
}

export class NanFunctionCallbackInfo {
    args: &[]NanValue,
    this_val: NanValue,
    holder: NanValue,
    data: NanValue,
    is_construct_call: bool,
    return_value: NanReturnValue,
    threw_error: bool,
    error_message: &[]u8,
    fn init(args: &[]NanValue, this_val: NanValue): NanFunctionCallbackInfo;
    fn length(): usize;
    fn arg(index: usize): NanValue;
    fn thisObj(): NanValue;
    fn getHolder(): NanValue;
    fn getData(): NanValue;
    fn isConstructCall(): bool;
    fn setReturn(_: auto, val: NanValue);
    fn throwMsg(_: auto, msg: &[]u8);
}

export class NanPropertyCallbackInfo {
    property_name: &[]u8,
    index: u32,
    is_indexed: bool,
    this_val: NanValue,
    holder: NanValue,
    data: NanValue,
    return_value: NanReturnValue,
    should_throw_on_error: bool,
    fn named(prop: &[]u8, this_val: NanValue): NanPropertyCallbackInfo;
    fn indexed(idx: u32, this_val: NanValue): NanPropertyCallbackInfo;
    fn setReturn(_: auto, val: NanValue);
}

export class NanCallback {
    name: &[]u8,
    handler: NanFunctionCallbackFn?,
    call_count: u64,
    disposed: bool,
    fn empty(): NanCallback;
    fn init(name: &[]u8, handler: NanFunctionCallbackFn): NanCallback;
    fn isEmpty(): bool;
    fn reset(_: auto);
    fn resetWith(_: auto, name: &[]u8, handler: NanFunctionCallbackFn);
    fn call(_: auto, target: NanValue, args: &[]NanValue): NanMaybeLocal;
}

export fn nanCall(cb: &mut NanCallback, recv: NanValue, args: &[]NanValue): NanMaybeLocal;
import { NanValue } from "./value.cp";
import { NanObjectStore } from "./object_store.cp";
export class NanContext {
    context_id: u64,
    global_obj_id: u64,
    security_token: &[]u8,
    code_gen_allowed: bool,
    entered_depth: u32,
    embedder_data: [8]usize,
    fn init(ctx_id: u64, global_obj_id: u64): NanContext;
    fn enter(_: auto);
    fn exit(_: auto);
    fn isEntered(): bool;
    fn setSecurityToken(_: auto, token: &[]u8);
    fn allowCodeGenerationFromStrings(_: auto, allow: bool);
    fn setEmbedderData(_: auto, slot: usize, val: usize): bool;
    fn getEmbedderData(slot: usize): usize;
    fn global(): NanValue;
    fn sharesOriginWith(other: NanContext): bool;
}

export class NanContextStack {
    contexts: std.ArrayList(NanContext),
    active_stack: std.ArrayList(usize),
    next_ctx_id: u64,
    fn init(): NanContextStack;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn createContext(_: auto, allocator: std.mem.Allocator, store: &mut NanObjectStore): !usize;
    fn enterContext(_: auto, allocator: std.mem.Allocator, idx: usize): !bool;
    fn exitContext(_: auto): bool;
    fn currentContextIndex(): usize?;
    fn currentGlobalObjId(): u64?;
}

import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
export fn nanToBool(val: NanValue): NanMaybeBool;
export fn nanToNumber(val: NanValue): NanMaybeF64;
export fn nanToInt32(val: NanValue): NanMaybeI32;
export fn nanToUint32(val: NanValue): NanMaybeU32;
export fn nanToInteger(val: NanValue): NanMaybeI64;
export fn nanToString(allocator: std.mem.Allocator, val: NanValue): ![]u8;
export fn nanToDetailString(allocator: std.mem.Allocator, val: NanValue): ![]u8;
export fn nanStrictEquals(a: NanValue, b: NanValue): bool;
export fn nanEquals(a: NanValue, b: NanValue): NanMaybeBool;
export fn nanSameValue(a: NanValue, b: NanValue): bool;
export fn nanToObject(val: NanValue): NanMaybeLocal;
import { NanValue } from "./value.cp";
export class NanRegExp {
    pattern: &[]u8,
    flags: u32,
    last_index: usize,
    fn init(pattern: &[]u8, flags: u32): NanRegExp;
    fn isGlobal(): bool;
    fn isIgnoreCase(): bool;
    fn isMultiline(): bool;
    fn isSticky(): bool;
    fn isUnicode(): bool;
    fn isDotAll(): bool;
    fn formatFlags(allocator: std.mem.Allocator): ![]u8;
    fn testLiteral(_: auto, haystack: &[]u8): bool;
    fn reset(_: auto);
}

export fn eqlAsciiIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn parseRegExpFlags(flag_str: &[]u8): u32?;
export class NanDate {
    epoch_ms: f64,
    fn fromMillis(ms: f64): NanDate;
    fn invalid(): NanDate;
    fn isValid(): bool;
    fn valueOf(): f64;
    fn toSeconds(): f64;
    fn addMillis(delta_ms: f64): NanDate;
    fn toValue(): NanValue;
}

import { NanValue } from "./value.cp";
export enum NanErrorKind {
    generic_error,
    type_error,
    range_error,
    reference_error,
    syntax_error,
    uri_error,
    errno_error
}

export class NanError {
    kind: NanErrorKind,
    message: &[]u8,
    errno_code: i32,
    syscall: &[]u8,
    path: &[]u8,
    fn generic(msg: &[]u8): NanError;
    fn typeError(msg: &[]u8): NanError;
    fn rangeError(msg: &[]u8): NanError;
    fn referenceError(msg: &[]u8): NanError;
    fn syntaxError(msg: &[]u8): NanError;
    fn errnoException(code: i32, syscall: &[]u8, msg: &[]u8, path: &[]u8): NanError;
    fn kindName(): &[]u8;
    fn toValue(): NanValue;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class NanMessage {
    message: &[]u8,
    resource_name: &[]u8,
    line_number: i32,
    start_column: i32,
    end_column: i32,
    fn init(msg: &[]u8, resource: &[]u8, line: i32, col: i32): NanMessage;
}

export class NanTryCatch {
    caught: bool,
    error_val: NanError,
    msg: NanMessage,
    verbose: bool,
    capture_message: bool,
    rethrown: bool,
    fn init(): NanTryCatch;
    fn hasCaught(): bool;
    fn canContinue(): bool;
    fn exception(): NanValue;
    fn message(): NanMessage?;
    fn throwError(_: auto, err: NanError);
    fn throwGeneric(_: auto, msg: &[]u8);
    fn throwTypeError(_: auto, msg: &[]u8);
    fn throwRangeError(_: auto, msg: &[]u8);
    fn throwReferenceError(_: auto, msg: &[]u8);
    fn throwSyntaxError(_: auto, msg: &[]u8);
    fn reThrow(_: auto): NanValue;
    fn reset(_: auto);
    fn setVerbose(_: auto, v: bool);
    fn setCaptureMessage(_: auto, v: bool);
}

export class NanExternalOneByteStringResource {
    data: &[]u8,
    disposed: bool,
    dispose_cb: ExternalStringDisposeFn?,
    user_ctx: usize,
    fn init(data: &[]u8, cb: ExternalStringDisposeFn?, ctx: usize): NanExternalOneByteStringResource;
    fn length(): usize;
    fn asSlice(): &[]u8;
    fn dispose(_: auto);
}

export class NanExternalTwoByteStringResource {
    data: &[]u16,
    disposed: bool,
    dispose_cb: ExternalStringDisposeFn?,
    user_ctx: usize,
    fn init(data: &[]u16, cb: ExternalStringDisposeFn?, ctx: usize): NanExternalTwoByteStringResource;
    fn length(): usize;
    fn asSlice(): &[]u16;
    fn dispose(_: auto);
}

export class NanExternalStringPool {
    one_byte_resources: std.ArrayList(NanExternalOneByteStringResource),
    two_byte_resources: std.ArrayList(NanExternalTwoByteStringResource),
    total_external_bytes: usize,
    fn init(): NanExternalStringPool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn registerOneByte(_: auto, allocator: std.mem.Allocator, res: NanExternalOneByteStringResource): !usize;
    fn registerTwoByte(_: auto, allocator: std.mem.Allocator, res: NanExternalTwoByteStringResource): !usize;
    fn liveCount(): usize;
}

import { NanPropertyCallbackInfo } from "./callbacks.cp";
import { NanValue } from "./value.cp";
export class NanNamedPropertyHandler {
    getter: NanPropertyGetterFn?,
    setter: NanPropertySetterFn?,
    query: NanPropertyQueryFn?,
    deleter: NanPropertyDeleterFn?,
    data: NanValue,
    get_count: u64,
    set_count: u64,
    query_count: u64,
    delete_count: u64,
    fn empty(): NanNamedPropertyHandler;
    fn invokeGet(_: auto, prop: &[]u8, this_val: NanValue): NanValue?;
    fn invokeSet(_: auto, prop: &[]u8, val: NanValue, this_val: NanValue): NanValue?;
    fn invokeQuery(_: auto, prop: &[]u8, this_val: NanValue): u8?;
    fn invokeDelete(_: auto, prop: &[]u8, this_val: NanValue): bool?;
}

export class NanIndexedPropertyHandler {
    getter: NanIndexGetterFn?,
    setter: NanIndexSetterFn?,
    query: NanIndexQueryFn?,
    deleter: NanIndexDeleterFn?,
    data: NanValue,
    get_count: u64,
    set_count: u64,
    query_count: u64,
    delete_count: u64,
    fn empty(): NanIndexedPropertyHandler;
    fn invokeGet(_: auto, index: u32, this_val: NanValue): NanValue?;
    fn invokeSet(_: auto, index: u32, val: NanValue, this_val: NanValue): NanValue?;
    fn invokeQuery(_: auto, index: u32, this_val: NanValue): u8?;
    fn invokeDelete(_: auto, index: u32, this_val: NanValue): bool?;
}

import { NanValue, NanMaybeLocal, NanMaybeBool, NanHandleScope } from "./value.cp";
import { NanPersistent, NanPersistentTable, NanWeakCallbackType } from "./persistent.cp";
import { NanIsolateHeap, NanHeapStatistics } from "./isolate_heap.cp";
import { NanObjectStore } from "./object_store.cp";
import { NanContextStack } from "./context_sandbox.cp";
import { NanMicrotaskQueue, NanMicrotaskFn, NanAddonModule } from "./addon_registry.cp";
import { NanEventLoop } from "./uv_loop_bridge.cp";
import { NanTryCatch, NanError } from "./errors_trycatch.cp";
import { NanExternalStringPool } from "./external_string.cp";
import { NanAsyncWorkQueue, NanAsyncWorker } from "./async_worker.cp";
export class NanIsolate {
    isolate_id: u64,
    node_abi: u32,
    heap: NanIsolateHeap,
    objects: NanObjectStore,
    persistents: NanPersistentTable,
    contexts: NanContextStack,
    microtasks: NanMicrotaskQueue,
    event_loop: NanEventLoop,
    try_catch: NanTryCatch,
    external_strings: NanExternalStringPool,
    work_queue: NanAsyncWorkQueue,
    scope_depth: u32,
    terminated: bool,
    fn init(isolate_id: u64, node_abi: u32): NanIsolate;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enterHandleScope(_: auto): NanHandleScope;
    fn exitHandleScope(_: auto, sc: &mut NanHandleScope);
    fn newObject(_: auto, allocator: std.mem.Allocator): !NanValue;
    fn newArray(_: auto, allocator: std.mem.Allocator, len: usize): !NanValue;
    fn setProp(_: auto, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProp(obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn createPersistent(_: auto, allocator: std.mem.Allocator, val: NanValue): !NanPersistent;
    fn makeWeak(_: auto, handle: &mut NanPersistent, param: usize, kind: NanWeakCallbackType): bool;
    fn throwError(_: auto, err: NanError);
    fn hasPendingException(): bool;
    fn clearException(_: auto);
    fn adjustExternalMemory(_: auto, delta: i64): i64;
    fn getHeapStatistics(): NanHeapStatistics;
    fn enqueueMicrotask(_: auto, allocator: std.mem.Allocator, cb: NanMicrotaskFn, data: usize): !void;
    fn performMicrotaskCheckpoint(_: auto): usize;
    fn queueAsyncWorker(_: auto, worker: &mut NanAsyncWorker): NanValue?;
    fn terminateExecution(_: auto);
    fn isExecutionTerminating(): bool;
    fn cancelTerminateExecution(_: auto);
    fn createAddon(_: auto, name: &[]u8, worker_id: u32): NanAddonModule;
}

export class NanHeapStatistics {
    total_heap_size: usize,
    total_heap_size_executable: usize,
    total_physical_size: usize,
    total_available_size: usize,
    used_heap_size: usize,
    heap_size_limit: usize,
    malloced_memory: usize,
    peak_malloced_memory: usize,
    external_memory: usize,
    does_zap_garbage: bool,
    number_of_native_contexts: usize,
    number_of_detached_contexts: usize,
    fn defaultStats(): NanHeapStatistics;
    fn utilizationPercent(): f64;
    fn remainingBeforeLimit(): usize;
}

export class NanGcHookEntry {
    id: u64,
    gc_type_filter: u32,
    callback: NanGcCallbackFn,
    active: bool,
    invocation_count: u64,
}

export class NanIsolateHeap {
    stats: NanHeapStatistics,
    external_memory_bytes: i64,
    prologue_hooks: std.ArrayList(NanGcHookEntry),
    epilogue_hooks: std.ArrayList(NanGcHookEntry),
    next_hook_id: u64,
    gc_cycles: u64,
    low_memory_notifications: u64,
    idle_notifications: u64,
    fn init(): NanIsolateHeap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addGcPrologueCallback(_: auto, allocator: std.mem.Allocator, cb: NanGcCallbackFn, gc_type_filter: u32): !u64;
    fn removeGcPrologueCallback(_: auto, id: u64): bool;
    fn addGcEpilogueCallback(_: auto, allocator: std.mem.Allocator, cb: NanGcCallbackFn, gc_type_filter: u32): !u64;
    fn removeGcEpilogueCallback(_: auto, id: u64): bool;
    fn adjustExternalMemory(_: auto, delta: i64): i64;
    fn getHeapStatistics(): NanHeapStatistics;
    fn runGcCycle(_: auto, gc_type: u32, flags: u32): usize;
    fn lowMemoryNotification(_: auto);
    fn idleNotification(_: auto, idle_ms: i32): bool;
}

import { NanMaybeLocal, NanValue } from "./value.cp";
import { nanToString } from "./converters.cp";
export class NanScriptOrigin {
    resource_name: &[]u8,
    line_offset: i32,
    column_offset: i32,
    is_shared_cross_origin: bool,
    script_id: i32,
    is_module: bool,
    is_wasm: bool,
    fn init(resource_name: &[]u8, line_offset: i32, col_offset: i32): NanScriptOrigin;
    fn moduleOrigin(resource_name: &[]u8): NanScriptOrigin;
}

export class NanCompiledScript {
    source: &[]u8,
    origin: NanScriptOrigin,
    compiled_ok: bool,
    run_count: u64,
    fn compile(source: &[]u8, origin: NanScriptOrigin): NanCompiledScript;
    fn run(_: auto): NanMaybeLocal;
}

export fn validateBracketBalance(src: &[]u8): bool;
export class NanJSON {
    max_depth: usize,
    fn init(): NanJSON;
    fn parse(json_str: &[]u8): NanMaybeLocal;
    fn stringify(allocator: std.mem.Allocator, val: NanValue): ![]u8;
}

import { NanMaybeLocal, NanValue } from "./value.cp";
export fn nanUndefined(): NanValue;
export fn nanNull(): NanValue;
export fn nanTrue(): NanValue;
export fn nanFalse(): NanValue;
export fn nanEmptyString(): NanValue;
export fn nanNewBool(v: bool): NanValue;
export fn nanNewInt32(v: i32): NanValue;
export fn nanNewUint32(v: u32): NanValue;
export fn nanNewNumber(v: f64): NanValue;
export fn nanNewString(s: &[]u8): NanMaybeLocal;
export fn nanNewStringN(s: &[]u8, length: usize): NanMaybeLocal;
export fn nanNewOneByteString(bytes: &[]u8): NanMaybeLocal;
export fn nanNewExternal(ptr: usize): NanValue;
export fn nanNewDate(epoch_ms: f64): NanMaybeLocal;
export fn nanNewRegExp(pattern: &[]u8): NanMaybeLocal;
export fn nanNewSymbol(desc: &[]u8, sym_id: u64): NanValue;
export fn nanNewObject(obj_id: u64): NanValue;
export fn nanNewArray(obj_id: u64, length: u32): NanValue;
export fn nanNewFunction(fn_id: u64, name: &[]u8): NanValue;
import { NanMaybeBool, NanMaybeLocal, NanValue } from "./value.cp";
import { NanObjectRecord, PROP_ATTR_NONE } from "./property_ops.cp";
export class NanObjectStore {
    objects: std.ArrayList(NanObjectRecord),
    next_obj_id: u64,
    next_sym_id: u64,
    fn init(): NanObjectStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn newObject(_: auto, allocator: std.mem.Allocator): !NanValue;
    fn newArray(_: auto, allocator: std.mem.Allocator, initial_len: usize): !NanValue;
    fn newSymbol(_: auto, desc: &[]u8): NanValue;
    fn findIndex(obj_id: u64): usize?;
    fn setPrototype(_: auto, obj_id: u64, proto_id: u64): bool;
    fn getPrototype(obj_id: u64): u64;
    fn setProp(_: auto, allocator: std.mem.Allocator, obj_id: u64, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProp(_: auto, allocator: std.mem.Allocator, obj_id: u64, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn getProp(obj_id: u64, key: &[]u8): NanMaybeLocal;
    fn hasProp(obj_id: u64, key: &[]u8): NanMaybeBool;
    fn deleteProp(_: auto, obj_id: u64, key: &[]u8): NanMaybeBool;
    fn setElement(_: auto, allocator: std.mem.Allocator, obj_id: u64, index: usize, val: NanValue): !NanMaybeBool;
    fn getElement(obj_id: u64, index: usize): NanMaybeLocal;
    fn arrayLength(obj_id: u64): usize;
    fn arrayPush(_: auto, allocator: std.mem.Allocator, obj_id: u64, val: NanValue): !usize;
    fn arrayPop(_: auto, obj_id: u64): NanValue;
    fn cloneObject(_: auto, allocator: std.mem.Allocator, src_id: u64): !NanValue?;
    fn isPrototypeOf(proto_id: u64, obj_id: u64): bool;
    fn assignObject(_: auto, allocator: std.mem.Allocator, dst_id: u64, src_id: u64): !usize;
    fn freezeObject(_: auto, obj_id: u64): bool;
    fn objectCount(): usize;
}

import { NanFunctionCallbackFn, NanFunctionCallbackInfo } from "./callbacks.cp";
import { NanValue } from "./value.cp";
export class NanInternalFieldStore {
    count: usize,
    fields: [MAX_INTERNAL_FIELDS]usize,
    fn init(count: usize): NanInternalFieldStore;
    fn set(_: auto, idx: usize, ptr: usize): bool;
    fn get(idx: usize): usize;
    fn internalFieldCount(): usize;
}

export class NanObjectWrap {
    obj_id: u64,
    native_ptr: usize,
    ref_count: u32,
    is_weak: bool,
    wrapped: bool,
    internal_fields: NanInternalFieldStore,
    fn init(native_ptr: usize): NanObjectWrap;
    fn wrap(_: auto, obj_id: u64);
    fn unwrap(): usize?;
    fn refObj(_: auto);
    fn unrefObj(_: auto);
    fn handle(): NanValue;
}

export class NanMethodEntry {
    name: &[]u8,
    callback: NanFunctionCallbackFn,
}

export class NanAccessorEntry {
    name: &[]u8,
    readable: bool,
    writable: bool,
    enumerable: bool,
    configurable: bool,
}

export class NanFunctionTemplate {
    class_name: &[]u8,
    constructor_cb: NanFunctionCallbackFn?,
    internal_field_count: usize,
    prototype_methods: std.ArrayList(NanMethodEntry),
    static_methods: std.ArrayList(NanMethodEntry),
    accessors: std.ArrayList(NanAccessorEntry),
    fn init(class_name: &[]u8, ctor: NanFunctionCallbackFn?): NanFunctionTemplate;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setInternalFieldCount(_: auto, count: usize);
    fn setPrototypeMethod(_: auto, allocator: std.mem.Allocator, name: &[]u8, cb: NanFunctionCallbackFn): !void;
    fn setStaticMethod(_: auto, allocator: std.mem.Allocator, name: &[]u8, cb: NanFunctionCallbackFn): !void;
    fn setAccessor(_: auto, allocator: std.mem.Allocator, name: &[]u8, writable: bool): !void;
    fn findPrototypeMethod(name: &[]u8): NanFunctionCallbackFn?;
    fn findStaticMethod(name: &[]u8): NanFunctionCallbackFn?;
    fn invokePrototypeMethod(name: &[]u8, this_val: NanValue, args: &[]NanValue): NanValue?;
    fn hasInstance(val: NanValue): bool;
}

import { NanValue } from "./value.cp";
export enum NanWeakCallbackType {
    parameter,
    internal_fields,
    finalizer
}

export class NanWeakCallbackInfo {
    slot_id: u64,
    parameter: usize,
    internal_field_0: usize,
    internal_field_1: usize,
    callback_type: NanWeakCallbackType,
    second_pass_scheduled: bool,
    fn init(slot_id: u64, param: usize, kind: NanWeakCallbackType): NanWeakCallbackInfo;
    fn getParameter(): usize;
    fn getInternalField(idx: usize): usize;
    fn setSecondPassCallback(_: auto);
}

export class NanPersistent {
    slot_id: u64,
    is_weak: bool,
    independent: bool,
    value: NanValue,
    weak_param: usize,
    weak_type: NanWeakCallbackType,
    fn empty(): NanPersistent;
    fn init(slot_id: u64, val: NanValue): NanPersistent;
    fn isEmpty(): bool;
    fn isNearDeath(): bool;
    fn reset(_: auto);
    fn resetWith(_: auto, slot_id: u64, val: NanValue);
    fn setWeak(_: auto, param: usize, kind: NanWeakCallbackType);
    fn clearWeak(_: auto): usize;
    fn markIndependent(_: auto);
    fn isIndependent(): bool;
    fn toLocal(): NanValue?;
    fn eql(other: NanPersistent): bool;
}

export class NanGlobal {
    inner: NanPersistent,
    fn empty(): NanGlobal;
    fn fromPersistent(p: NanPersistent): NanGlobal;
    fn isEmpty(): bool;
    fn reset(_: auto);
    fn pass(_: auto): NanGlobal;
    fn toLocal(): NanValue?;
}

export class PersistentSlot {
    id: u64,
    alive: bool,
    is_weak: bool,
    value: NanValue,
    weak_param: usize,
    weak_type: NanWeakCallbackType,
    finalizer_invoked: bool,
}

export class NanPersistentTable {
    slots: std.ArrayList(PersistentSlot),
    next_id: u64,
    weak_sweeps: u64,
    fn init(): NanPersistentTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn create(_: auto, allocator: std.mem.Allocator, val: NanValue): !NanPersistent;
    fn markWeak(_: auto, handle: &mut NanPersistent, param: usize, kind: NanWeakCallbackType): bool;
    fn dispose(_: auto, handle: &mut NanPersistent): bool;
    fn activeCount(): usize;
    fn weakCount(): usize;
    fn sweepWeak(_: auto, cb: &(&mut NanWeakCallbackInfo) => void): usize;
}

import { NanCallback } from "./callbacks.cp";
import { NanValue } from "./value.cp";
export class NanProgressBatch {
    seq: u64,
    data: []u8,
}

export class NanAsyncProgressQueueWorker {
    queue: std.ArrayList(NanProgressBatch),
    next_seq: u64,
    max_queue_depth: usize,
    dropped_count: u64,
    delivered_count: u64,
    cancelled: bool,
    completed: bool,
    error_message: &[]u8,
    progress_cb: NanCallback,
    done_cb: NanCallback,
    fn init(max_depth: usize, progress_cb: NanCallback, done_cb: NanCallback): NanAsyncProgressQueueWorker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn send(_: auto, allocator: std.mem.Allocator, payload: &[]u8): !bool;
    fn flushProgress(_: auto, allocator: std.mem.Allocator): usize;
    fn cancel(_: auto);
    fn finish(_: auto, allocator: std.mem.Allocator, result: NanValue): NanValue?;
    fn pendingCount(): usize;
}

import { NanMaybeBool, NanMaybeLocal, NanValue } from "./value.cp";
export class NanPropertyEntry {
    key: &[]u8,
    value: NanValue,
    attributes: u8,
    is_private: bool,
    fn isReadOnly(): bool;
    fn isEnumerable(): bool;
    fn isConfigurable(): bool;
}

export class NanObjectRecord {
    id: u64,
    prototype_id: u64,
    props: std.ArrayList(NanPropertyEntry),
    elements: std.ArrayList(NanValue),
    frozen: bool,
    sealed: bool,
    fn init(id: u64): NanObjectRecord;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineOwnProperty(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSet(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn get(key: &[]u8): NanMaybeLocal;
    fn hasOwnProperty(key: &[]u8): NanMaybeBool;
    fn deleteProp(_: auto, key: &[]u8): NanMaybeBool;
    fn setPrivate(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getPrivate(key: &[]u8): NanMaybeLocal;
    fn deletePrivate(_: auto, key: &[]u8): NanMaybeBool;
    fn setIndex(_: auto, allocator: std.mem.Allocator, idx: usize, val: NanValue): !NanMaybeBool;
    fn getIndex(idx: usize): NanMaybeLocal;
    fn getOwnPropertyNames(allocator: std.mem.Allocator): ![]&[]u8;
    fn freeze(_: auto);
    fn seal(_: auto);
}

import { NanEncoding, nanDecode, nanDecodeBytesLength, nanEncode } from "./buffer_typedarray.cp";
import { utf8ToUtf16Length } from "./utf8_strings.cp";
export fn stringBytesStorageSize(s: &[]u8, enc: NanEncoding): usize;
export fn stringBytesSize(s: &[]u8, enc: NanEncoding): usize;
export fn stringBytesWrite(allocator: std.mem.Allocator, dst: []u8, s: &[]u8, enc: NanEncoding): !usize;
export fn stringBytesEncode(allocator: std.mem.Allocator, raw: &[]u8, enc: NanEncoding): ![]u8;
export fn isValidHexString(s: &[]u8): bool;
export fn isValidBase64String(s: &[]u8): bool;
export fn parseEncodingName(name: &[]u8): NanEncoding?;
export fn encodingName(enc: NanEncoding): &[]u8;
import { NanTypedArrayKind, typedArrayElementSize } from "./buffer_typedarray.cp";
export class NanArrayBuffer {
    bytes: []u8,
    detached: bool,
    shared: bool,
    fn alloc(allocator: std.mem.Allocator, byte_length: usize): !NanArrayBuffer;
    fn allocShared(allocator: std.mem.Allocator, byte_length: usize): !NanArrayBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn byteLength(): usize;
    fn isDetached(): bool;
    fn detach(_: auto, allocator: std.mem.Allocator);
}

export class NanDataView {
    buf: []u8,
    byte_offset: usize,
    byte_length: usize,
    fn init(ab: &mut NanArrayBuffer, offset: usize, length: usize): NanDataView;
    fn getInt8(off: usize): i8?;
    fn setInt8(_: auto, off: usize, v: i8): bool;
    fn getUint8(off: usize): u8?;
    fn setUint8(_: auto, off: usize, v: u8): bool;
    fn getInt16(off: usize, little_endian: bool): i16?;
    fn setInt16(_: auto, off: usize, v: i16, little_endian: bool): bool;
    fn getUint16(off: usize, little_endian: bool): u16?;
    fn setUint16(_: auto, off: usize, v: u16, little_endian: bool): bool;
    fn getInt32(off: usize, little_endian: bool): i32?;
    fn setInt32(_: auto, off: usize, v: i32, little_endian: bool): bool;
    fn getUint32(off: usize, little_endian: bool): u32?;
    fn setUint32(_: auto, off: usize, v: u32, little_endian: bool): bool;
    fn getFloat32(off: usize, little_endian: bool): f32?;
    fn setFloat32(_: auto, off: usize, v: f32, little_endian: bool): bool;
    fn getBigInt64(off: usize, little_endian: bool): i64?;
    fn setBigInt64(_: auto, off: usize, v: i64, little_endian: bool): bool;
    fn getBigUint64(off: usize, little_endian: bool): u64?;
    fn setBigUint64(_: auto, off: usize, v: u64, little_endian: bool): bool;
    fn getFloat64(off: usize, little_endian: bool): f64?;
    fn setFloat64(_: auto, off: usize, v: f64, little_endian: bool): bool;
}

export fn clampUint8(v: i64): u8;
export fn typedArrayElemCount(kind: NanTypedArrayKind, byte_len: usize): usize;
import { NanValue } from "./value.cp";
import { nanToString } from "./converters.cp";
export class NanUtf8String {
    buf: []u8,
    len: usize,
    fn fromValue(allocator: std.mem.Allocator, val: NanValue): !NanUtf8String;
    fn fromSlice(allocator: std.mem.Allocator, s: &[]u8): !NanUtf8String;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn asSlice(): &[]u8;
    fn length(): usize;
}

export class NanUtf16String {
    units: []u16,
    fn fromUtf8(allocator: std.mem.Allocator, utf8: &[]u8): !NanUtf16String;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn length(): usize;
    fn toUtf8(allocator: std.mem.Allocator): ![]u8;
}

export fn latin1ToUtf8(allocator: std.mem.Allocator, latin1: &[]u8): ![]u8;
export fn utf8ToUtf16Length(utf8: &[]u8): usize;
export class NanTimerEntry {
    id: u64,
    fire_at_ms: u64,
    repeat_ms: u64,
    callback: NanTimerCallbackFn,
    user_data: usize,
    active: bool,
    refed: bool,
    fire_count: u64,
}

export class NanAsyncHandle {
    id: u64,
    pending_signals: u64,
    closed: bool,
    refed: bool,
    fn init(id: u64): NanAsyncHandle;
    fn send(_: auto): bool;
    fn consume(_: auto): u64;
    fn close(_: auto);
}

export class NanEventLoop {
    now_ms: u64,
    timers: std.ArrayList(NanTimerEntry),
    async_handles: std.ArrayList(NanAsyncHandle),
    next_id: u64,
    ticks: u64,
    fn init(): NanEventLoop;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setTimeout(_: auto, allocator: std.mem.Allocator, delay_ms: u64, cb: NanTimerCallbackFn, user_data: usize): !u64;
    fn setInterval(_: auto, allocator: std.mem.Allocator, interval_ms: u64, cb: NanTimerCallbackFn, user_data: usize): !u64;
    fn stopTimer(_: auto, id: u64): bool;
    fn createAsyncHandle(_: auto, allocator: std.mem.Allocator): !u64;
    fn signalAsync(_: auto, id: u64): bool;
    fn advanceAndRun(_: auto, delta_ms: u64): usize;
    fn activeRefCount(): usize;
}

export class NodeAbiRecord {
    module_version: u32,
    node_release: &[]u8,
    v8_version: &[]u8,
    has_maybe_api: bool,
    has_context_aware: bool,
    has_private_props: bool,
    has_async_hooks: bool,
    has_bigint: bool,
    has_backing_store: bool,
    fn isModernV8(): bool;
    fn supportsWorkerThreads(): bool;
    fn requiresExplicitContext(): bool;
    fn usesNewBufferBackingStore(): bool;
}

export fn lookupNodeAbi(abi: u32): NodeAbiRecord?;
export fn latestSupportedNodeAbi(): NodeAbiRecord;
export fn abiRequiresMaybeLocal(abi: u32): bool;
export fn abiSupportsGlobalMove(abi: u32): bool;
export fn abiDeprecatedForceSet(abi: u32): bool;
export fn abiPrefersAsyncResource(abi: u32): bool;
export fn abiUsesBackingStore(abi: u32): bool;
export fn abiScriptOriginRequiresIsolate(abi: u32): bool;
export class SemverTriple {
    major: u32,
    minor: u32,
    patch: u32,
    fn isAtLeast(maj: u32, min: u32, pat: u32): bool;
}

export fn parseV8Version(s: &[]u8): SemverTriple?;
export fn nanCompatLayerName(abi: u32): &[]u8;
export fn countAbisSince(min_abi: u32): usize;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_102 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_102;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_102(abi: u32): bool;
export fn coerceI32OrDefault_v8_102(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_102(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_102(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_102(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_108 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_108;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_108(abi: u32): bool;
export fn coerceI32OrDefault_v8_108(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_108(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_108(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_108(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_115 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_115;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_115(abi: u32): bool;
export fn validateValue_v8_115(v: NanValue): bool;
export fn coerceI32OrDefault_v8_115(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_115(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_115(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_115(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_12 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_12;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_12(abi: u32): bool;
export fn validateValue_v8_12(v: NanValue): bool;
export fn coerceI32OrDefault_v8_12(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_12(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_12(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_12(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_127 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_127;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_127(abi: u32): bool;
export fn coerceI32OrDefault_v8_127(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_127(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_127(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_127(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_131 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_131;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_131(abi: u32): bool;
export fn coerceI32OrDefault_v8_131(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_131(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_131(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_131(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_137 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_137;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_137(abi: u32): bool;
export fn coerceI32OrDefault_v8_137(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_137(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_137(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_137(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_43 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_43;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_43(abi: u32): bool;
export fn validateValue_v8_43(v: NanValue): bool;
export fn coerceI32OrDefault_v8_43(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_43(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_43(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_43(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_46 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_46;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_46(abi: u32): bool;
export fn coerceI32OrDefault_v8_46(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_46(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_46(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_46(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_51 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_51;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_51(abi: u32): bool;
export fn coerceI32OrDefault_v8_51(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_51(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_51(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_51(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_57 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_57;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_57(abi: u32): bool;
export fn validateValue_v8_57(v: NanValue): bool;
export fn coerceI32OrDefault_v8_57(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_57(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_57(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_57(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_64 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_64;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_64(abi: u32): bool;
export fn validateValue_v8_64(v: NanValue): bool;
export fn coerceI32OrDefault_v8_64(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_64(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_64(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_64(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_67 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_67;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_67(abi: u32): bool;
export fn coerceI32OrDefault_v8_67(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_67(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_67(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_67(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_79 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_79;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_79(abi: u32): bool;
export fn coerceI32OrDefault_v8_79(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_79(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_79(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_79(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_83 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_83;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_83(abi: u32): bool;
export fn coerceI32OrDefault_v8_83(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_83(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_83(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_83(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_v8_93 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_v8_93;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_v8_93(abi: u32): bool;
export fn validateValue_v8_93(v: NanValue): bool;
export fn coerceI32OrDefault_v8_93(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_v8_93(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_v8_93(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_v8_93(v: NanValue, fallback: bool): bool;
import { NanMaybeBool, NanMaybeF64, NanMaybeI32, NanMaybeI64, NanMaybeLocal, NanMaybeU32, NanValue } from "./value.cp";
import { nanEquals, nanStrictEquals, nanToBool, nanToInt32, nanToInteger, nanToNumber, nanToObject, nanToUint32 } from "./converters.cp";
import { NanObjectStore } from "./object_store.cp";
import { PROP_ATTR_NONE } from "./property_ops.cp";
export class NanAdapter_pre_12 {
    abi_version: u32,
    strict_maybe: bool,
    explicit_context: bool,
    uses_backing_store: bool,
    fn init(): NanAdapter_pre_12;
    fn toBool(v: NanValue): NanMaybeBool;
    fn toInt32(v: NanValue): NanMaybeI32;
    fn toUint32(v: NanValue): NanMaybeU32;
    fn toInteger(v: NanValue): NanMaybeI64;
    fn toNumber(v: NanValue): NanMaybeF64;
    fn toObject(v: NanValue): NanMaybeLocal;
    fn equals(a: NanValue, b: NanValue): NanMaybeBool;
    fn strictEquals(a: NanValue, b: NanValue): bool;
    fn newBool(v: bool): NanValue;
    fn newInt32(v: i32): NanValue;
    fn newUint32(v: u32): NanValue;
    fn newNumber(v: f64): NanValue;
    fn newString(s: &[]u8): NanMaybeLocal;
    fn newDate(ms: f64): NanMaybeLocal;
    fn setProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn defineProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue, attribs: u8): !NanMaybeBool;
    fn forceSetProperty(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, key: &[]u8, val: NanValue): !NanMaybeBool;
    fn getProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeLocal;
    fn hasProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn deleteProperty(store: &mut NanObjectStore, obj: NanValue, key: &[]u8): NanMaybeBool;
    fn setElement(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue, idx: usize, val: NanValue): !NanMaybeBool;
    fn getElement(store: &mut NanObjectStore, obj: NanValue, idx: usize): NanMaybeLocal;
    fn setPrototype(store: &mut NanObjectStore, obj: NanValue, proto: NanValue): bool;
    fn getPrototype(store: &mut NanObjectStore, obj: NanValue): u64;
    fn cloneObject(store: &mut NanObjectStore, allocator: std.mem.Allocator, obj: NanValue): !NanValue?;
    fn supportsFeature(feature_name: &[]u8): bool;
}

export fn isTier_pre_12(abi: u32): bool;
export fn validateValue_pre_12(v: NanValue): bool;
export fn coerceI32OrDefault_pre_12(v: NanValue, fallback: i32): i32;
export fn coerceU32OrDefault_pre_12(v: NanValue, fallback: u32): u32;
export fn coerceF64OrDefault_pre_12(v: NanValue, fallback: f64): f64;
export fn coerceBoolOrDefault_pre_12(v: NanValue, fallback: bool): bool;
export enum NanValueKind {
    undefined_val,
    null_val,
    boolean_val,
    int32_val,
    uint32_val,
    number_val,
    string_val,
    object_val,
    array_val,
    function_val,
    buffer_val,
    date_val,
    regexp_val,
    symbol_val,
    external_val,
    error_val
}

export class NanValue {
    kind: NanValueKind,
    bool_val: bool,
    i32_val: i32,
    u32_val: u32,
    f64_val: f64,
    str_val: &[]u8,
    obj_id: u64,
    ext_ptr: usize,
    fn undefinedVal(): NanValue;
    fn nullVal(): NanValue;
    fn fromBool(v: bool): NanValue;
    fn fromInt32(v: i32): NanValue;
    fn fromUint32(v: u32): NanValue;
    fn fromNumber(v: f64): NanValue;
    fn fromString(s: &[]u8): NanValue;
    fn fromObjectId(id: u64, kind: NanValueKind): NanValue;
    fn fromExternal(ptr: usize): NanValue;
    fn fromDate(epoch_ms: f64): NanValue;
    fn fromSymbol(desc: &[]u8, sym_id: u64): NanValue;
    fn isUndefined(): bool;
    fn isNull(): bool;
    fn isNullOrUndefined(): bool;
    fn isBoolean(): bool;
    fn isInt32(): bool;
    fn isUint32(): bool;
    fn isNumber(): bool;
    fn isString(): bool;
    fn isObject(): bool;
    fn isArray(): bool;
    fn isFunction(): bool;
    fn isBuffer(): bool;
    fn isDate(): bool;
    fn isRegExp(): bool;
    fn isSymbol(): bool;
    fn isExternal(): bool;
    fn isError(): bool;
    fn typeOf(): &[]u8;
}

export class NanMaybeLocal {
    has_value: bool,
    value: NanValue,
    fn empty(): NanMaybeLocal;
    fn of(val: NanValue): NanMaybeLocal;
    fn isEmpty(): bool;
    fn toLocal(): NanValue?;
    fn toLocalChecked(): !NanValue;
    fn fromMaybe(default_val: NanValue): NanValue;
}

export class NanMaybeBool {
    has_value: bool,
    value: bool,
    fn nothing(): NanMaybeBool;
    fn just(v: bool): NanMaybeBool;
    fn isNothing(): bool;
    fn isJust(): bool;
    fn fromJust(): !bool;
    fn fromMaybe(default_val: bool): bool;
}

export class NanMaybeI32 {
    has_value: bool,
    value: i32,
    fn nothing(): NanMaybeI32;
    fn just(v: i32): NanMaybeI32;
    fn isNothing(): bool;
    fn isJust(): bool;
    fn fromJust(): !i32;
    fn fromMaybe(default_val: i32): i32;
}

export class NanMaybeU32 {
    has_value: bool,
    value: u32,
    fn nothing(): NanMaybeU32;
    fn just(v: u32): NanMaybeU32;
    fn isNothing(): bool;
    fn isJust(): bool;
    fn fromJust(): !u32;
    fn fromMaybe(default_val: u32): u32;
}

export class NanMaybeI64 {
    has_value: bool,
    value: i64,
    fn nothing(): NanMaybeI64;
    fn just(v: i64): NanMaybeI64;
    fn isNothing(): bool;
    fn isJust(): bool;
    fn fromJust(): !i64;
    fn fromMaybe(default_val: i64): i64;
}

export class NanMaybeF64 {
    has_value: bool,
    value: f64,
    fn nothing(): NanMaybeF64;
    fn just(v: f64): NanMaybeF64;
    fn isNothing(): bool;
    fn isJust(): bool;
    fn fromJust(): !f64;
    fn fromMaybe(default_val: f64): f64;
}

export class NanHandleScope {
    depth: u32,
    handle_count: usize,
    closed: bool,
    fn enter(parent_depth: u32): NanHandleScope;
    fn track(_: auto, val: NanValue): NanValue;
    fn close(_: auto);
}

export class NanEscapableHandleScope {
    inner: NanHandleScope,
    escaped: bool,
    escaped_value: NanValue,
    fn enter(parent_depth: u32): NanEscapableHandleScope;
    fn escape(_: auto, val: NanValue): !NanValue;
    fn escapeMaybe(_: auto, maybe: NanMaybeLocal): !NanMaybeLocal;
}

import { NanPersistent, NanWeakCallbackFn, NanWeakCallbackInfo, NanWeakCallbackType } from "./persistent.cp";
export enum PersistentCopyPolicy {
    non_copyable,
    copyable
}

export class TwoPassWeakEntry {
    slot_id: u64,
    parameter: usize,
    pass1_cb: NanWeakCallbackFn,
    pass2_cb: NanWeakCallbackFn?,
    pass1_done: bool,
    pass2_done: bool,
}

export class NanWeakScheduler {
    entries: std.ArrayList(TwoPassWeakEntry),
    pass1_runs: u64,
    pass2_runs: u64,
    fn init(): NanWeakScheduler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, handle: NanPersistent, pass1: NanWeakCallbackFn, pass2: NanWeakCallbackFn?): !void;
    fn runPass1(_: auto): usize;
    fn runPass2(_: auto): usize;
    fn pendingCount(): usize;
}

export fn copyPersistent(src: NanPersistent, policy: PersistentCopyPolicy): NanPersistent?;
