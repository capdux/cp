// Source: npm/nodemailer@10.6.4 (https://github.com/nodemailer/nodemailer, MIT-0) | Upstream LOC: 16411 -> CP LOC: 13174 (80.3%)

export {
    DEFAULT_MIME_TYPE,
    DEFAULT_EXTENSION,
    MimeTypeEntry,
    MIME_TYPE_TABLE,
    detectExtension,
    detectMimeType,
    mimeTypeTableCount,
} from "./mime_types.cp";

export {
    WellKnownService,
    WELL_KNOWN_SERVICES,
    lookupWellKnown,
    wellKnownCount,
} from "./well_known.cp";

export {
    ErrorCode,
    SmtpReplyClass,
    classifySmtpReplyCode,
    isSmtpSuccess,
    isSmtpTransientFailure,
    isSmtpPermanentFailure,
    smtpCodeDescription,
    NodemailerError,
} from "./errors.cp";

export {
    PUNYCODE_BASE,
    punycodeEncode,
    punycodeDecode,
    punycodeToASCII,
    punycodeToUnicode,
    domainToASCII,
    domainToUnicode,
    hasNonAscii,
} from "./punycode.cp";

export {
    DEFAULT_LINE_LENGTH,
    checkQpSafeByte,
    qpEncode,
    qpWrap,
    qpEncodeAndWrap,
    qpDecode,
    base64Encode,
    base64Wrap,
    base64EncodeAndWrap,
    base64Decode,
    normalizeLineEndingsUnix,
    normalizeLineEndingsWindows,
    ensureTrailingNewline,
    Base64StreamEncoder,
} from "./encoding_codecs.cp";

export {
    AddressTokenKind,
    AddressToken,
    ParsedAddress,
    tokenizeAddresses,
    parseAddresses,
    formatAddress,
    validateEmailAddress,
    extractEmailDomain,
} from "./addressparser.cp";

export {
    MimeWordEncoding,
    isPlainText,
    hasLongerLines,
    encodeMimeWord,
    encodeMimeWords,
    HeaderParam,
    ParsedHeaderValue,
    parseHeaderValue,
    buildHeaderValue,
    foldHeaderLines,
    normalizeHeaderKey,
} from "./mime_funcs.cp";

export {
    MimeHeader,
    MimeEnvelope,
    TransferEncoding,
    generateBoundary,
    generateMessageId,
    MimeNode,
} from "./mime_node.cp";

export {
    DkimCanonicalization,
    DkimHeaderLine,
    ParsedDkimMessage,
    parseDkimMessage,
    canonicalizeHeaderRelaxed,
    canonicalizeBodyRelaxed,
    computeDkimBodyHashSha256,
    DkimKeyConfig,
    DkimSigner,
} from "./dkim.cp";

export {
    SmtpAuthMethod,
    SmtpState,
    SmtpCapabilities,
    SmtpResponse,
    parseSmtpResponse,
    parseEhloCapabilities,
    buildAuthPlainCommand,
    buildAuthXoauth2Command,
    buildAuthCramMd5Response,
    dotStuffSmtpData,
    extractServerMessageId,
    buildHttpProxyConnectRequest,
    SmtpConnectionOptions,
    SmtpSendResult,
    SmtpConnection,
} from "./smtp_connection.cp";

export {
    SmtpPoolOptions,
    PoolResource,
    QueuedMailEntry,
    PoolRateLimiter,
    SmtpPool,
} from "./smtp_pool.cp";

export {
    DsnOptions,
    SmtpTransportOptions,
    SmtpTransport,
    formatDsnMailFromParams,
} from "./smtp_transport.cp";

export {
    JsonTransportResult,
    JsonTransport,
    NewlineMode,
    StreamTransportResult,
    StreamTransport,
    SendmailTransport,
    SesOptions,
    SesRawEmailPayload,
    SesTransport,
} from "./transports_extra.cp";

export {
    XOAuth2Options,
    buildSaslXOAuth2Token,
    base64UrlEncode,
    buildRefreshFormBody,
    buildJwtClaimSetJson,
    XOAuth2Client,
} from "./xoauth2.cp";

export {
    StoredCookie,
    CookieStore,
    FetchRequestSpec,
    buildHttpRequestWire,
    isRedirectStatus,
} from "./fetch_cookies.cp";

export {
    MailPriority,
    MailAttachment,
    IcalEvent,
    ListHeaders,
    CustomHeader,
    MailOptions,
    MailComposer,
} from "./mail_composer.cp";

export {
    LogLevel,
    NodemailerLogger,
    ParsedSmtpUrl,
    parseConnectionUrl,
    ParsedDataUri,
    parseDataUri,
    formatRfc2822Date,
    trimAscii,
} from "./shared.cp";

export {
    TransportBackend,
    SentMessageInfo,
    TestAccount,
    Mailer,
    createTransport,
    createTestAccount,
    getTestMessageUrl,
} from "./mailer.cp";

export {
    ExtensionMimeEntry,
    EXTENSION_MIME_TABLE,
    lookupMimeByExtension,
    extensionTableCount,
} from "./mime_extensions.cp";

