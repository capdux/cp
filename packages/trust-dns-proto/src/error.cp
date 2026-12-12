// Source: crates.io/trust-dns-proto@0.23.2 (src/error.rs, src/serialize/txt/errors.rs, src/rr/dnssec/error.rs)
// Core error types, error codes, rich diagnostic context, and formatting for trust-dns-proto.

import { bytesEq } from "cap:bin";

/// Native CP error set for fast zero-allocation propagation across trust-dns-proto.
pub err ProtoErr {
    BadQueryCount,
    Busy,
    Canceled,
    CharacterDataTooLong,
    LabelOverlapsWithOther,
    DnsKeyProtocolNot3,
    DomainNameTooLong,
    EdnsNameNotRoot,
    FormError,
    HmacInvalid,
    IncorrectRDataLengthRead,
    LabelBytesTooLong,
    PointerNotPriorToLabel,
    MaxBufferSizeExceeded,
    DnsMessage,
    NoError,
    NotAllRecordsWritten,
    RrsigsNotPresent,
    UnknownAlgorithmTypeValue,
    UnknownDnsClassStr,
    UnknownDnsClassValue,
    UnknownRecordTypeStr,
    UnknownRecordTypeValue,
    UnrecognizedLabelCode,
    UnrecognizedNsec3Flags,
    UnrecognizedCsyncFlags,
    Io,
    Poisoned,
    Timeout,
    Timer,
    UrlParsing,
    Utf8,
    ParseInt,
    DecodeError,
    DnsSecError,
    ParseError,
    LexerError,
    InvalidCharacter,
    InvalidEscape,
    InvalidName,
    InvalidLabel,
    InvalidIpAddr,
    NotEnoughBytes,
    OutOfMemory,
    BufferTooSmall,
    UnsupportedAlgorithm,
    InvalidSignature,
    InvalidKey,
    ExpiredSignature,
    NotYetValidSignature,
    NoMatchingKey,
    InvalidDigest,
    InvalidNsecProof,
    InvalidTsig,
    InvalidBase32,
    InvalidBase64,
    InvalidHex,
    Overflow,
    UnexpectedEof,
    TrailingBytes,
    InvalidDirective,
    MissingOrigin,
    MissingTtl,
    InvalidSvcParam,
    InvalidCaaTag,
    InvalidEdnsOption,
    CompressionLoop,
    InvalidBitMap,
}

/// High-level category for protocol errors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ProtoErrorKind: u16 {
    NoError = 0,
    BadQueryCount = 1,
    Busy = 2,
    Canceled = 3,
    CharacterDataTooLong = 4,
    LabelOverlapsWithOther = 5,
    DnsKeyProtocolNot3 = 6,
    DomainNameTooLong = 7,
    EdnsNameNotRoot = 8,
    FormError = 9,
    HmacInvalid = 10,
    IncorrectRDataLengthRead = 11,
    LabelBytesTooLong = 12,
    PointerNotPriorToLabel = 13,
    MaxBufferSizeExceeded = 14,
    DnsMessage = 15,
    NotAllRecordsWritten = 16,
    RrsigsNotPresent = 17,
    UnknownAlgorithmTypeValue = 18,
    UnknownDnsClassStr = 19,
    UnknownDnsClassValue = 20,
    UnknownRecordTypeStr = 21,
    UnknownRecordTypeValue = 22,
    UnrecognizedLabelCode = 23,
    UnrecognizedNsec3Flags = 24,
    UnrecognizedCsyncFlags = 25,
    Io = 26,
    Poisoned = 27,
    Timeout = 28,
    Timer = 29,
    UrlParsing = 30,
    Utf8 = 31,
    ParseInt = 32,
    DecodeError = 33,
    DnsSecError = 34,
    ParseError = 35,
    LexerError = 36,
    InvalidCharacter = 37,
    InvalidEscape = 38,
    InvalidName = 39,
    InvalidLabel = 40,
    InvalidIpAddr = 41,
    NotEnoughBytes = 42,
    OutOfMemory = 43,
    BufferTooSmall = 44,
    CompressionLoop = 45,
    InvalidBitMap = 46,
    InvalidSvcParam = 47,
    InvalidCaaTag = 48,
    InvalidEdnsOption = 49,
    TrailingBytes = 50,
    Overflow = 51,
}

/// Binary wire decoding error kind (mirrors `serialize::binary::DecodeError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecodeErrorKind: u16 {
    InsufficientBytes = 1,
    UnknownDnsClassValue = 2,
    UnknownRecordTypeValue = 3,
    UnknownRecordTypeStr = 4,
    UnrecognizedLabelCode = 5,
    PointerNotPriorToLabel = 6,
    LabelBytesTooLong = 7,
    DomainNameTooLong = 8,
    IncorrectRDataLengthRead = 9,
    LabelOverlapsWithOther = 10,
    DnsKeyProtocolNot3 = 11,
    UnknownAlgorithmTypeValue = 12,
    UnrecognizedNsec3Flags = 13,
    UnrecognizedCsyncFlags = 14,
    CharacterDataTooLong = 15,
    EdnsNameNotRoot = 16,
    InvalidUtf8 = 17,
    CompressionLoop = 18,
    InvalidTypeBitMap = 19,
    InvalidSvcParamKey = 20,
    InvalidSvcParamValue = 21,
    TrailingData = 22,
    Overflow = 23,
    DnsMessage = 24,
}

