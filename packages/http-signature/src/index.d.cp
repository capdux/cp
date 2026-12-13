// Type definitions for CP

export enum HashAlgo {
    sha1,
    sha256,
    sha512
}

export enum KeyAlgo {
    hmac,
    rsa,
    dsa,
    ecdsa,
    ed25519
}

export class AlgorithmSpec {
    key_algo: KeyAlgo,
    hash_algo: HashAlgo,
    fn formatLower(alloc: std.mem.Allocator): ![]u8;
    fn formatUpper(alloc: std.mem.Allocator): ![]u8;
}

export error HttpSignatureError { InvalidAlgorithm, ExpiredRequest, InvalidHeader, InvalidParams, MissingHeader, StrictParsing, MissingKey, EmptyHeaders, UnsupportedAlgorithm, InvalidBase64, InvalidDate }

export fn isHashAlgo(name: &[]u8): bool;
export fn isPkAlgo(name: &[]u8): bool;
export fn validateAlgorithm(algorithm: &[]u8): AlgorithmSpec ! HttpSignatureError;
export class HeaderEntry {
    name: []u8,
    value: []u8,
}

export class HttpRequest {
    method: &[]u8,
    url: &[]u8,
    http_version: &[]u8,
    headers: std.ArrayListUnmanaged(HeaderEntry),
    fn init(method: &[]u8, url: &[]u8): HttpRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn hasHeader(name: &[]u8): bool;
    fn setHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
}

export fn formatRfc1123(alloc: std.mem.Allocator, epoch_sec: i64): ![]u8;
export fn parseRfc1123(date_str: &[]u8): i64?;
export fn sshKeyFingerprint(alloc: std.mem.Allocator, ssh_key_blob: &[]u8, use_sha256: bool): ![]u8;
export class ParseOptions {
    clock_skew: i64,
    now_sec: i64?,
    headers: (&[]&[]u8)?,
    algorithms: (&[]&[]u8)?,
    authorization_header_name: (&[]u8)?,
    strict: bool,
}

export class SignatureParams {
    key_id: []u8,
    algorithm: []u8,
    signature: []u8,
    opaque_val: ([]u8)?,
    created: i64?,
    expires: i64?,
    headers: [][]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParsedSignature {
    scheme: []u8,
    key_id: []u8,
    algorithm: []u8,
    opaque_val: ([]u8)?,
    params: SignatureParams,
    signing_string: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseRequest(alloc: std.mem.Allocator, request: &HttpRequest, opts: ParseOptions): !ParsedSignature;
export class AuthzParams {
    key_id: (&[]u8)?,
    algorithm: (&[]u8)?,
    created: i64?,
    expires: i64?,
    opaque_val: (&[]u8)?,
    headers: (&[]u8)?,
    signature: (&[]u8)?,
}

export fn formatAuthz(alloc: std.mem.Allocator, initial_prefix: &[]u8, params: AuthzParams): ![]u8;
export fn signHmacBase64(alloc: std.mem.Allocator, hash_algo: HashAlgo, secret: &[]u8, data: &[]u8): ![]u8;
export class SignerOptions {
    key_id: &[]u8,
    key: &[]u8,
    algorithm: &[]u8,
    opaque_val: (&[]u8)?,
}

export class RequestSigner {
    alg: AlgorithmSpec,
    key_id: []u8,
    key: []u8,
    opaque_val: ([]u8)?,
    headers: std.ArrayListUnmanaged([]u8),
    lines: std.ArrayListUnmanaged([]u8),
    created: i64?,
    expires: i64?,
    fn init(alloc: std.mem.Allocator, opts: SignerOptions): !RequestSigner;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeHeader(_: auto, alloc: std.mem.Allocator, header: &[]u8, value: &[]u8): !void;
    fn writeDateHeader(_: auto, alloc: std.mem.Allocator, epoch_sec: i64): ![]u8;
    fn writeTarget(_: auto, alloc: std.mem.Allocator, method: &[]u8, path: &[]u8): !void;
    fn buildSigningString(alloc: std.mem.Allocator): ![]u8;
    fn sign(alloc: std.mem.Allocator): ![]u8;
}

export fn createSigner(alloc: std.mem.Allocator, opts: SignerOptions): !RequestSigner;
export class SignOptions {
    key_id: &[]u8,
    key: &[]u8,
    algorithm: &[]u8,
    opaque_val: (&[]u8)?,
    headers: (&[]&[]u8)?,
    http_version: &[]u8,
    authorization_header_name: (&[]u8)?,
    strict: bool,
    expires_in: i64,
    now_sec: i64?,
}

export fn signRequest(alloc: std.mem.Allocator, request: &mut HttpRequest, opts: SignOptions): ![]u8;
export fn verifyHMAC(alloc: std.mem.Allocator, parsed: &ParsedSignature, secret: &[]u8): !bool;
export fn verifySignature(alloc: std.mem.Allocator, parsed: &ParsedSignature, pubkey_bytes: &[]u8): !bool;