export {
    AuthLoginStep,
    AuthLoginMachine,
    DsnNotifyFlags,
    encodeXtext,
    buildRcptToWithDsn,
    buildBdatCommand,
    buildPipelinedTransaction,
    buildProxyV1Header,
    XClientParams,
    buildXClientCommand,
    buildNtlmType1Base64,
    LmtpRecipientStatus,
    LmtpStatusTracker,
    TranscriptDirection,
    TranscriptEntry,
    SmtpTranscript,
} from "./smtp_extensions.cp";

export {
    decodeMimeWords,
    sanitizeFilename,
    buildRfc2231Continuation,
    formatListHeaderEntry,
    ParsedMimePart,
    parseRawMimePart,
    extractBoundaryParam,
    splitMultipartBody,
    buildSmimeSignedNode,
} from "./mime_advanced.cp";

export {
    canonicalizeBodySimple,
    computeBodyHashWithLimit,
    ParsedDkimSignature,
    parseDkimSignature,
    DkimDnsRecord,
    parseDkimDnsRecord,
    verifyMessageBodyHash,
    formatAuthenticationResults,
} from "./dkim_verify.cp";

export {
    HttpResponseHeader,
    ParsedHttpResponse,
    parseHttpResponse,
    decodeChunkedBody,
    resolveRedirectUrl,
    OAuth2TokenResponse,
    parseOAuth2TokenJson,
} from "./http_client_ext.cp";

export {
    normalizeEmailAddress,
    formatAddressList,
    extractUniqueRecipients,
    isDomainLiteralAddress,
    stripAddressComments,
    AddressValidationBatch,
    validateAddressBatch,
} from "./addressparser_ext.cp";

export {
    ResolvedAttachment,
    resolveAttachmentFromDataUri,
    MailMessage,
} from "./mail_message.cp";

export {
    CapturedMail,
    LoopbackServerConfig,
    SmtpLoopbackServer,
} from "./smtp_server_mock.cp";

export {
    IcalMethod,
    IcalAttendee,
    IcalEventSpec,
    escapeIcalText,
    foldIcalLine,
    buildIcalendar,
} from "./ical_builder.cp";

export {
    MxRecord,
    sortMxRecords,
    SpfQualifier,
    SpfMechanism,
    ParsedSpfRecord,
    parseSpfRecord,
    DmarcPolicy,
    DmarcAlignment,
    ParsedDmarcRecord,
    parseDmarcRecord,
    domainsAligned,
} from "./dns_mx_helper.cp";

export {
    BounceCategory,
    EnhancedStatusCode,
    parseEnhancedStatusCode,
    classifyEnhancedStatus,
    DsnRecipientReport,
    DsnReport,
    parseDsnReport,
} from "./bounce_dsn_parser.cp";

export {
    EmailCharset,
    resolveEmailCharset,
    stripBom,
    detectBomCharset,
    decodeLatin1ToUtf8,
    decodeWindows1252ToUtf8,
    decodeUtf16ToUtf8,
    decodeEmailText,
} from "./charset_codec.cp";

export {
    decodeHtmlEntities,
    htmlToPlainText,
    extractCidReferences,
} from "./html_text_util.cp";

export {
    NtlmChallenge,
    parseNtlmType2Base64,
    selectBestAuthMethod,
    md4Digest,
    computeNtlmPasswordHash,
} from "./smtp_auth_ntlm.cp";

export {
    HeaderValidationIssue,
    HeaderLintReport,
    isValidHeaderName,
    hasCrlfInjection,
    validateMessageHeaders,
    parseMessageIdList,
    ReceivedHop,
    parseReceivedHeader,
} from "./header_validator.cp";

export {
    mboxEscapeBody,
    mboxUnescapeBody,
    MboxEntry,
    MboxArchive,
    normalizeThreadSubject,
    ThreadSummary,
    extractThreadRootId,
} from "./mbox_eml_codec.cp";

export {
    TemplateVar,
    escapeHtmlText,
    renderEmailTemplate,
    RenderedEmail,
    EmailTemplate,
} from "./template_engine.cp";

export {
    AuditSeverity,
    AuditFinding,
    DeliverabilityAudit,
    auditMailOptions,
    SmtpRetryPolicy,
    DomainBucket,
    DomainThrottleTable,
    DeliveryMetrics,
} from "./smtp_diagnostics.cp";

export {
    PGP_CRC24_INIT,
    PGP_CRC24_POLY,
    pgpCrc24,
    formatPgpArmor,
    ParsedPgpArmor,
    parsePgpArmor,
    buildPgpMimeSigned,
    buildPgpMimeEncrypted,
    applyOneClickUnsubscribe,
    AutoResponseKind,
    classifyAutoResponse,
    encodeVerpAddress,
    decodeVerpRecipient,
} from "./pgp_smime_envelope.cp";

export {
    SmtpCommandKind,
    QueuedCommand,
    PipelinedOutcome,
    SmtpPipelineQueue,
    SmtpSessionStats,
} from "./smtp_pipelining_queue.cp";

pub const version: []const u8 = "10.6.4";