/// DNSSEC cryptographic and validation error kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DnsSecErrorKind: u16 {
    NoError = 0,
    AlgorithmMismatch = 1,
    UnsupportedAlgorithm = 2,
    UnsupportedDigestType = 3,
    UnsupportedNsec3Hash = 4,
    InvalidKeyLength = 5,
    InvalidKeyFormat = 6,
    InvalidKeyProtocol = 7,
    InvalidSignatureLength = 8,
    SignatureVerificationFailed = 9,
    SignatureExpired = 10,
    SignatureNotYetValid = 11,
    InvalidSignerName = 12,
    LabelCountMismatch = 13,
    KeyTagMismatch = 14,
    DigestMismatch = 15,
    NoMatchingDnsKey = 16,
    NoRrsigPresent = 17,
    TrustAnchorNotFound = 18,
    ChainOfTrustBroken = 19,
    NsecProofFailed = 20,
    Nsec3ProofFailed = 21,
    Nsec3IterationsTooHigh = 22,
    TsigBadKey = 23,
    TsigBadSig = 24,
    TsigBadTime = 25,
    TsigBadTrunc = 26,
    TsigAlgorithmMismatch = 27,
    HmacInvalid = 28,
    Base32DecodeError = 29,
    Base64DecodeError = 30,
    HexDecodeError = 31,
    CryptoFailure = 32,
    BufferTooSmall = 33,
    OutOfMemory = 34,
    DnsMessage = 35,
}

/// Zone file / presentation format lexer error kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LexerErrorKind: u16 {
    IllegalCharacter = 1,
    IllegalState = 2,
    UnrecognizedChar = 3,
    UnrecognizedDollar = 4,
    UnrecognizedOctet = 5,
    UnclosedQuotedString = 6,
    UnclosedList = 7,
    UnmatchedClosingParen = 8,
    EscapeSequenceTooShort = 9,
    InvalidDecimalEscape = 10,
    UnexpectedEof = 11,
    TokenTooLong = 12,
    NestingTooDeep = 13,
}

/// Zone file / presentation format parser error kind.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseErrorKind: u16 {
    UnexpectedToken = 1,
    MissingToken = 2,
    CharToInt = 3,
    ParseTime = 4,
    ParseInt = 5,
    ParseIpAddr = 6,
    ParseName = 7,
    ParseClass = 8,
    ParseRecordType = 9,
    ParseBase64 = 10,
    ParseBase32 = 11,
    ParseHex = 12,
    ParseAlgorithm = 13,
    ParseDigestType = 14,
    MissingOrigin = 15,
    MissingTtl = 16,
    InvalidDirective = 17,
    InvalidTtl = 18,
    InvalidSoa = 19,
    InvalidMx = 20,
    InvalidSrv = 21,
    InvalidTxt = 22,
    InvalidCaa = 23,
    InvalidNaptr = 24,
    InvalidSshfp = 25,
    InvalidTlsa = 26,
    InvalidSvcb = 27,
    InvalidCsync = 28,
    InvalidDnskey = 29,
    InvalidDs = 30,
    InvalidRrsig = 31,
    InvalidNsec = 32,
    InvalidNsec3 = 33,
    InvalidNsec3Param = 34,
    InvalidHinfo = 35,
    InvalidNull = 36,
    InvalidOpenpgpkey = 37,
    LexerError = 38,
    ProtoError = 39,
    DnsMessage = 40,
}

pub const MAX_ERROR_MSG_LEN: usize = 160;

/// Copy a message slice into a fixed-size buffer, returning the copied length.
fn copyMsgBuf(dst: *[MAX_ERROR_MSG_LEN]u8, src: []const u8): usize {
    const n = if (src.len < MAX_ERROR_MSG_LEN) src.len else MAX_ERROR_MSG_LEN;
    let i: usize = 0;
    while (i < n) {
        dst.*[i] = src[i];
        i += 1;
    }
    return n;
}

/// Format an unsigned integer into `dst` starting at `pos`, returning new `pos`.
pub fn fmtU64Into(dst: []u8, start_pos: usize, val: u64): usize {
    let tmp: [24]u8 = [0; 24];
    let len: usize = 0;
    let v = val;
    if (v == 0) {
        tmp[0] = '0';
        len = 1;
    } else {
        while (v > 0 && len < 24) {
            tmp[len] = ('0' as u8) + ((v % 10) as u8);
            v = v / 10;
            len += 1;
        }
    }
    let pos = start_pos;
    let i = len;
    while (i > 0 && pos < dst.len) {
        i -= 1;
        dst[pos] = tmp[i];
        pos += 1;
    }
    return pos;
}

/// Append a string slice into `dst` starting at `pos`, returning new `pos`.
pub fn fmtStrInto(dst: []u8, start_pos: usize, src: []const u8): usize {
    let pos = start_pos;
    let i: usize = 0;
    while (i < src.len && pos < dst.len) {
        dst[pos] = src[i];
        pos += 1;
        i += 1;
    }
    return pos;
}

/// Rich protocol error carrying kind, numeric details, and optional diagnostic text.
@[Copy, Clone, Debug]
pub struct ProtoError {
    kind: ProtoErrorKind = ProtoErrorKind.NoError;
    code: u32 = 0;
    offset: usize = 0;
    expected: usize = 0;
    actual: usize = 0;
    msg_buf: [MAX_ERROR_MSG_LEN]u8 = [0; MAX_ERROR_MSG_LEN];
    msg_len: usize = 0;

    pub static fn init(kind: ProtoErrorKind): ProtoError {
        return ProtoError { kind: kind };
    }

    pub static fn withMessage(kind: ProtoErrorKind, msg: []const u8): ProtoError {
        let e = ProtoError { kind: kind };
        e.msg_len = copyMsgBuf(*e.msg_buf, msg);
        return e;
    }

    pub static fn fromMessage(msg: []const u8): ProtoError {
        return ProtoError.withMessage(ProtoErrorKind.DnsMessage, msg);
    }

