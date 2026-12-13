// Type definitions for CP

export class Header {
    key: &[]u8,
    value: &[]u8,
}

export class QueryParam {
    key: &[]u8,
    value: &[]u8,
}

export class ServiceRegion {
    service: &[]u8,
    region: &[]u8,
}

export class SignOptions {
    method: &[]u8,
    url: &[]u8,
    headers: &[]Header,
    body: &[]u8,
    access_key_id: &[]u8,
    secret_access_key: &[]u8,
    session_token: (&[]u8)?,
    service: (&[]u8)?,
    region: (&[]u8)?,
    datetime: &[]u8,
    sign_query: bool,
    append_session_token: bool,
    all_headers: bool,
    single_encode: bool,
}

export class SignedRequest {
    alloc: std.mem.Allocator,
    method: []u8,
    url: []u8,
    headers: std.ArrayList(Header),
    authorization: ([]u8)?,
    signature: []u8,
    fn deinit(_: auto);
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export fn mapHostService(svc: &[]u8): &[]u8;
export fn isUnsignableHeader(lower: &[]u8): bool;
export fn hmacSha256(key: &[]u8, msg: &[]u8): [32]u8;
export fn sha256Hex(data: &[]u8): [64]u8;
export fn buf2hex(bytes: &[32]u8): [64]u8;
export fn isUnreserved(c: u8): bool;
export fn encodeRfc3986(alloc: std.mem.Allocator, input: &[]u8, keep_slash: bool): ![]u8;
export fn hexVal(c: u8): u8?;
export fn percentDecode(alloc: std.mem.Allocator, input: &[]u8, plus_as_space: bool): ![]u8;
export fn endsWithDashDigit(s: &[]u8): bool;
export fn guessServiceRegion(hostname: &[]u8, pathname: &[]u8, amz_target: (&[]u8)?): ServiceRegion;
export class ParsedUrl {
    scheme: &[]u8,
    host: &[]u8,
    hostname: &[]u8,
    pathname: &[]u8,
    query: &[]u8,
}

export fn parseUrl(raw: &[]u8): ParsedUrl;
export fn headerLess(_: void, a: Header, b: Header): bool;
export fn queryLess(_: void, a: QueryParam, b: QueryParam): bool;
export fn collapseSpaces(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export class AwsV4Signer {
    alloc: std.mem.Allocator,
    opts: SignOptions,
    cache: &mut std.StringHashMap([32]u8),
    fn init(alloc: std.mem.Allocator, opts: SignOptions, cache: &mut std.StringHashMap([32]u8)): AwsV4Signer;
    fn sign(): !SignedRequest;
}

export class AwsClient {
    alloc: std.mem.Allocator,
    access_key_id: &[]u8,
    secret_access_key: &[]u8,
    session_token: (&[]u8)?,
    service: (&[]u8)?,
    region: (&[]u8)?,
    cache: std.StringHashMap([32]u8),
    fn init(alloc: std.mem.Allocator, access_key_id: &[]u8, secret_access_key: &[]u8, service: (&[]u8)?, region: (&[]u8)?): AwsClient;
    fn deinit(_: auto);
    fn sign(_: auto, url: &[]u8, method: &[]u8, headers: &[]Header, body: &[]u8, datetime: &[]u8, sign_query: bool): !SignedRequest;
}

