// Type definitions for CP

import { eqIgnoreCase, startsWith, trim } from "cap:ascii";
import { destr, DestrOptions, DestrValue } from "../../destr/src/index.cp";
import { hasProtocol, joinUrl } from "../../ufo/src/index.cp";
export enum ResponseType {
    auto,
    json,
    text,
    blob,
    array_buffer,
    stream
}

export class HeaderEntry {
    key: &[]u8,
    value: &[]u8,
}

export class QueryEntry {
    key: &[]u8,
    value: &[]u8,
}

export class HeadersMap {
    entries: std.ArrayList(HeaderEntry),
    fn init(): HeadersMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
    fn set(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn delete(_: auto, name: &[]u8): bool;
}

export fn mergeHeaders(allocator: std.mem.Allocator, input: &[]HeaderEntry, defaults: &[]HeaderEntry): !HeadersMap;
export fn isPayloadMethod(method: &[]u8): bool;
export fn isRetryStatusCode(code: u16, custom: (&[]u16)?): bool;
export fn isNullBodyStatus(code: u16): bool;
export fn isJsonContentType(ct: &[]u8): bool;
export fn detectResponseType(raw_content_type: &[]u8): ResponseType;
export fn withBaseUrl(allocator: std.mem.Allocator, request_url: &[]u8, base_url: &[]u8): ![]u8;
export fn withQueryParams(allocator: std.mem.Allocator, url: &[]u8, params: &[]QueryEntry): ![]u8;
export fn appendUrlEncoded(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, s: &[]u8): !void;
export class FetchResponse {
    status: u16,
    status_text: &[]u8,
    headers: HeadersMap,
    raw_body: (&[]u8)?,
    data_text: (&[]u8)?,
    parsed: DestrValue?,
    response_type: ResponseType,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FetchErrorInfo {
    name: &[]u8,
    message: []u8,
    status: u16?,
    status_text: (&[]u8)?,
    request_url: &[]u8,
    request_method: &[]u8,
    cause: (&[]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn createFetchError(allocator: std.mem.Allocator, method: &[]u8, url: &[]u8, response: FetchResponse?, err_msg: (&[]u8)?): !FetchErrorInfo;
export class FetchContext {
    request_url: &[]u8,
    method: &[]u8,
    headers: &mut HeadersMap,
    body: (&[]u8)?,
    response: FetchResponse?,
    err_msg: (&[]u8)?,
    attempt: usize,
}

export class TransportResult {
    response: FetchResponse?,
    err_msg: (&[]u8)?,
    is_abort: bool,
}

export class FetchOptions {
    base_url: (&[]u8)?,
    method: (&[]u8)?,
    headers: &[]HeaderEntry,
    query: &[]QueryEntry,
    params: &[]QueryEntry,
    body: (&[]u8)?,
    body_is_json: bool,
    retry: usize?,
    retry_disabled: bool,
    retry_delay_ms: u64,
    retry_status_codes: (&[]u16)?,
    timeout_ms: u64?,
    response_type: ResponseType,
    ignore_response_error: bool,
    on_request: HookFn?,
    on_request_error: HookFn?,
    on_response: HookFn?,
    on_response_error: HookFn?,
}

export class FetchOutcome {
    response: FetchResponse?,
    fetch_error: FetchErrorInfo?,
    resolved_url: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isOk(): bool;
}

export fn defaultUnsupportedTransport(_: std.mem.Allocator, _: &[]u8, _: &[]u8, _: &mut HeadersMap, _: (&[]u8)?): TransportResult;
export class OFetch {
    transport: TransportFn,
    defaults: FetchOptions,
    fn init(transport: TransportFn, defaults: FetchOptions): OFetch;
    fn create(override_defaults: FetchOptions): OFetch;
    fn raw(allocator: std.mem.Allocator, request_url: &[]u8, opts: FetchOptions): !FetchOutcome;
}

export fn createFetch(transport: TransportFn, defaults: FetchOptions): OFetch;