    pub static fn withOffset(kind: ProtoErrorKind, offset: usize): ProtoError {
        return ProtoError {
            kind: kind,
            offset: offset,
        };
    }

    pub static fn withRange(kind: ProtoErrorKind, expected: usize, actual: usize): ProtoError {
        return ProtoError {
            kind: kind,
            expected: expected,
            actual: actual,
        };
    }

    pub static fn withCode(kind: ProtoErrorKind, code: u32): ProtoError {
        return ProtoError {
            kind: kind,
            code: code,
        };
    }

    pub static fn badQueryCount(count: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.BadQueryCount,
            expected: 1,
            actual: count,
        };
    }

    pub static fn characterDataTooLong(max_len: usize, actual_len: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.CharacterDataTooLong,
            expected: max_len,
            actual: actual_len,
        };
    }

    pub static fn domainNameTooLong(actual_len: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.DomainNameTooLong,
            expected: 255,
            actual: actual_len,
        };
    }

    pub static fn labelBytesTooLong(actual_len: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.LabelBytesTooLong,
            expected: 63,
            actual: actual_len,
        };
    }

    pub static fn pointerNotPriorToLabel(idx: usize, ptr: u16): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.PointerNotPriorToLabel,
            offset: idx,
            code: ptr as u32,
        };
    }

    pub static fn maxBufferSizeExceeded(max_size: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.MaxBufferSizeExceeded,
            expected: max_size,
        };
    }

    pub static fn incorrectRDataLengthRead(read: usize, expected: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.IncorrectRDataLengthRead,
            expected: expected,
            actual: read,
        };
    }

    pub static fn unknownDnsClassValue(val: u16): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.UnknownDnsClassValue,
            code: val as u32,
        };
    }

    pub static fn unknownRecordTypeValue(val: u16): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.UnknownRecordTypeValue,
            code: val as u32,
        };
    }

    pub static fn unknownAlgorithmTypeValue(val: u8): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.UnknownAlgorithmTypeValue,
            code: val as u32,
        };
    }

    pub static fn dnsKeyProtocolNot3(val: u8): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.DnsKeyProtocolNot3,
            code: val as u32,
            expected: 3,
            actual: val as usize,
        };
    }

    pub static fn unrecognizedLabelCode(val: u8, offset: usize): ProtoError {
        return ProtoError {
            kind: ProtoErrorKind.UnrecognizedLabelCode,
            code: val as u32,
            offset: offset,
        };
    }

    pub fn message(): []const u8 {
        if (_.msg_len > 0) {
            return _.msg_buf[0.._.msg_len];
        }
        return _.kindName();
    }

    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .NoError => "no error specified",
            .BadQueryCount => "there should only be one query per request",
            .Busy => "resource too busy",
            .Canceled => "operation was canceled",
            .CharacterDataTooLong => "character data length exceeded maximum",
            .LabelOverlapsWithOther => "overlapping labels in wire name",
            .DnsKeyProtocolNot3 => "DNSKEY protocol must be 3",
            .DomainNameTooLong => "domain name exceeds 255 octets",
            .EdnsNameNotRoot => "EDNS OPT record name must be root",
            .FormError => "DNS message format error",
            .HmacInvalid => "HMAC validation failure",
            .IncorrectRDataLengthRead => "incorrect RDATA length read",
            .LabelBytesTooLong => "DNS label exceeds 63 octets",
            .PointerNotPriorToLabel => "compression pointer does not point prior to label",
            .MaxBufferSizeExceeded => "maximum buffer size exceeded",
            .DnsMessage => "protocol error",
            .NotAllRecordsWritten => "not all records could be written",
            .RrsigsNotPresent => "RRSIG records are not present for record set",
            .UnknownAlgorithmTypeValue => "unknown DNSSEC algorithm value",
            .UnknownDnsClassStr => "unknown DNS class string",
            .UnknownDnsClassValue => "unknown DNS class numeric value",
            .UnknownRecordTypeStr => "unknown DNS record type string",
            .UnknownRecordTypeValue => "unknown DNS record type numeric value",
            .UnrecognizedLabelCode => "unrecognized DNS label type code",
            .UnrecognizedNsec3Flags => "unrecognized NSEC3 flags",
            .UnrecognizedCsyncFlags => "unrecognized CSYNC flags",
            .Io => "I/O error",
            .Poisoned => "synchronization lock poisoned",
            .Timeout => "request timed out",
            .Timer => "timer error",
            .UrlParsing => "URL parsing error",
            .Utf8 => "invalid UTF-8 encoding",
            .ParseInt => "integer parsing error",
            .DecodeError => "binary wire decode error",
            .DnsSecError => "DNSSEC error",
            .ParseError => "zone/text parse error",
            .LexerError => "zone/text lexer error",
            .InvalidCharacter => "invalid character in DNS data",
            .InvalidEscape => "invalid escape sequence",
            .InvalidName => "invalid domain name",
            .InvalidLabel => "invalid domain label",
            .InvalidIpAddr => "invalid IP address",
            .NotEnoughBytes => "not enough bytes in buffer",
            .OutOfMemory => "out of memory",
            .BufferTooSmall => "destination buffer too small",
            .CompressionLoop => "DNS compression pointer loop detected",
            .InvalidBitMap => "invalid DNS type bit map",
            .InvalidSvcParam => "invalid SVCB/HTTPS service parameter",
            .InvalidCaaTag => "invalid CAA tag",
            .InvalidEdnsOption => "invalid EDNS option",
            .TrailingBytes => "unexpected trailing bytes",
            .Overflow => "numeric overflow",
        };
    }

    pub fn isTransient(): bool {
        return _.kind == ProtoErrorKind.Busy
            || _.kind == ProtoErrorKind.Timeout
            || _.kind == ProtoErrorKind.Io;
    }

    pub fn isFormatError(): bool {
        return _.kind == ProtoErrorKind.FormError
            || _.kind == ProtoErrorKind.DecodeError
            || _.kind == ProtoErrorKind.IncorrectRDataLengthRead
            || _.kind == ProtoErrorKind.PointerNotPriorToLabel
            || _.kind == ProtoErrorKind.CompressionLoop
            || _.kind == ProtoErrorKind.UnrecognizedLabelCode;
    }

    pub fn isBufferError(): bool {
        return _.kind == ProtoErrorKind.MaxBufferSizeExceeded
            || _.kind == ProtoErrorKind.BufferTooSmall
            || _.kind == ProtoErrorKind.NotEnoughBytes;
    }

    pub fn toProtoErr(): ProtoErr {
        return switch (_.kind) {
            .NoError => ProtoErr.NoError,
            .BadQueryCount => ProtoErr.BadQueryCount,
            .Busy => ProtoErr.Busy,
            .Canceled => ProtoErr.Canceled,
            .CharacterDataTooLong => ProtoErr.CharacterDataTooLong,
            .LabelOverlapsWithOther => ProtoErr.LabelOverlapsWithOther,
            .DnsKeyProtocolNot3 => ProtoErr.DnsKeyProtocolNot3,
            .DomainNameTooLong => ProtoErr.DomainNameTooLong,
            .EdnsNameNotRoot => ProtoErr.EdnsNameNotRoot,
            .FormError => ProtoErr.FormError,
            .HmacInvalid => ProtoErr.HmacInvalid,
            .IncorrectRDataLengthRead => ProtoErr.IncorrectRDataLengthRead,
            .LabelBytesTooLong => ProtoErr.LabelBytesTooLong,
            .PointerNotPriorToLabel => ProtoErr.PointerNotPriorToLabel,
            .MaxBufferSizeExceeded => ProtoErr.MaxBufferSizeExceeded,
            .DnsMessage => ProtoErr.DnsMessage,
            .NotAllRecordsWritten => ProtoErr.NotAllRecordsWritten,
            .RrsigsNotPresent => ProtoErr.RrsigsNotPresent,
            .UnknownAlgorithmTypeValue => ProtoErr.UnknownAlgorithmTypeValue,
            .UnknownDnsClassStr => ProtoErr.UnknownDnsClassStr,
            .UnknownDnsClassValue => ProtoErr.UnknownDnsClassValue,
            .UnknownRecordTypeStr => ProtoErr.UnknownRecordTypeStr,
            .UnknownRecordTypeValue => ProtoErr.UnknownRecordTypeValue,
            .UnrecognizedLabelCode => ProtoErr.UnrecognizedLabelCode,
            .UnrecognizedNsec3Flags => ProtoErr.UnrecognizedNsec3Flags,
            .UnrecognizedCsyncFlags => ProtoErr.UnrecognizedCsyncFlags,
            .Io => ProtoErr.Io,
            .Poisoned => ProtoErr.Poisoned,
            .Timeout => ProtoErr.Timeout,
            .Timer => ProtoErr.Timer,
            .UrlParsing => ProtoErr.UrlParsing,
            .Utf8 => ProtoErr.Utf8,
            .ParseInt => ProtoErr.ParseInt,
            .DecodeError => ProtoErr.DecodeError,
            .DnsSecError => ProtoErr.DnsSecError,
            .ParseError => ProtoErr.ParseError,
            .LexerError => ProtoErr.LexerError,
            .InvalidCharacter => ProtoErr.InvalidCharacter,
            .InvalidEscape => ProtoErr.InvalidEscape,
            .InvalidName => ProtoErr.InvalidName,
            .InvalidLabel => ProtoErr.InvalidLabel,
            .InvalidIpAddr => ProtoErr.InvalidIpAddr,
            .NotEnoughBytes => ProtoErr.NotEnoughBytes,
            .OutOfMemory => ProtoErr.OutOfMemory,
            .BufferTooSmall => ProtoErr.BufferTooSmall,
            .CompressionLoop => ProtoErr.CompressionLoop,
            .InvalidBitMap => ProtoErr.InvalidBitMap,
            .InvalidSvcParam => ProtoErr.InvalidSvcParam,
            .InvalidCaaTag => ProtoErr.InvalidCaaTag,
            .InvalidEdnsOption => ProtoErr.InvalidEdnsOption,
            .TrailingBytes => ProtoErr.TrailingBytes,
            .Overflow => ProtoErr.Overflow,
        };
    }

    pub fn formatInto(dst: []u8): []const u8 {
        let pos: usize = 0;
        pos = fmtStrInto(dst, pos, _.kindName());
        if (_.msg_len > 0) {
            pos = fmtStrInto(dst, pos, ": ");
            pos = fmtStrInto(dst, pos, _.msg_buf[0.._.msg_len]);
        }
        if (_.offset > 0) {
            pos = fmtStrInto(dst, pos, " (offset=");
            pos = fmtU64Into(dst, pos, _.offset as u64);
            pos = fmtStrInto(dst, pos, ")");
        }
        if (_.expected > 0 || _.actual > 0) {
            pos = fmtStrInto(dst, pos, " [expected=");
            pos = fmtU64Into(dst, pos, _.expected as u64);
            pos = fmtStrInto(dst, pos, ", actual=");
            pos = fmtU64Into(dst, pos, _.actual as u64);
            pos = fmtStrInto(dst, pos, "]");
        }
        return dst[0..pos];
    }

    pub fn equals(other: ProtoError): bool {
        if (_.kind != other.kind || _.code != other.code || _.offset != other.offset) {
            return false;
        }
        return bytesEq(_.msg_buf[0.._.msg_len], other.msg_buf[0..other.msg_len]);
    }
}

