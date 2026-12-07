// Type definitions for CP

import { JsonValue, JsonTag, JsonField, JsonParser } from "cap:json";
import { bytesEq } from "cap:bin";
export enum ValueKind {
    Null,
    Undefined,
    Bool,
    Number,
    String,
    Array,
    Object,
    Date,
    RegExp,
    ArrayBuffer,
    DataView,
    Blob,
    Map,
    Set,
    Opaque
}

export class PropertyDescriptor {
    key: &[]u8,
    value: &mut CopyValue,
    writable: bool,
    enumerable: bool,
    configurable: bool,
    is_symbol: bool,
}

export class MapEntry {
    key: &mut CopyValue,
    value: &mut CopyValue,
}

export class RegExpData {
    source: &[]u8,
    flags: &[]u8,
    last_index: usize,
}

export class BufferData {
    bytes: []u8,
    resizable: bool,
    max_byte_length: usize,
}

export class DataViewData {
    buffer: &mut CopyValue,
    byte_offset: usize,
    byte_length: usize,
}

export class BlobData {
    bytes: []u8,
    mime_type: &[]u8,
}

export class CopyValue {
    kind: ValueKind,
    bool_val: bool,
    num_val: f64,
    str_val: []u8,
    arr_val: []&mut CopyValue,
    props: []PropertyDescriptor,
    date_ms: i64,
    regexp_val: RegExpData,
    buf_val: BufferData,
    view_val: DataViewData,
    blob_val: BlobData,
    map_val: []MapEntry,
    set_val: []&mut CopyValue,
    opaque_id: usize,
    fn makeNull(alloc: std.mem.Allocator): !&mut CopyValue;
    fn makeUndefined(alloc: std.mem.Allocator): !&mut CopyValue;
    fn makeBool(alloc: std.mem.Allocator, b: bool): !&mut CopyValue;
    fn makeNumber(alloc: std.mem.Allocator, n: f64): !&mut CopyValue;
    fn makeString(alloc: std.mem.Allocator, s: &[]u8): !&mut CopyValue;
    fn makeDate(alloc: std.mem.Allocator, ms: i64): !&mut CopyValue;
    fn makeRegExp(alloc: std.mem.Allocator, source: &[]u8, flags: &[]u8, last_index: usize): !&mut CopyValue;
    fn makeArrayBuffer(alloc: std.mem.Allocator, bytes: &[]u8, resizable: bool, max_len: usize): !&mut CopyValue;
    fn makeDataView(alloc: std.mem.Allocator, buffer: &mut CopyValue, offset: usize, length: usize): !&mut CopyValue;
    fn makeBlob(alloc: std.mem.Allocator, bytes: &[]u8, mime_type: &[]u8): !&mut CopyValue;
    fn makeOpaque(alloc: std.mem.Allocator, id: usize): !&mut CopyValue;
    fn getProp(key: &[]u8): (&mut CopyValue)?;
}

export class CacheEntry {
    src_addr: usize,
    dst: &mut CopyValue,
}

export class CopyCache {
    entries: std.ArrayList(CacheEntry),
    fn init(): CopyCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(src: &CopyValue): (&mut CopyValue)?;
    fn has(src: &CopyValue): bool;
    fn set(_: auto, alloc: std.mem.Allocator, src: &CopyValue, dst: &mut CopyValue): !void;
}

export class CopyOptions {
    strict: bool,
    max_depth: usize,
}

export class CopyState {
    alloc: std.mem.Allocator,
    cache: CopyCache,
    depth: usize,
    max_depth: usize,
    strict: bool,
}

export fn copyPropsList(src_props: &[]PropertyDescriptor, state: &mut CopyState): []PropertyDescriptor ! CopyError;
export fn copyArrayNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyObjectNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyArrayBufferNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyDataViewNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyBlobNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyDateNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyRegExpNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copyMapNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn copySetNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export fn isPrimitiveKind(k: ValueKind): bool;
export fn copyNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;
export class Copier {
    options: CopyOptions,
    fn copyValue(alloc: std.mem.Allocator, value: &CopyValue): &mut CopyValue ! CopyError;
}

export fn createCopier(options: CopyOptions): Copier;
export fn copy(alloc: std.mem.Allocator, value: &CopyValue): &mut CopyValue ! CopyError;
export fn copyStrict(alloc: std.mem.Allocator, value: &CopyValue): &mut CopyValue ! CopyError;
export fn fromJsonValue(alloc: std.mem.Allocator, jv: &JsonValue): !&mut CopyValue;
export fn copyJsonValue(alloc: std.mem.Allocator, jv: &JsonValue, opts: CopyOptions): !&mut CopyValue;
export fn copyJsonString(alloc: std.mem.Allocator, json_src: &[]u8, opts: CopyOptions): !&mut CopyValue;
export fn hasVisited(visited: &[]usize, addr: usize): bool;
export fn collectNodes(alloc: std.mem.Allocator, node: &mut CopyValue, visited: &mut std.ArrayList(usize), list: &mut std.ArrayList(*CopyValue)): !void;
export fn deinitCopyValue(alloc: std.mem.Allocator, root: &mut CopyValue);
