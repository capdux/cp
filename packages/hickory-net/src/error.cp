// Error types for hickory-net: NetError, ProofError, ProofErrorKind, DoqErrorCode (src/error.rs, dnssec/error.rs, quic/quic_stream.rs).

const std = @import("std");
import { strEq } from "cap:ascii";

/// Low-level CP error set returned by fallible hickory-net operations.
pub error DnsNetErr {
    Timeout,
    IoError,
    ConnectionClosed,
    MessageTooShort,
    InvalidLabel,
    CompressionLoop,
    InvalidName,
    InvalidResponse,
    InvalidQueryId,
    TruncatedMessage,
    MaxActiveRequests,
    BufferFull,
    NoRecordsFound,
    NxDomain,
    DnssecProofFailed,
    Nsec3IterationLimit,
    InvalidSignature,
    ExpiredSignature,
    InvalidHttpHeader,
    InvalidContentType,
    InvalidBase64Url,
    DoqProtocolError,
    TlsHandshakeFailed,
    MulticastBindFailed,
    InvalidSocketAddr,
    OutOfMemory,
}

/// DNS Response Code (RFC 1035 / RFC 6895 RCODE).
pub enum ResponseCode: u16 {
    NoError = 0,
    FormErr = 1,
    ServFail = 2,
    NXDomain = 3,
    NotImp = 4,
    Refused = 5,
    YXDomain = 6,
    YXRRSet = 7,
    NXRRSet = 8,
    NotAuth = 9,
    NotZone = 10,
    BADVERS = 16,
    BADKEY = 17,
    BADTIME = 18,
    BADMODE = 19,
    BADNAME = 20,
    BADALG = 21,
    BADTRUNC = 22,
    BADCOOKIE = 23,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .NoError => "NOERROR",
            .FormErr => "FORMERR",
            .ServFail => "SERVFAIL",
            .NXDomain => "NXDOMAIN",
            .NotImp => "NOTIMP",
            .Refused => "REFUSED",
            .YXDomain => "YXDOMAIN",
            .YXRRSet => "YXRRSET",
            .NXRRSet => "NXRRSET",
            .NotAuth => "NOTAUTH",
            .NotZone => "NOTZONE",
            .BADVERS => "BADVERS",
            .BADKEY => "BADKEY",
            .BADTIME => "BADTIME",
            .BADMODE => "BADMODE",
            .BADNAME => "BADNAME",
            .BADALG => "BADALG",
            .BADTRUNC => "BADTRUNC",
            .BADCOOKIE => "BADCOOKIE",
        };
    }

    pub static fn fromU16(v: u16): ResponseCode {
        return switch (v) {
            0 => .NoError,
            1 => .FormErr,
            2 => .ServFail,
            3 => .NXDomain,
            4 => .NotImp,
            5 => .Refused,
            6 => .YXDomain,
            7 => .YXRRSet,
            8 => .NXRRSet,
            9 => .NotAuth,
            10 => .NotZone,
            16 => .BADVERS,
            17 => .BADKEY,
            18 => .BADTIME,
            19 => .BADMODE,
            20 => .BADNAME,
            21 => .BADALG,
            22 => .BADTRUNC,
            23 => .BADCOOKIE,
            else => .ServFail,
        };
    }

    pub fn isError(): bool { return _ != .NoError; }
}

/// DNSSEC proof verification state (RFC 4035).
pub enum Proof: u8 {
    Secure = 0,
    Insecure = 1,
    Bogus = 2,
    Indeterminate = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Secure => "secure",
            .Insecure => "insecure",
            .Bogus => "bogus",
            .Indeterminate => "indeterminate",
        };
    }

    pub fn isSecure(): bool { return _ == .Secure; }
    pub fn isBogus(): bool { return _ == .Bogus; }
    pub fn isInsecure(): bool { return _ == .Insecure; }
}

/// Detailed DNSSEC proof error categories (src/dnssec/error.rs `ProofErrorKind`).
pub enum ProofErrorKind: u8 {
    DsResponseNsec,
    DsRecordsAbsent,
    DsHasNoDnskeyProof,
    DnskeysHasNoDnskeyProof,
    DnskeyNotFound,
    RrsigsNotPresent,
    RrsigVerifyFailed,
    NsecProofFailed,
    Nsec3ProofFailed,
    Nsec3IterationLimitExceeded,
    SignatureExpired,
    SignatureNotYetValid,
    UnsupportedAlgorithm,
    UnsupportedDigestType,
    NoTrustAnchor,
    CnameLoop,
    MaxValidationDepthExceeded,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .DsResponseNsec => "ds_response_nsec",
            .DsRecordsAbsent => "ds_records_absent",
            .DsHasNoDnskeyProof => "ds_has_no_dnskey_proof",
            .DnskeysHasNoDnskeyProof => "dnskeys_has_no_dnskey_proof",
            .DnskeyNotFound => "dnskey_not_found",
            .RrsigsNotPresent => "rrsigs_not_present",
            .RrsigVerifyFailed => "rrsig_verify_failed",
            .NsecProofFailed => "nsec_proof_failed",
            .Nsec3ProofFailed => "nsec3_proof_failed",
            .Nsec3IterationLimitExceeded => "nsec3_iteration_limit_exceeded",
            .SignatureExpired => "signature_expired",
            .SignatureNotYetValid => "signature_not_yet_valid",
            .UnsupportedAlgorithm => "unsupported_algorithm",
            .UnsupportedDigestType => "unsupported_digest_type",
            .NoTrustAnchor => "no_trust_anchor",
            .CnameLoop => "cname_loop",
            .MaxValidationDepthExceeded => "max_validation_depth_exceeded",
        };
    }
}

