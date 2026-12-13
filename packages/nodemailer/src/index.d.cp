// Type definitions for CP

export fn detectExtension(mime_type: &[]u8): &[]u8;
export fn detectMimeType(filename: &[]u8): &[]u8;
export fn mimeTypeTableCount(): usize;
export fn lookupWellKnown(alloc: std.mem.Allocator, key: &[]u8): !WellKnownService?;
export fn wellKnownCount(): usize;
export fn classifySmtpReplyCode(code: u16): SmtpReplyClass;
export fn isSmtpSuccess(code: u16): bool;
export fn isSmtpTransientFailure(code: u16): bool;
export fn isSmtpPermanentFailure(code: u16): bool;
export fn smtpCodeDescription(code: u16): &[]u8;
export class NodemailerError {
    alloc: std.mem.Allocator,
    code: ErrorCode,
    message: []u8,
    response: ([]u8)?,
    responseCode: u16?,
    command: ([]u8)?,
    rejected: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, code: ErrorCode, message: &[]u8): !NodemailerError;
    fn withSmtpResponse(alloc: std.mem.Allocator, code: ErrorCode, message: &[]u8, command: &[]u8, response_code: u16, response: &[]u8): !NodemailerError;
    fn deinit(_: auto);
    fn addRejected(_: auto, addr: &[]u8): !void;
    fn isTemporary(): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export fn punycodeEncode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn punycodeDecode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn hasNonAscii(s: &[]u8): bool;