/// Binary wire decode error with exact byte offset and context.
@[Copy, Clone, Debug]
pub struct DecodeError {
    kind: DecodeErrorKind = DecodeErrorKind.InsufficientBytes;
    offset: usize = 0;
    code: u32 = 0;
    expected: usize = 0;
    actual: usize = 0;
    msg_buf: [MAX_ERROR_MSG_LEN]u8 = [0; MAX_ERROR_MSG_LEN];
    msg_len: usize = 0;

    pub static fn init(kind: DecodeErrorKind, offset: usize): DecodeError {
        return DecodeError {
            kind: kind,
            offset: offset,
        };
    }

    pub static fn insufficientBytes(offset: usize, needed: usize, remaining: usize): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.InsufficientBytes,
            offset: offset,
            expected: needed,
            actual: remaining,
        };
    }

    pub static fn withMessage(kind: DecodeErrorKind, offset: usize, msg: []const u8): DecodeError {
        let e = DecodeError {
            kind: kind,
            offset: offset,
        };
        e.msg_len = copyMsgBuf(*e.msg_buf, msg);
        return e;
    }

    pub fn toProtoError(): ProtoError {
        const pkind: ProtoErrorKind = switch (_.kind) {
            .InsufficientBytes => ProtoErrorKind.NotEnoughBytes,
            .UnknownDnsClassValue => ProtoErrorKind.UnknownDnsClassValue,
            .UnknownRecordTypeValue => ProtoErrorKind.UnknownRecordTypeValue,
            .UnknownRecordTypeStr => ProtoErrorKind.UnknownRecordTypeStr,
            .UnrecognizedLabelCode => ProtoErrorKind.UnrecognizedLabelCode,
            .PointerNotPriorToLabel => ProtoErrorKind.PointerNotPriorToLabel,
            .LabelBytesTooLong => ProtoErrorKind.LabelBytesTooLong,
            .DomainNameTooLong => ProtoErrorKind.DomainNameTooLong,
            .IncorrectRDataLengthRead => ProtoErrorKind.IncorrectRDataLengthRead,
            .LabelOverlapsWithOther => ProtoErrorKind.LabelOverlapsWithOther,
            .DnsKeyProtocolNot3 => ProtoErrorKind.DnsKeyProtocolNot3,
            .UnknownAlgorithmTypeValue => ProtoErrorKind.UnknownAlgorithmTypeValue,
            .UnrecognizedNsec3Flags => ProtoErrorKind.UnrecognizedNsec3Flags,
            .UnrecognizedCsyncFlags => ProtoErrorKind.UnrecognizedCsyncFlags,
            .CharacterDataTooLong => ProtoErrorKind.CharacterDataTooLong,
            .EdnsNameNotRoot => ProtoErrorKind.EdnsNameNotRoot,
            .InvalidUtf8 => ProtoErrorKind.Utf8,
            .CompressionLoop => ProtoErrorKind.CompressionLoop,
            .InvalidTypeBitMap => ProtoErrorKind.InvalidBitMap,
            .InvalidSvcParamKey => ProtoErrorKind.InvalidSvcParam,
            .InvalidSvcParamValue => ProtoErrorKind.InvalidSvcParam,
            .TrailingData => ProtoErrorKind.TrailingBytes,
            .Overflow => ProtoErrorKind.Overflow,
            .DnsMessage => ProtoErrorKind.DecodeError,
        };
        let pe = ProtoError {
            kind: pkind,
            code: _.code,
            offset: _.offset,
            expected: _.expected,
            actual: _.actual,
        };
        pe.msg_len = copyMsgBuf(*pe.msg_buf, _.msg_buf[0.._.msg_len]);
        return pe;
    }

    pub fn toProtoErr(): ProtoErr {
        return _.toProtoError().toProtoErr();
    }
}

