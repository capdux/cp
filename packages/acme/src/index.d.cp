// Type definitions for CP

export error JwsError { OutOfMemory, InvalidKey, InvalidInput, EncodingFailed }

export fn base64UrlEncodeAlloc(alloc: std.mem.Allocator, data: &[]u8): []u8 ! JwsError;
export fn buildP256JwkJson(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair): []u8 ! JwsError;
export fn computeJwkThumbprint(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair): []u8 ! JwsError;
export fn computeKeyAuthorization(alloc: std.mem.Allocator, token: &[]u8, kp: EcdsaP256KeyPair): []u8 ! JwsError;
export fn computeDns01TxtValue(alloc: std.mem.Allocator, token: &[]u8, kp: EcdsaP256KeyPair): []u8 ! JwsError;
export fn signFlattenedJwsWithJwk(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair, url: &[]u8, nonce: &[]u8, payload_json: &[]u8): []u8 ! JwsError;
export fn signFlattenedJwsWithKid(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair, kid: &[]u8, url: &[]u8, nonce: &[]u8, payload_json: &[]u8): []u8 ! JwsError;
export fn verifyEs256JwsSignature(kp: EcdsaP256KeyPair, protected_b64: &[]u8, payload_b64: &[]u8, sig_raw: &[]u8): bool;
export error CsrError { OutOfMemory, EmptyDomains, InvalidDomain, TooManyDomains, SigningFailed }

export fn isValidAcmeDomain(domain: &[]u8): bool;
export fn buildP256CsrDer(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair, domains: &[]&[]u8): []u8 ! CsrError;
export fn encodePem(alloc: std.mem.Allocator, label: &[]u8, der: &[]u8): []u8 ! CsrError;
export fn buildP256PrivateKeyPem(alloc: std.mem.Allocator, kp: EcdsaP256KeyPair): []u8 ! CsrError;
export error AcmeError { OutOfMemory, InvalidDomain, InvalidToken, InvalidResponse, MissingNonce, BadNonceExhausted, ChallengeFailed, OrderInvalid, Timeout, TransportFailed, PemParseFailed, TooManyDomains }

export enum AcmeOrderStatus {
    Pending,
    Ready,
    Processing,
    Valid,
    Invalid
}

export fn parseOrderStatus(s: &[]u8): AcmeOrderStatus?;
export fn orderStatusName(status: AcmeOrderStatus): &[]u8;
export enum AcmeAuthzStatus {
    Pending,
    Valid,
    Invalid,
    Deactivated,
    Expired,
    Revoked
}

export fn parseAuthzStatus(s: &[]u8): AcmeAuthzStatus?;
export fn authzStatusName(status: AcmeAuthzStatus): &[]u8;
export enum AcmeChallengeType {
    Http01,
    Dns01,
    TlsAlpn01
}

export fn challengeTypeName(kind: AcmeChallengeType): &[]u8;
export fn parseChallengeType(s: &[]u8): AcmeChallengeType?;
export fn extractJsonStringAlloc(alloc: std.mem.Allocator, json: &[]u8, key: &[]u8): ([]u8)? ! AcmeError;
export fn extractJsonStringArrayAlloc(alloc: std.mem.Allocator, json: &[]u8, key: &[]u8): [][]u8 ! AcmeError;
export fn isBadNonceErrorJson(json: &[]u8): bool;
export class AcmeDirectory {
    new_nonce: []u8,
    new_account: []u8,
    new_order: []u8,
    revoke_cert: []u8,
    key_change: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseDirectoryJson(alloc: std.mem.Allocator, json: &[]u8): AcmeDirectory ! AcmeError;
}