export fn punycodeToASCII(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn domainToASCII(alloc: std.mem.Allocator, domain: &[]u8): ![]u8;
export fn punycodeToUnicode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn domainToUnicode(alloc: std.mem.Allocator, domain: &[]u8): ![]u8;
export fn checkQpSafeByte(b: u8): bool;
export fn qpEncode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn qpWrap(alloc: std.mem.Allocator, encoded: &[]u8, max_line_len: usize): ![]u8;
export fn qpEncodeAndWrap(alloc: std.mem.Allocator, input: &[]u8, line_len: usize): ![]u8;
export fn qpDecode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn base64Encode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn base64Wrap(alloc: std.mem.Allocator, b64: &[]u8, line_len: usize): ![]u8;
export fn base64EncodeAndWrap(alloc: std.mem.Allocator, input: &[]u8, line_len: usize): ![]u8;
export fn base64Decode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn normalizeLineEndingsUnix(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn normalizeLineEndingsWindows(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn ensureTrailingNewline(alloc: std.mem.Allocator, input: &[]u8, use_crlf: bool): ![]u8;
export class Base64StreamEncoder {
    alloc: std.mem.Allocator,
    line_length: usize,
    pending: [3]u8,
    pending_len: usize,
    output: std.ArrayList(u8),
    current_line_len: usize,
    fn init(alloc: std.mem.Allocator, line_length: usize): Base64StreamEncoder;
    fn deinit(_: auto);
    fn write(_: auto, chunk: &[]u8): !void;
    fn finish(_: auto): !&[]u8;
    fn appendWrapped(_: auto, text: &[]u8): !void;
}

export fn tokenizeAddresses(alloc: std.mem.Allocator, input: &[]u8): !std.ArrayList(AddressToken);
export fn parseAddresses(alloc: std.mem.Allocator, input: &[]u8, flatten: bool): !std.ArrayList(ParsedAddress);
export fn formatAddress(alloc: std.mem.Allocator, name: &[]u8, address: &[]u8): ![]u8;
export fn validateEmailAddress(addr: &[]u8): bool;
export fn extractEmailDomain(addr: &[]u8): (&[]u8)?;
export fn isPlainText(input: &[]u8): bool;
export fn hasLongerLines(input: &[]u8, max_len: usize): bool;
export fn encodeMimeWord(alloc: std.mem.Allocator, input: &[]u8, encoding: MimeWordEncoding, max_len: usize): ![]u8;
export fn encodeMimeWords(alloc: std.mem.Allocator, input: &[]u8, encoding: MimeWordEncoding, max_len: usize): ![]u8;
export fn parseHeaderValue(alloc: std.mem.Allocator, raw: &[]u8): !ParsedHeaderValue;
export fn buildHeaderValue(alloc: std.mem.Allocator, value: &[]u8, params: &[]HeaderParam): ![]u8;
export fn foldHeaderLines(alloc: std.mem.Allocator, str: &[]u8, line_len: usize, after_space: bool): ![]u8;
export fn normalizeHeaderKey(alloc: std.mem.Allocator, key: &[]u8): ![]u8;
export fn generateBoundary(alloc: std.mem.Allocator, seed: u64): ![]u8;
export fn generateMessageId(alloc: std.mem.Allocator, domain: &[]u8, seed: u64): ![]u8;
export class MimeNode {
    alloc: std.mem.Allocator,
    content_type: []u8,
    filename: ([]u8)?,
    boundary: ([]u8)?,
    headers: std.ArrayList(MimeHeader),
    content: []u8,
    child_nodes: std.ArrayList(*MimeNode),
    is_multipart: bool,
    text_encoding: TransferEncoding?,
    date_header: ([]u8)?,
    boundary_seed: u64,
    fn init(alloc: std.mem.Allocator, content_type: &[]u8, filename: (&[]u8)?): !MimeNode;
    fn deinit(_: auto);
    fn createChild(_: auto, content_type: &[]u8, filename: (&[]u8)?): !&mut MimeNode;
    fn setHeader(_: auto, key: &[]u8, value: &[]u8): !void;
    fn addHeader(_: auto, key: &[]u8, value: &[]u8): !void;
    fn getHeader(key: &[]u8): (&[]u8)?;
    fn removeHeader(_: auto, key: &[]u8): bool;
    fn setContent(_: auto, data: &[]u8): !void;
    fn selectTransferEncoding(): TransferEncoding;
    fn getEnvelope(alloc: std.mem.Allocator): !MimeEnvelope;
    fn buildHeaders(alloc: std.mem.Allocator, is_root: bool): ![]u8;
    fn build(alloc: std.mem.Allocator): ![]u8;
    fn buildInternal(alloc: std.mem.Allocator, is_root: bool): ![]u8;
}

export fn parseDkimMessage(alloc: std.mem.Allocator, raw: &[]u8): !ParsedDkimMessage;
export fn canonicalizeHeaderRelaxed(alloc: std.mem.Allocator, raw_line: &[]u8): ![]u8;
export fn canonicalizeBodyRelaxed(alloc: std.mem.Allocator, body: &[]u8): ![]u8;
export fn computeDkimBodyHashSha256(alloc: std.mem.Allocator, body: &[]u8): ![]u8;
export class DkimSigner {
    alloc: std.mem.Allocator,
    keys: std.ArrayList(DkimKeyConfig),
    timestamp_sec: i64,
    fn init(alloc: std.mem.Allocator, timestamp_sec: i64): DkimSigner;
    fn deinit(_: auto);
    fn addKey(_: auto, key: DkimKeyConfig): !void;
    fn signMessage(raw_message: &[]u8): ![]u8;
}

export fn parseSmtpResponse(alloc: std.mem.Allocator, raw: &[]u8): !SmtpResponse;
export fn parseEhloCapabilities(resp: &SmtpResponse): SmtpCapabilities;
export fn buildAuthPlainCommand(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8): ![]u8;
export fn buildAuthXoauth2Command(alloc: std.mem.Allocator, user: &[]u8, access_token: &[]u8): ![]u8;
export fn buildAuthCramMd5Response(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8, b64_challenge: &[]u8): ![]u8;
export fn dotStuffSmtpData(alloc: std.mem.Allocator, raw_msg: &[]u8): ![]u8;
export fn extractServerMessageId(response: &[]u8): (&[]u8)?;
export fn buildHttpProxyConnectRequest(alloc: std.mem.Allocator, target_host: &[]u8, target_port: u16, proxy_auth: (&[]u8)?): ![]u8;
export class SmtpConnection {
    alloc: std.mem.Allocator,
    opts: SmtpConnectionOptions,
    state: SmtpState,
    secure_active: bool,
    capabilities: SmtpCapabilities,
    sent_commands: std.ArrayList([]u8),
    last_response_code: u16,
    authenticated_user: ([]u8)?,
    fn init(alloc: std.mem.Allocator, opts: SmtpConnectionOptions): SmtpConnection;
    fn deinit(_: auto);
    fn queueCommand(_: auto, cmd: &[]u8): !void;
    fn onServerGreeting(_: auto, raw_greeting: &[]u8): !void;
    fn onEhloResponse(_: auto, raw_ehlo: &[]u8): !void;
    fn onStartTlsComplete(_: auto): !void;
    fn loginPlain(_: auto, user: &[]u8, pass: &[]u8, server_reply: &[]u8): !void;
    fn sendTransaction(_: auto, mail_from: &[]u8, rcpt_to: &[]&[]u8, raw_message: &[]u8, final_reply: &[]u8): !SmtpSendResult;
    fn reset(_: auto): !void;
    fn quit(_: auto): !void;
    fn commandCount(): usize;
}

export class PoolResource {
    id: u64,
    conn: SmtpConnection,
    available: bool,
    closed: bool,
    messages_sent: usize,
    max_messages: usize,
    created_ms: i64,
    last_used_ms: i64,
    fn init(alloc: std.mem.Allocator, id: u64, opts: SmtpConnectionOptions, max_messages: usize, now_ms: i64): PoolResource;
    fn deinit(_: auto);
    fn isExhausted(): bool;
    fn acquire(_: auto, now_ms: i64): bool;
    fn release(_: auto, now_ms: i64);
    fn close(_: auto): !void;
}

export class PoolRateLimiter {
    rate_delta_ms: u64,
    rate_limit: usize,
    window_start_ms: i64,
    window_count: usize,
    fn init(rate_delta_ms: u64, rate_limit: usize): PoolRateLimiter;
    fn canSend(_: auto, now_ms: i64): bool;
    fn recordSend(_: auto, now_ms: i64);
    fn remainingInWindow(now_ms: i64): usize;
}

export class SmtpPool {
    alloc: std.mem.Allocator,
    opts: SmtpPoolOptions,
    resources: std.ArrayList(*PoolResource),
    queue: std.ArrayList(QueuedMailEntry),
    limiter: PoolRateLimiter,
    next_conn_id: u64,
    next_mail_id: u64,
    total_sent: u64,
    closed: bool,
    fn init(alloc: std.mem.Allocator, opts: SmtpPoolOptions): SmtpPool;
    fn deinit(_: auto);
    fn isIdle(): bool;
    fn enqueue(_: auto, sender: &[]u8, to: &[]&[]u8, raw_message: &[]u8, now_ms: i64): !u64;
    fn acquireResource(_: auto, now_ms: i64): !(&mut PoolResource)?;
    fn processNext(_: auto, now_ms: i64): !bool;
    fn activeConnections(): usize;
    fn pendingQueueSize(): usize;
    fn close(_: auto): !void;
}

export class SmtpTransport {
    alloc: std.mem.Allocator,
    name: &[]u8,
    version: &[]u8,
    host: []u8,
    port: u16,
    secure: bool,
    require_tls: bool,
    ignore_tls: bool,
    client_name: []u8,
    auth_user: ([]u8)?,
    auth_pass: ([]u8)?,
    sent_count: u64,
    closed: bool,
    fn init(alloc: std.mem.Allocator, opts: SmtpTransportOptions): !SmtpTransport;
    fn deinit(_: auto);
    fn buildConnectionOptions(): SmtpConnectionOptions;
    fn verify(): bool;
    fn sendRaw(_: auto, sender: &[]u8, to: &[]&[]u8, raw_message: &[]u8): !SmtpSendResult;
    fn close(_: auto);
}

export fn formatDsnMailFromParams(alloc: std.mem.Allocator, dsn: DsnOptions): ![]u8;
export class JsonTransport {
    alloc: std.mem.Allocator,
    name: &[]u8,
    version: &[]u8,
    skipEncoding: bool,
    fn init(alloc: std.mem.Allocator, skip_encoding: bool): JsonTransport;
    fn send(sender: &[]u8, to: &[]&[]u8, subject: &[]u8, text_body: &[]u8, message_id: &[]u8): !JsonTransportResult;
}

export class StreamTransport {
    alloc: std.mem.Allocator,
    name: &[]u8,
    version: &[]u8,
    buffer_mode: bool,
    newline: NewlineMode,
    fn init(alloc: std.mem.Allocator, buffer_mode: bool, newline: NewlineMode): StreamTransport;
    fn send(sender: &[]u8, message_id: &[]u8, raw_mime: &[]u8): !StreamTransportResult;
}

export class SendmailTransport {
    alloc: std.mem.Allocator,
    name: &[]u8,
    version: &[]u8,
    path: &[]u8,
    newline: NewlineMode,
    extra_args: &[]&[]u8,
    fn init(alloc: std.mem.Allocator, path: (&[]u8)?, newline: NewlineMode): SendmailTransport;
    fn hasInvalidRecipient(recipients: &[]&[]u8): bool;
    fn buildArgs(sender: &[]u8, recipients: &[]&[]u8): !std.ArrayList([]u8);
}

export class SesTransport {
    alloc: std.mem.Allocator,
    name: &[]u8,
    version: &[]u8,
    opts: SesOptions,
    sent_count: u64,
    fn init(alloc: std.mem.Allocator, opts: SesOptions): SesTransport;
    fn buildRawEmailRequest(_: auto, sender: &[]u8, to: &[]&[]u8, raw_mime: &[]u8): !SesRawEmailPayload;
}

export fn buildSaslXOAuth2Token(alloc: std.mem.Allocator, user: &[]u8, access_token: &[]u8): ![]u8;
export fn base64UrlEncode(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn buildRefreshFormBody(alloc: std.mem.Allocator, opts: XOAuth2Options): ![]u8;
export fn buildJwtClaimSetJson(alloc: std.mem.Allocator, iss: &[]u8, scope: &[]u8, aud: &[]u8, sub: &[]u8, iat_sec: i64, exp_sec: i64): ![]u8;
export class XOAuth2Client {
    alloc: std.mem.Allocator,
    opts: XOAuth2Options,
    access_token: ([]u8)?,
    expires_ms: i64,
    refresh_count: u64,
    fn init(alloc: std.mem.Allocator, opts: XOAuth2Options): !XOAuth2Client;
    fn deinit(_: auto);
    fn hasValidToken(now_ms: i64): bool;
    fn updateToken(_: auto, new_token: &[]u8, ttl_sec: u64, now_ms: i64): !void;
    fn getSaslToken(now_ms: i64): ![]u8;
    fn buildJwtAssertion(now_sec: i64): ![]u8;
}

export class CookieStore {
    alloc: std.mem.Allocator,
    cookies: std.ArrayList(StoredCookie),
    fn init(alloc: std.mem.Allocator): CookieStore;
    fn deinit(_: auto);
    fn setFromHeader(_: auto, header: &[]u8, default_domain: &[]u8, default_path: &[]u8, now_ms: i64): !void;
    fn getHeaderFor(_: auto, host: &[]u8, req_path: &[]u8, is_https: bool, now_ms: i64): ![]u8;
    fn count(): usize;
}

export fn buildHttpRequestWire(alloc: std.mem.Allocator, spec: FetchRequestSpec): ![]u8;
export fn isRedirectStatus(status: u16): bool;
export class MailComposer {
    alloc: std.mem.Allocator,
    mail: MailOptions,
    fn init(alloc: std.mem.Allocator, mail: MailOptions): MailComposer;
    fn compile(): !MimeNode;
    fn applyRootHeaders(root: &mut MimeNode): !void;
    fn buildMessage(alloc: std.mem.Allocator): ![]u8;
}

export class NodemailerLogger {
    level: LogLevel,
    entries_logged: u64,
    last_level: LogLevel,
    fn init(level: LogLevel): NodemailerLogger;
    fn log(_: auto, lvl: LogLevel, msg: &[]u8): bool;
}

export fn parseConnectionUrl(alloc: std.mem.Allocator, url: &[]u8): !ParsedSmtpUrl;
export fn parseDataUri(alloc: std.mem.Allocator, uri: &[]u8): !ParsedDataUri;
export fn formatRfc2822Date(alloc: std.mem.Allocator, epoch_sec: u64): ![]u8;
export fn trimAscii(s: &[]u8): &[]u8;
export class Mailer {
    alloc: std.mem.Allocator,
    backend: TransportBackend,
    defaults_sender: ([]u8)?,
    dkim: DkimSigner?,
    compile_plugins: u64,
    stream_plugins: u64,
    sent_messages: u64,
    closed: bool,
    fn initSmtp(alloc: std.mem.Allocator, opts: SmtpTransportOptions): !Mailer;
    fn initFromUrl(alloc: std.mem.Allocator, url: &[]u8): !Mailer;
    fn initJson(alloc: std.mem.Allocator): Mailer;
    fn initStream(alloc: std.mem.Allocator, newline: NewlineMode): Mailer;
    fn deinit(_: auto);
    fn setDefaultSender(_: auto, sender: &[]u8): !void;
    fn enableDkim(_: auto, key: DkimKeyConfig, timestamp_sec: i64): !void;
    fn usePlugin(_: auto, step: &[]u8);
    fn verify(): bool;
    fn sendMail(_: auto, opts_in: MailOptions): !SentMessageInfo;
    fn close(_: auto): !void;
}

export fn createTransport(alloc: std.mem.Allocator, opts: SmtpTransportOptions): !Mailer;
export fn createTestAccount(alloc: std.mem.Allocator, seed: u64): !TestAccount;
export fn getTestMessageUrl(alloc: std.mem.Allocator, response: &[]u8): !([]u8)?;
export fn lookupMimeByExtension(ext: &[]u8): (&[]u8)?;
export fn extensionTableCount(): usize;
export class AuthLoginMachine {
    alloc: std.mem.Allocator,
    user: []u8,
    pass: []u8,
    step: AuthLoginStep,
    fn init(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8): !AuthLoginMachine;
    fn deinit(_: auto);
    fn start(_: auto): ![]u8;
    fn onServerReply(_: auto, raw_reply: &[]u8): !([]u8)?;
}

export fn encodeXtext(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn buildRcptToWithDsn(alloc: std.mem.Allocator, recipient: &[]u8, notify: DsnNotifyFlags?, orcpt: (&[]u8)?): ![]u8;
export fn buildBdatCommand(alloc: std.mem.Allocator, chunk: &[]u8, is_last: bool): ![]u8;
export fn buildPipelinedTransaction(alloc: std.mem.Allocator, mail_from: &[]u8, recipients: &[]&[]u8, size_bytes: usize?): ![]u8;
export fn buildProxyV1Header(alloc: std.mem.Allocator, is_ipv6: bool, src_ip: &[]u8, dst_ip: &[]u8, src_port: u16, dst_port: u16): ![]u8;
export fn buildXClientCommand(alloc: std.mem.Allocator, params: XClientParams): ![]u8;
export fn buildNtlmType1Base64(alloc: std.mem.Allocator, domain: &[]u8, workstation: &[]u8): ![]u8;
export class LmtpStatusTracker {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(LmtpRecipientStatus),
    fn init(alloc: std.mem.Allocator): LmtpStatusTracker;
    fn deinit(_: auto);
    fn recordReply(_: auto, recipient: &[]u8, raw_reply: &[]u8): !void;
    fn acceptedCount(): usize;
    fn rejectedCount(): usize;
}

export class SmtpTranscript {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(TranscriptEntry),
    fn init(alloc: std.mem.Allocator): SmtpTranscript;
    fn deinit(_: auto);
    fn record(_: auto, dir: TranscriptDirection, line: &[]u8, ts_ms: i64): !void;
    fn formatText(alloc: std.mem.Allocator): ![]u8;
    fn count(): usize;
}

export fn decodeMimeWords(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn sanitizeFilename(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn buildRfc2231Continuation(alloc: std.mem.Allocator, param_name: &[]u8, value: &[]u8, max_chunk_len: usize): ![]u8;
export fn formatListHeaderEntry(alloc: std.mem.Allocator, url: &[]u8, comment: (&[]u8)?): ![]u8;
export fn parseRawMimePart(alloc: std.mem.Allocator, raw: &[]u8): !ParsedMimePart;
export fn extractBoundaryParam(content_type: &[]u8): (&[]u8)?;
export fn splitMultipartBody(alloc: std.mem.Allocator, body: &[]u8, boundary: &[]u8): !std.ArrayList(ParsedMimePart);
export fn buildSmimeSignedNode(alloc: std.mem.Allocator, signed_content_type: &[]u8, signed_body: &[]u8, pkcs7_signature: &[]u8, micalg: &[]u8): !MimeNode;
export fn canonicalizeBodySimple(alloc: std.mem.Allocator, body: &[]u8): ![]u8;
export fn computeBodyHashWithLimit(alloc: std.mem.Allocator, body: &[]u8, relaxed: bool, body_length_limit: usize?): ![]u8;
export fn parseDkimSignature(alloc: std.mem.Allocator, header_val: &[]u8): !ParsedDkimSignature;
export fn parseDkimDnsRecord(alloc: std.mem.Allocator, txt: &[]u8): !DkimDnsRecord;
export fn verifyMessageBodyHash(alloc: std.mem.Allocator, raw_signed_msg: &[]u8): !bool;
export fn formatAuthenticationResults(alloc: std.mem.Allocator, authserv_id: &[]u8, dkim_result: &[]u8, domain: &[]u8, selector: &[]u8): ![]u8;
export fn parseHttpResponse(alloc: std.mem.Allocator, raw: &[]u8): !ParsedHttpResponse;
export fn decodeChunkedBody(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn resolveRedirectUrl(alloc: std.mem.Allocator, base_origin: &[]u8, location: &[]u8): ![]u8;
export fn parseOAuth2TokenJson(alloc: std.mem.Allocator, json: &[]u8): !OAuth2TokenResponse;
export fn normalizeEmailAddress(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn formatAddressList(alloc: std.mem.Allocator, addrs: &[]ParsedAddress): ![]u8;
export fn extractUniqueRecipients(alloc: std.mem.Allocator, to_hdr: (&[]u8)?, cc_hdr: (&[]u8)?, bcc_hdr: (&[]u8)?): !std.ArrayList([]u8);
export fn isDomainLiteralAddress(addr: &[]u8): bool;
export fn stripAddressComments(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn validateAddressBatch(alloc: std.mem.Allocator, list: &[]&[]u8): !AddressValidationBatch;
export fn resolveAttachmentFromDataUri(alloc: std.mem.Allocator, filename_opt: (&[]u8)?, data_uri: &[]u8, cid_opt: (&[]u8)?): !ResolvedAttachment;
export class MailMessage {
    alloc: std.mem.Allocator,
    data: MailOptions,
    message_id: ([]u8)?,
    normalized_from: ([]u8)?,
    normalized_to: std.ArrayList([]u8),
    compiled_mime: ([]u8)?,
    fn init(alloc: std.mem.Allocator, data: MailOptions): MailMessage;
    fn deinit(_: auto);
    fn resolveEnvelope(_: auto): !void;
    fn ensureMessageId(_: auto, domain: &[]u8, seed: u64): !&[]u8;
    fn compileMime(_: auto): !&[]u8;
    fn estimateRawSize(): usize;
    fn recipientCount(): usize;
}

export class SmtpLoopbackServer {
    alloc: std.mem.Allocator,
    cfg: LoopbackServerConfig,
    in_data_mode: bool,
    authenticated: bool,
    tls_started: bool,
    current_from: ([]u8)?,
    current_rcpts: std.ArrayList([]u8),
    current_data: std.ArrayList(u8),
    captured: std.ArrayList(CapturedMail),
    seq: u64,
    fn init(alloc: std.mem.Allocator, cfg: LoopbackServerConfig): SmtpLoopbackServer;
    fn deinit(_: auto);
    fn greeting(alloc: std.mem.Allocator): ![]u8;
    fn handleLine(_: auto, raw_line: &[]u8): ![]u8;
    fn buildEhloReply(): ![]u8;
    fn commitCurrentMail(_: auto): ![]u8;
    fn resetTransaction(_: auto);
    fn capturedCount(): usize;
}

export fn escapeIcalText(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn foldIcalLine(alloc: std.mem.Allocator, line: &[]u8): ![]u8;
export fn buildIcalendar(alloc: std.mem.Allocator, spec: IcalEventSpec): ![]u8;
export fn sortMxRecords(records: []MxRecord);
export fn parseSpfRecord(alloc: std.mem.Allocator, txt: &[]u8): !ParsedSpfRecord;
export fn parseDmarcRecord(alloc: std.mem.Allocator, txt: &[]u8): !ParsedDmarcRecord;
export fn domainsAligned(from_domain: &[]u8, auth_domain: &[]u8, mode: DmarcAlignment): bool;
export fn parseEnhancedStatusCode(code_str: &[]u8): EnhancedStatusCode?;
export fn classifyEnhancedStatus(code: EnhancedStatusCode): BounceCategory;
export fn parseDsnReport(alloc: std.mem.Allocator, body: &[]u8): !DsnReport;
export fn resolveEmailCharset(name: &[]u8): EmailCharset;
export fn stripBom(data: &[]u8): &[]u8;
export fn detectBomCharset(data: &[]u8): EmailCharset?;
export fn decodeLatin1ToUtf8(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn decodeWindows1252ToUtf8(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn decodeUtf16ToUtf8(alloc: std.mem.Allocator, input: &[]u8, is_le: bool): ![]u8;
export fn decodeEmailText(alloc: std.mem.Allocator, raw: &[]u8, charset_name: &[]u8): ![]u8;
export fn decodeHtmlEntities(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn htmlToPlainText(alloc: std.mem.Allocator, html: &[]u8): ![]u8;
export fn extractCidReferences(alloc: std.mem.Allocator, html: &[]u8): !std.ArrayList([]u8);
export fn parseNtlmType2Base64(alloc: std.mem.Allocator, b64: &[]u8): !NtlmChallenge;
export fn selectBestAuthMethod(caps: SmtpCapabilities, has_oauth2: bool, preferred: SmtpAuthMethod?): SmtpAuthMethod?;
export fn md4Digest(alloc: std.mem.Allocator, input: &[]u8): ![16]u8;
export fn computeNtlmPasswordHash(alloc: std.mem.Allocator, password: &[]u8): ![16]u8;
export fn isValidHeaderName(name: &[]u8): bool;
export fn hasCrlfInjection(value: &[]u8): bool;
export fn validateMessageHeaders(alloc: std.mem.Allocator, headers: &[]MimeHeader): !HeaderLintReport;
export fn parseMessageIdList(alloc: std.mem.Allocator, header_val: &[]u8): !std.ArrayList([]u8);
export fn parseReceivedHeader(alloc: std.mem.Allocator, val: &[]u8): !ReceivedHop;
export fn mboxEscapeBody(alloc: std.mem.Allocator, raw_eml: &[]u8): ![]u8;
export fn mboxUnescapeBody(alloc: std.mem.Allocator, mbox_body: &[]u8): ![]u8;
export class MboxArchive {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(MboxEntry),
    fn init(alloc: std.mem.Allocator): MboxArchive;
    fn deinit(_: auto);
    fn appendMessage(_: auto, sender: &[]u8, timestamp: &[]u8, raw_eml: &[]u8): !void;
    fn serialize(alloc: std.mem.Allocator): ![]u8;
    fn parse(alloc: std.mem.Allocator, raw_mbox: &[]u8): !MboxArchive;
    fn count(): usize;
}

export fn normalizeThreadSubject(raw_subject: &[]u8): &[]u8;
export fn extractThreadRootId(alloc: std.mem.Allocator, part: &ParsedMimePart): ![]u8;
export fn escapeHtmlText(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn renderEmailTemplate(alloc: std.mem.Allocator, tmpl: &[]u8, vars: &[]TemplateVar, escape_html: bool): ![]u8;
export class EmailTemplate {
    alloc: std.mem.Allocator,
    subject_tmpl: []u8,
    text_tmpl: []u8,
    html_tmpl: []u8,
    fn init(alloc: std.mem.Allocator, subject: &[]u8, text: &[]u8, html: &[]u8): !EmailTemplate;
    fn deinit(_: auto);
    fn renderFor(recipient: &[]u8, vars: &[]TemplateVar): !RenderedEmail;
}

export class DeliverabilityAudit {
    alloc: std.mem.Allocator,
    findings: std.ArrayList(AuditFinding),
    fn init(alloc: std.mem.Allocator): DeliverabilityAudit;
    fn deinit(_: auto);
    fn errorCount(): usize;
    fn warningCount(): usize;
    fn isDeliverable(): bool;
}

export fn auditMailOptions(alloc: std.mem.Allocator, opts: MailOptions): !DeliverabilityAudit;
export class DomainThrottleTable {
    alloc: std.mem.Allocator,
    buckets: std.ArrayList(DomainBucket),
    default_max_per_window: usize,
    default_window_ms: i64,
    default_max_conns: usize,
    fn init(alloc: std.mem.Allocator, default_max_per_window: usize, default_window_ms: i64): DomainThrottleTable;
    fn deinit(_: auto);
    fn configureDomain(_: auto, domain: &[]u8, max_per_window: usize, window_ms: i64, max_conns: usize): !void;
    fn tryConsume(_: auto, recipient_email: &[]u8, now_ms: i64): !bool;
    fn domainCount(): usize;
}

export fn pgpCrc24(data: &[]u8): u32;
export fn formatPgpArmor(alloc: std.mem.Allocator, block_type: &[]u8, payload: &[]u8): ![]u8;
export fn parsePgpArmor(alloc: std.mem.Allocator, text: &[]u8): !ParsedPgpArmor;
export fn buildPgpMimeSigned(alloc: std.mem.Allocator, content_type: &[]u8, content: &[]u8, armored_sig: &[]u8, micalg: &[]u8): !MimeNode;
export fn buildPgpMimeEncrypted(alloc: std.mem.Allocator, armored_ciphertext: &[]u8): !MimeNode;
export fn applyOneClickUnsubscribe(node: &mut MimeNode, unsubscribe_url: &[]u8): !void;
export fn classifyAutoResponse(headers: &[]MimeHeader): AutoResponseKind;
export fn encodeVerpAddress(alloc: std.mem.Allocator, sender_base: &[]u8, recipient: &[]u8): ![]u8;
export fn decodeVerpRecipient(alloc: std.mem.Allocator, verp_addr: &[]u8): !([]u8)?;
export class SmtpPipelineQueue {
    alloc: std.mem.Allocator,
    enabled: bool,
    pending: std.ArrayList(QueuedCommand),
    in_flight: std.ArrayList(QueuedCommand),
    outcomes: std.ArrayList(PipelinedOutcome),
    batches_flushed: u64,
    fn init(alloc: std.mem.Allocator, enabled: bool): SmtpPipelineQueue;
    fn deinit(_: auto);
    fn enqueue(_: auto, kind: SmtpCommandKind, wire: &[]u8, rcpt_tag: (&[]u8)?): !void;
    fn flushNextBatch(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn onServerResponse(_: auto, raw_reply: &[]u8): !bool;
    fn pendingCount(): usize;
    fn inFlightCount(): usize;
    fn outcomeCount(): usize;
}