/// DNSSEC error with algorithm/key_tag context.
@[Copy, Clone, Debug]
pub struct DnsSecError {
    kind: DnsSecErrorKind = DnsSecErrorKind.NoError;
    algorithm: u8 = 0;
    key_tag: u16 = 0;
    msg_buf: [MAX_ERROR_MSG_LEN]u8 = [0; MAX_ERROR_MSG_LEN];
    msg_len: usize = 0;

    pub static fn init(kind: DnsSecErrorKind): DnsSecError {
        return DnsSecError { kind: kind };
    }

    pub static fn withMessage(kind: DnsSecErrorKind, msg: []const u8): DnsSecError {
        let e = DnsSecError { kind: kind };
        e.msg_len = copyMsgBuf(*e.msg_buf, msg);
        return e;
    }

    pub static fn withKeyContext(kind: DnsSecErrorKind, algorithm: u8, key_tag: u16): DnsSecError {
        return DnsSecError {
            kind: kind,
            algorithm: algorithm,
            key_tag: key_tag,
        };
    }

    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .NoError => "no DNSSEC error",
            .AlgorithmMismatch => "DNSSEC algorithm mismatch",
            .UnsupportedAlgorithm => "unsupported DNSSEC algorithm",
            .UnsupportedDigestType => "unsupported DS digest type",
            .UnsupportedNsec3Hash => "unsupported NSEC3 hash algorithm",
            .InvalidKeyLength => "invalid DNSSEC key length",
            .InvalidKeyFormat => "invalid DNSSEC key format",
            .InvalidKeyProtocol => "invalid DNSKEY protocol (must be 3)",
            .InvalidSignatureLength => "invalid DNSSEC signature length",
            .SignatureVerificationFailed => "DNSSEC signature verification failed",
            .SignatureExpired => "RRSIG signature has expired",
            .SignatureNotYetValid => "RRSIG signature is not yet valid",
            .InvalidSignerName => "RRSIG signer name is not authorized for RRset",
            .LabelCountMismatch => "RRSIG label count exceeds owner name labels",
            .KeyTagMismatch => "DNSKEY key tag does not match",
            .DigestMismatch => "DS digest does not match DNSKEY",
            .NoMatchingDnsKey => "no matching DNSKEY found for RRSIG",
            .NoRrsigPresent => "no RRSIG covering RRset",
            .TrustAnchorNotFound => "trust anchor not found",
            .ChainOfTrustBroken => "DNSSEC chain of trust broken",
            .NsecProofFailed => "NSEC non-existence proof failed",
            .Nsec3ProofFailed => "NSEC3 non-existence proof failed",
            .Nsec3IterationsTooHigh => "NSEC3 iteration count exceeds safety limit",
            .TsigBadKey => "TSIG unknown key",
            .TsigBadSig => "TSIG MAC verification failed",
            .TsigBadTime => "TSIG timestamp outside fudge window",
            .TsigBadTrunc => "TSIG MAC truncation invalid",
            .TsigAlgorithmMismatch => "TSIG algorithm mismatch",
            .HmacInvalid => "HMAC verification failed",
            .Base32DecodeError => "base32hex decode error",
            .Base64DecodeError => "base64 decode error",
            .HexDecodeError => "hexadecimal decode error",
            .CryptoFailure => "cryptographic operation failed",
            .BufferTooSmall => "buffer too small",
            .OutOfMemory => "out of memory",
            .DnsMessage => "DNSSEC error",
        };
    }

    pub fn toProtoErr(): ProtoErr {
        return switch (_.kind) {
            .NoError => ProtoErr.NoError,
            .UnsupportedAlgorithm, .UnsupportedDigestType, .UnsupportedNsec3Hash => ProtoErr.UnsupportedAlgorithm,
            .InvalidKeyLength, .InvalidKeyFormat, .InvalidKeyProtocol => ProtoErr.InvalidKey,
            .InvalidSignatureLength, .SignatureVerificationFailed => ProtoErr.InvalidSignature,
            .SignatureExpired => ProtoErr.ExpiredSignature,
            .SignatureNotYetValid => ProtoErr.NotYetValidSignature,
            .NoMatchingDnsKey, .TrustAnchorNotFound => ProtoErr.NoMatchingKey,
            .DigestMismatch => ProtoErr.InvalidDigest,
            .NsecProofFailed, .Nsec3ProofFailed, .Nsec3IterationsTooHigh => ProtoErr.InvalidNsecProof,
            .TsigBadKey, .TsigBadSig, .TsigBadTime, .TsigBadTrunc, .TsigAlgorithmMismatch => ProtoErr.InvalidTsig,
            .HmacInvalid => ProtoErr.HmacInvalid,
            .Base32DecodeError => ProtoErr.InvalidBase32,
            .Base64DecodeError => ProtoErr.InvalidBase64,
            .HexDecodeError => ProtoErr.InvalidHex,
            .BufferTooSmall => ProtoErr.BufferTooSmall,
            .OutOfMemory => ProtoErr.OutOfMemory,
            else => ProtoErr.DnsSecError,
        };
    }

    pub fn toProtoError(): ProtoError {
        let pe = ProtoError.withMessage(ProtoErrorKind.DnsSecError, _.kindName());
        pe.code = _.key_tag as u32;
        return pe;
    }
}