/// Structured DNSSEC proof verification error (src/dnssec/error.rs `ProofError`).
pub struct ProofError {
    proof: Proof = .Bogus,
    kind: ProofErrorKind = .RrsigVerifyFailed,
    detail: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, proof: Proof, kind: ProofErrorKind, detail: []const u8): !ProofError {
        return ProofError{
            proof: proof,
            kind: kind,
            detail: unsafe { alloc.dupe(u8, detail) }?,
        };
    }

    pub static fn dsShouldExist(alloc: std.mem.Allocator, zone: []const u8): !ProofError {
        const msg = std.fmt.allocPrint(alloc, "DS record should exist for zone '{s}'", .{zone})?;
        return ProofError{ proof: .Bogus, kind: .DsRecordsAbsent, detail: msg };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) { unsafe { alloc.free(_.detail); } _.detail = []; }
    }

    pub fn getProof(): Proof { return _.proof; }
    pub fn getKind(): ProofErrorKind { return _.kind; }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "DNSSEC proof error ({s}/{s}): {s}", .{
            _.proof.asStr(), _.kind.asStr(), _.detail,
        });
    }
}

/// RFC 9250 Section 4.3 DNS-over-QUIC error codes (src/quic/quic_stream.rs `DoqErrorCode`).
pub enum DoqErrorCode: u32 {
    NoError = 0x0,
    InternalError = 0x1,
    ProtocolError = 0x2,
    RequestCancelled = 0x3,
    ExcessiveLoad = 0x4,
    UnspecifiedError = 0x5,
    ErrorReserved = 0xd098ea5e,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .NoError => "DOQ_NO_ERROR",
            .InternalError => "DOQ_INTERNAL_ERROR",
            .ProtocolError => "DOQ_PROTOCOL_ERROR",
            .RequestCancelled => "DOQ_REQUEST_CANCELLED",
            .ExcessiveLoad => "DOQ_EXCESSIVE_LOAD",
            .UnspecifiedError => "DOQ_UNSPECIFIED_ERROR",
            .ErrorReserved => "DOQ_ERROR_RESERVED",
        };
    }

    pub static fn fromU32(code: u32): DoqErrorCode {
        return switch (code) {
            0x0 => .NoError,
            0x1 => .InternalError,
            0x2 => .ProtocolError,
            0x3 => .RequestCancelled,
            0x4 => .ExcessiveLoad,
            0x5 => .UnspecifiedError,
            else => .UnspecifiedError,
        };
    }
}

/// Top-level `NetError` category (src/error.rs `NetError`).
pub enum NetErrorKind: u8 {
    Busy,
    Canceled,
    ConnectionClosed,
    Timeout,
    Io,
    Proto,
    NoRecordsFound,
    NxDomain,
    DnssecProof,
    Http,
    H2,
    H3,
    Quic,
    Tls,
    Mdns,
    Message,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Busy => "busy",
            .Canceled => "canceled",
            .ConnectionClosed => "connection_closed",
            .Timeout => "timeout",
            .Io => "io",
            .Proto => "proto",
            .NoRecordsFound => "no_records_found",
            .NxDomain => "nx_domain",
            .DnssecProof => "dnssec_proof",
            .Http => "http",
            .H2 => "h2",
            .H3 => "h3",
            .Quic => "quic",
            .Tls => "tls",
            .Mdns => "mdns",
            .Message => "message",
        };
    }
}

/// Structured networking error matching `hickory_net::NetError` predicates.
pub struct NetError {
    kind: NetErrorKind = .Message,
    response_code: ResponseCode? = null,
    negative_ttl: u32? = null,
    message: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, kind: NetErrorKind, msg: []const u8): !NetError {
        return NetError{
            kind: kind,
            message: unsafe { alloc.dupe(u8, msg) }?,
        };
    }

    pub static fn nxDomain(alloc: std.mem.Allocator, qname: []const u8, ttl: u32?): !NetError {
        return NetError{
            kind: .NxDomain,
            response_code: .NXDomain,
            negative_ttl: ttl,
            message: std.fmt.allocPrint(alloc, "NXDOMAIN for {s}", .{qname})?,
        };
    }

    pub static fn noRecordsFound(alloc: std.mem.Allocator, qname: []const u8, ttl: u32?): !NetError {
        return NetError{
            kind: .NoRecordsFound,
            response_code: .NoError,
            negative_ttl: ttl,
            message: std.fmt.allocPrint(alloc, "no records found for {s}", .{qname})?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { unsafe { alloc.free(_.message); } _.message = []; }
    }

    pub fn isNxDomain(): bool { return _.kind == .NxDomain; }
    pub fn isNoRecordsFound(): bool { return _.kind == .NoRecordsFound; }
    pub fn isConnectionClosed(): bool { return _.kind == .ConnectionClosed; }
    pub fn isTimeout(): bool { return _.kind == .Timeout; }
    pub fn isTransportError(): bool {
        return _.kind == .Io || _.kind == .Timeout || _.kind == .ConnectionClosed ||
            _.kind == .H2 || _.kind == .H3 || _.kind == .Quic || _.kind == .Tls;
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "hickory-net error [{s}]: {s}", .{ _.kind.asStr(), _.message });
    }
}