export fn parseDirectoryJson(alloc: std.mem.Allocator, json: &[]u8): AcmeDirectory ! AcmeError;
export class AcmeChallengeSpec {
    kind: AcmeChallengeType,
    url: []u8,
    token: []u8,
    status: AcmeAuthzStatus,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AcmeOrderResponse {
    status: AcmeOrderStatus,
    order_url: []u8,
    finalize_url: []u8,
    certificate_url: []u8,
    authz_urls: [][]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseJson(alloc: std.mem.Allocator, json: &[]u8, order_url: &[]u8): AcmeOrderResponse ! AcmeError;
}

export fn parseOrderResponseJson(alloc: std.mem.Allocator, json: &[]u8, order_url: &[]u8): AcmeOrderResponse ! AcmeError;
export fn extractAuthzStatusFromJson(alloc: std.mem.Allocator, json: &[]u8): AcmeAuthzStatus ! AcmeError;
export fn extractChallengeFromAuthzJson(alloc: std.mem.Allocator, json: &[]u8, wanted_kind: AcmeChallengeType): AcmeChallengeSpec ! AcmeError;
export class CertBundle {
    domain: []u8,
    cert_pem: []u8,
    key_pem: []u8,
    issued_at_unix: u64,
    not_after_unix: u64,
    serial_hex: []u8,
    fn isDueForRenewal(now_unix: u64, renew_before_secs: u64): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RenewalPolicy {
    renew_before_secs: u64,
    max_retries: u32,
    initial_backoff_ms: u64,
    max_backoff_ms: u64,
    bad_nonce_max_retries: u32,
}

export fn isSafeChallengeToken(token: &[]u8): bool;
export fn extractHttp01TokenFromPath(request_path: &[]u8): (&[]u8)?;
export class Http01ChallengeStore {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(Http01Entry),
    fn init(alloc: std.mem.Allocator): Http01ChallengeStore;
    fn deinit(_: auto);
    fn put(_: auto, token: &[]u8, key_auth: &[]u8, expires_at_unix: u64): void ! AcmeError;
    fn lookup(token: &[]u8, now_unix: u64): (&[]u8)?;
    fn remove(_: auto, token: &[]u8);
    fn purgeExpired(_: auto, now_unix: u64): usize;
    fn count(): usize;
    fn handleHttpPath(path: &[]u8, now_unix: u64): (&[]u8)?;
}

export fn formatDns01RecordName(alloc: std.mem.Allocator, domain: &[]u8): []u8 ! AcmeError;
export class AcmeHttpResponse {
    status_code: u16,
    replay_nonce: []u8,
    location: []u8,
    body: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AcmeTransport {
    ctx: usize,
    head_fn: AcmeHeadFn,
    get_fn: AcmeGetFn,
    post_fn: AcmePostFn,
}

export class AcmeClient {
    alloc: std.mem.Allocator,
    directory_url: []u8,
    directory: AcmeDirectory?,
    account_key: EcdsaP256KeyPair,
    account_kid: []u8,
    nonce_pool: std.ArrayList([]u8),
    policy: RenewalPolicy,
    http01_store: Http01ChallengeStore,
    fn init(alloc: std.mem.Allocator, directory_url: &[]u8, account_key: EcdsaP256KeyPair, policy: RenewalPolicy): AcmeClient ! AcmeError;
    fn deinit(_: auto);
    fn stashNonce(_: auto, nonce: &[]u8);
    fn fetchDirectory(_: auto, transport: AcmeTransport): void ! AcmeError;
    fn popOrFetchNonce(_: auto, transport: AcmeTransport): []u8 ! AcmeError;
    fn postSignedJws(_: auto, transport: AcmeTransport, url: &[]u8, payload_json: &[]u8, use_jwk: bool): AcmeHttpResponse ! AcmeError;
    fn registerAccount(_: auto, transport: AcmeTransport, contact_email: &[]u8): &[]u8 ! AcmeError;
    fn issueCertificate(_: auto, transport: AcmeTransport, domains: &[]&[]u8, cert_key: EcdsaP256KeyPair, challenge_kind: AcmeChallengeType, now_unix: u64): CertBundle ! AcmeError;
}

export class RenewalDecision {
    should_renew: bool,
    remaining_secs: u64,
    next_retry_backoff_ms: u64,
}

export fn evaluateRenewal(bundle: CertBundle, policy: RenewalPolicy, now_unix: u64, consecutive_failures: u32): RenewalDecision;