/// Zone file lexer error with 1-based line and column numbers.
@[Copy, Clone, Debug]
pub struct LexerError {
    kind: LexerErrorKind = LexerErrorKind.IllegalCharacter;
    line: usize = 1;
    col: usize = 1;
    ch: u8 = 0;
    msg_buf: [MAX_ERROR_MSG_LEN]u8 = [0; MAX_ERROR_MSG_LEN];
    msg_len: usize = 0;

    pub static fn init(kind: LexerErrorKind, line: usize, col: usize): LexerError {
        return LexerError {
            kind: kind,
            line: line,
            col: col,
        };
    }

    pub static fn withChar(kind: LexerErrorKind, line: usize, col: usize, ch: u8): LexerError {
        return LexerError {
            kind: kind,
            line: line,
            col: col,
            ch: ch,
        };
    }

    pub static fn withMessage(kind: LexerErrorKind, line: usize, col: usize, msg: []const u8): LexerError {
        let e = LexerError {
            kind: kind,
            line: line,
            col: col,
        };
        e.msg_len = copyMsgBuf(*e.msg_buf, msg);
        return e;
    }

    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .IllegalCharacter => "illegal character",
            .IllegalState => "illegal lexer state",
            .UnrecognizedChar => "unrecognized character",
            .UnrecognizedDollar => "unrecognized $ directive",
            .UnrecognizedOctet => "unrecognized decimal octet escape",
            .UnclosedQuotedString => "unclosed quoted string",
            .UnclosedList => "unclosed parenthesized list",
            .UnmatchedClosingParen => "unmatched closing parenthesis",
            .EscapeSequenceTooShort => "escape sequence truncated",
            .InvalidDecimalEscape => "decimal escape out of 0..255 range",
            .UnexpectedEof => "unexpected end of input",
            .TokenTooLong => "token exceeds maximum length",
            .NestingTooDeep => "parenthesis nesting not allowed",
        };
    }

    pub fn formatInto(dst: []u8): []const u8 {
        let pos: usize = 0;
        pos = fmtStrInto(dst, pos, "lexer error at ");
        pos = fmtU64Into(dst, pos, _.line as u64);
        pos = fmtStrInto(dst, pos, ":");
        pos = fmtU64Into(dst, pos, _.col as u64);
        pos = fmtStrInto(dst, pos, ": ");
        pos = fmtStrInto(dst, pos, _.kindName());
        if (_.msg_len > 0) {
            pos = fmtStrInto(dst, pos, " (");
            pos = fmtStrInto(dst, pos, _.msg_buf[0.._.msg_len]);
            pos = fmtStrInto(dst, pos, ")");
        }
        return dst[0..pos];
    }

    pub fn toProtoErr(): ProtoErr {
        return switch (_.kind) {
            .IllegalCharacter, .UnrecognizedChar => ProtoErr.InvalidCharacter,
            .UnrecognizedOctet, .EscapeSequenceTooShort, .InvalidDecimalEscape => ProtoErr.InvalidEscape,
            .UnexpectedEof, .UnclosedQuotedString, .UnclosedList => ProtoErr.UnexpectedEof,
            .UnrecognizedDollar => ProtoErr.InvalidDirective,
            else => ProtoErr.LexerError,
        };
    }
}

