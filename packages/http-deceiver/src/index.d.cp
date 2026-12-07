// Type definitions for CP

import { eqIgnoreCase, isAlnum } from "cap:ascii";
export fn methodToCode(method: &[]u8): u8?;
export fn codeToMethod(code: u8): (&[]u8)?;
export class HeaderPair {
    name: &[]u8,
    value: &[]u8,
}

export class DeceiverOptions {
    is_client: bool,
    mode: ParserMode,
    chunked: bool,
}

export class RequestInfo {
    method: &[]u8,
    path: &[]u8,
    headers: &[]HeaderPair,
}

export class ResponseInfo {
    status: u16,
    reason: &[]u8,
    path: &[]u8,
    headers: &[]HeaderPair,
}

export class HeadersCompleteEvent {
    version_major: u8,
    version_minor: u8,
    method_code: u8?,
    method_name: &[]u8,
    url: &[]u8,
    status_code: u16,
    status_message: &[]u8,
    upgrade: bool,
    should_keep_alive: bool,
    header_count: usize,
}

export class HttpEvent {
    kind: HttpEventKind,
    headers_info: HeadersCompleteEvent,
    body_offset: usize,
    body_len: usize,
}

export fn isWordChar(c: u8): bool;
export fn containsUpgradeToken(val: &[]u8): bool;
export fn isUpgradeRequest(method: &[]u8, headers: &[]HeaderPair): bool;
export fn toHeaderList(allocator: std.mem.Allocator, headers: &[]HeaderPair): !&[]&[]u8;
export class Deceiver {
    allocator: std.mem.Allocator,
    options: DeceiverOptions,
    is_client: bool,
    skipping_execute: bool,
    active: bool,
    events_list: std.ArrayListUnmanaged(HttpEvent),
    body_buf: std.ArrayListUnmanaged(u8),
    wire_buf: std.ArrayListUnmanaged(u8),
    fn create(allocator: std.mem.Allocator, options: DeceiverOptions): Deceiver;
    fn emitRequest(_: auto, req: RequestInfo): !void;
    fn emitResponse(_: auto, res: ResponseInfo): !void;
    fn emitBody(_: auto, chunk: &[]u8): !void;
    fn emitEmpty(_: auto): !void;
    fn emitMessageComplete(_: auto): !void;
    fn execute(_: auto, data: &[]u8, start: usize, len: usize): !usize;
    fn finish(_: auto): !void;
    fn wireBytes(): &[]u8;
    fn bodyBytes(): &[]u8;
    fn events(): &[]HttpEvent;
    fn reset(_: auto);
    fn deinit(_: auto);
}

