# ofetch@1.5.1 (Agent Quickref)

> A better fetch API with automatic JSON parsing, baseURL/query resolution, hooks, and retries | License: MIT
> Import: `import { ... } from "ofetch";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ResponseType`

## Functions
- `export fn mergeHeaders(allocator: std.mem.Allocator, input: &[]HeaderEntry, defaults: &[]HeaderEntry): !HeadersMap;`
- `export fn isPayloadMethod(method: &[]u8): bool;`
- `export fn isRetryStatusCode(code: u16, custom: (&[]u16)?): bool;`
- `export fn isNullBodyStatus(code: u16): bool;`
- `export fn isJsonContentType(ct: &[]u8): bool;`
- `export fn detectResponseType(raw_content_type: &[]u8): ResponseType;`
- `export fn withBaseUrl(allocator: std.mem.Allocator, request_url: &[]u8, base_url: &[]u8): ![]u8;`
- `export fn withQueryParams(allocator: std.mem.Allocator, url: &[]u8, params: &[]QueryEntry): ![]u8;`
- `export fn appendUrlEncoded(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, s: &[]u8): !void;`
- `export fn createFetchError(allocator: std.mem.Allocator, method: &[]u8, url: &[]u8, response: FetchResponse?, err_msg: (&[]u8)?): !FetchErrorInfo;`
- `export fn defaultUnsupportedTransport(_: std.mem.Allocator, _: &[]u8, _: &[]u8, _: &mut HeadersMap, _: (&[]u8)?): TransportResult;`
- `export fn createFetch(transport: TransportFn, defaults: FetchOptions): OFetch;`