/// Zone file / presentation format parser error with line/column/token context.
@[Copy, Clone, Debug]
pub struct ParseError {
    kind: ParseErrorKind = ParseErrorKind.UnexpectedToken;
    line: usize = 1;
    col: usize = 1;
    msg_buf: [MAX_ERROR_MSG_LEN]u8 = [0; MAX_ERROR_MSG_LEN];
    msg_len: usize = 0;

    pub static fn init(kind: ParseErrorKind, line: usize, col: usize): ParseError {
        return ParseError {
            kind: kind,
            line: line,
            col: col,
        };
    }

    pub static fn withMessage(kind: ParseErrorKind, line: usize, col: usize, msg: []const u8): ParseError {
        let e = ParseError {
            kind: kind,
            line: line,
            col: col,
        };
        e.msg_len = copyMsgBuf(*e.msg_buf, msg);
        return e;
    }

    pub static fn fromLexer(err: LexerError): ParseError {
        let e = ParseError {
            kind: ParseErrorKind.LexerError,
            line: err.line,
            col: err.col,
        };
        e.msg_len = copyMsgBuf(*e.msg_buf, err.kindName());
        return e;
    }

    pub static fn fromProto(err: ProtoError, line: usize, col: usize): ParseError {
        let e = ParseError {
            kind: ParseErrorKind.ProtoError,
            line: line,
            col: col,
        };
        e.msg_len = copyMsgBuf(*e.msg_buf, err.message());
        return e;
    }

    pub fn kindName(): []const u8 {
        return switch (_.kind) {
            .UnexpectedToken => "unexpected token",
            .MissingToken => "missing expected token",
            .CharToInt => "failed to convert character to integer",
            .ParseTime => "failed to parse time/TTL value",
            .ParseInt => "failed to parse integer",
            .ParseIpAddr => "failed to parse IP address",
            .ParseName => "failed to parse domain name",
            .ParseClass => "failed to parse DNS class",
            .ParseRecordType => "failed to parse DNS record type",
            .ParseBase64 => "failed to parse Base64 data",
            .ParseBase32 => "failed to parse Base32hex data",
            .ParseHex => "failed to parse hexadecimal data",
            .ParseAlgorithm => "failed to parse DNSSEC algorithm",
            .ParseDigestType => "failed to parse DS digest type",
            .MissingOrigin => "missing $ORIGIN for relative domain name",
            .MissingTtl => "missing TTL and no default $TTL set",
            .InvalidDirective => "invalid zone directive",
            .InvalidTtl => "invalid TTL value",
            .InvalidSoa => "invalid SOA record",
            .InvalidMx => "invalid MX record",
            .InvalidSrv => "invalid SRV record",
            .InvalidTxt => "invalid TXT record",
            .InvalidCaa => "invalid CAA record",
            .InvalidNaptr => "invalid NAPTR record",
            .InvalidSshfp => "invalid SSHFP record",
            .InvalidTlsa => "invalid TLSA record",
            .InvalidSvcb => "invalid SVCB/HTTPS record",
            .InvalidCsync => "invalid CSYNC record",
            .InvalidDnskey => "invalid DNSKEY record",
            .InvalidDs => "invalid DS record",
            .InvalidRrsig => "invalid RRSIG record",
            .InvalidNsec => "invalid NSEC record",
            .InvalidNsec3 => "invalid NSEC3 record",
            .InvalidNsec3Param => "invalid NSEC3PARAM record",
            .InvalidHinfo => "invalid HINFO record",
            .InvalidNull => "invalid NULL record",
            .InvalidOpenpgpkey => "invalid OPENPGPKEY record",
            .LexerError => "lexer error",
            .ProtoError => "protocol error",
            .DnsMessage => "parse error",
        };
    }

    pub fn formatInto(dst: []u8): []const u8 {
        let pos: usize = 0;
        pos = fmtStrInto(dst, pos, "parse error at ");
        pos = fmtU64Into(dst, pos, _.line as u64);
        pos = fmtStrInto(dst, pos, ":");
        pos = fmtU64Into(dst, pos, _.col as u64);
        pos = fmtStrInto(dst, pos, ": ");
        pos = fmtStrInto(dst, pos, _.kindName());
        if (_.msg_len > 0) {
            pos = fmtStrInto(dst, pos, ": ");
            pos = fmtStrInto(dst, pos, _.msg_buf[0.._.msg_len]);
        }
        return dst[0..pos];
    }

    pub fn toProtoErr(): ProtoErr {
        return switch (_.kind) {
            .ParseInt, .CharToInt, .ParseTime, .InvalidTtl => ProtoErr.ParseInt,
            .ParseIpAddr => ProtoErr.InvalidIpAddr,
            .ParseName => ProtoErr.InvalidName,
            .ParseClass => ProtoErr.UnknownDnsClassStr,
            .ParseRecordType => ProtoErr.UnknownRecordTypeStr,
            .ParseBase64 => ProtoErr.InvalidBase64,
            .ParseBase32 => ProtoErr.InvalidBase32,
            .ParseHex => ProtoErr.InvalidHex,
            .MissingOrigin => ProtoErr.MissingOrigin,
            .MissingTtl => ProtoErr.MissingTtl,
            .InvalidDirective => ProtoErr.InvalidDirective,
            .LexerError => ProtoErr.LexerError,
            else => ProtoErr.ParseError,
        };
    }
}

/// Convenience helper mapping a `ProtoErr` back to a `ProtoErrorKind`.
pub fn protoErrToKind(err: ProtoErr): ProtoErrorKind {
    return switch (err) {
        ProtoErr.NoError => ProtoErrorKind.NoError,
        ProtoErr.BadQueryCount => ProtoErrorKind.BadQueryCount,
        ProtoErr.Busy => ProtoErrorKind.Busy,
        ProtoErr.Canceled => ProtoErrorKind.Canceled,
        ProtoErr.CharacterDataTooLong => ProtoErrorKind.CharacterDataTooLong,
        ProtoErr.LabelOverlapsWithOther => ProtoErrorKind.LabelOverlapsWithOther,
        ProtoErr.DnsKeyProtocolNot3 => ProtoErrorKind.DnsKeyProtocolNot3,
        ProtoErr.DomainNameTooLong => ProtoErrorKind.DomainNameTooLong,
        ProtoErr.EdnsNameNotRoot => ProtoErrorKind.EdnsNameNotRoot,
        ProtoErr.FormError => ProtoErrorKind.FormError,
        ProtoErr.HmacInvalid => ProtoErrorKind.HmacInvalid,
        ProtoErr.IncorrectRDataLengthRead => ProtoErrorKind.IncorrectRDataLengthRead,
        ProtoErr.LabelBytesTooLong => ProtoErrorKind.LabelBytesTooLong,
        ProtoErr.PointerNotPriorToLabel => ProtoErrorKind.PointerNotPriorToLabel,
        ProtoErr.MaxBufferSizeExceeded => ProtoErrorKind.MaxBufferSizeExceeded,
        ProtoErr.DnsMessage => ProtoErrorKind.DnsMessage,
        ProtoErr.NotAllRecordsWritten => ProtoErrorKind.NotAllRecordsWritten,
        ProtoErr.RrsigsNotPresent => ProtoErrorKind.RrsigsNotPresent,
        ProtoErr.UnknownAlgorithmTypeValue => ProtoErrorKind.UnknownAlgorithmTypeValue,
        ProtoErr.UnknownDnsClassStr => ProtoErrorKind.UnknownDnsClassStr,
        ProtoErr.UnknownDnsClassValue => ProtoErrorKind.UnknownDnsClassValue,
        ProtoErr.UnknownRecordTypeStr => ProtoErrorKind.UnknownRecordTypeStr,
        ProtoErr.UnknownRecordTypeValue => ProtoErrorKind.UnknownRecordTypeValue,
        ProtoErr.UnrecognizedLabelCode => ProtoErrorKind.UnrecognizedLabelCode,
        ProtoErr.UnrecognizedNsec3Flags => ProtoErrorKind.UnrecognizedNsec3Flags,
        ProtoErr.UnrecognizedCsyncFlags => ProtoErrorKind.UnrecognizedCsyncFlags,
        ProtoErr.Io => ProtoErrorKind.Io,
        ProtoErr.Poisoned => ProtoErrorKind.Poisoned,
        ProtoErr.Timeout => ProtoErrorKind.Timeout,
        ProtoErr.Timer => ProtoErrorKind.Timer,
        ProtoErr.UrlParsing => ProtoErrorKind.UrlParsing,
        ProtoErr.Utf8 => ProtoErrorKind.Utf8,
        ProtoErr.ParseInt => ProtoErrorKind.ParseInt,
        ProtoErr.DecodeError => ProtoErrorKind.DecodeError,
        ProtoErr.DnsSecError => ProtoErrorKind.DnsSecError,
        ProtoErr.ParseError => ProtoErrorKind.ParseError,
        ProtoErr.LexerError => ProtoErrorKind.LexerError,
        ProtoErr.InvalidCharacter => ProtoErrorKind.InvalidCharacter,
        ProtoErr.InvalidEscape => ProtoErrorKind.InvalidEscape,
        ProtoErr.InvalidName => ProtoErrorKind.InvalidName,
        ProtoErr.InvalidLabel => ProtoErrorKind.InvalidLabel,
        ProtoErr.InvalidIpAddr => ProtoErrorKind.InvalidIpAddr,
        ProtoErr.NotEnoughBytes => ProtoErrorKind.NotEnoughBytes,
        ProtoErr.OutOfMemory => ProtoErrorKind.OutOfMemory,
        ProtoErr.BufferTooSmall => ProtoErrorKind.BufferTooSmall,
        ProtoErr.CompressionLoop => ProtoErrorKind.CompressionLoop,
        ProtoErr.InvalidBitMap => ProtoErrorKind.InvalidBitMap,
        ProtoErr.InvalidSvcParam => ProtoErrorKind.InvalidSvcParam,
        ProtoErr.InvalidCaaTag => ProtoErrorKind.InvalidCaaTag,
        ProtoErr.InvalidEdnsOption => ProtoErrorKind.InvalidEdnsOption,
        ProtoErr.TrailingBytes => ProtoErrorKind.TrailingBytes,
        ProtoErr.Overflow => ProtoErrorKind.Overflow,
        else => ProtoErrorKind.DnsSecError,
    };
}
