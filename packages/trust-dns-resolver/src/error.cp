// Source: crates.io/trust-dns-resolver@0.23.2 (src/error.rs)
// Resolver error types: ResolveErr, ResolveErrorKind, NoRecordsFoundData, ResolveError,
// response-to-error classification, error specificity ordering, and retryability policy.

import { bytesEq } from "cap:bin";
import {
    ProtoErr,
    ProtoError,
    ProtoErrorKind,
    Query,
    ResponseCode,
    Record,
    RecordType,
    DnsResponse,
    fmtStrInto,
    fmtU64Into,
    protoErrToKind,
} from "trust-dns-proto";

const std = @import("std");

/// Maximum byte length of inline diagnostic error messages stored in `ResolveError`.
pub const MAX_RESOLVE_ERROR_MSG_LEN: usize = 256;

/// Error set returned by fallible resolver operations in pure CP.
pub error ResolveErr {
    Message,
    NoConnections,
    NoRecordsFound,
    Io,
    Proto,
    Timeout,
    InvalidName,
    InvalidConfig,
    ParseError,
    BufferTooSmall,
    OutOfMemory,
    DnssecFailed,
    MaxQueryDepth,
    UnsupportedRecordType,
    CacheMiss,
}

/// Discriminant identifying the category of a `ResolveError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ResolveErrorKind: u8 {
    /// Static or formatted diagnostic message.
    Message = 0,
    /// No upstream nameserver connections are available.
    NoConnections = 1,
    /// Upstream returned NXDOMAIN, empty NOERROR, or an error RCODE.
    NoRecordsFound = 2,
    /// Underlying I/O error (socket, file, or OS error).
    Io = 3,
    /// Protocol-level error from `trust-dns-proto`.
    Proto = 4,
    /// Request exceeded configured timeout.
    Timeout = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Message => "Message",
            .NoConnections => "NoConnections",
            .NoRecordsFound => "NoRecordsFound",
            .Io => "Io",
            .Proto => "Proto",
            .Timeout => "Timeout",
        };
    }

    pub fn toResolveErr(): ResolveErr {
        return switch (_) {
            .Message => ResolveErr.Message,
            .NoConnections => ResolveErr.NoConnections,
            .NoRecordsFound => ResolveErr.NoRecordsFound,
            .Io => ResolveErr.Io,
            .Proto => ResolveErr.Proto,
            .Timeout => ResolveErr.Timeout,
        };
    }
}

/// Structured negative-response metadata associated with `ResolveErrorKind.NoRecordsFound`.
pub struct NoRecordsFoundData {
    /// The DNS query for which no records were found.
    query: Query = Query.new();
    /// Optional authoritative SOA record returned in the authority section.
    soa: Record? = null;
    /// Negative TTL in seconds derived from SOA (present only if SOA was present and cacheable).
    negative_ttl: u32? = null;
    /// DNS response code (`NXDomain`, `NoError`, `ServFail`, `Refused`, etc.).
    response_code: ResponseCode = ResponseCode.NXDomain;
    /// Whether this negative response is trusted (authoritative SOA + server `trust_negative_responses`).
    trusted: bool = false;

    pub static fn init(
        query: Query,
        soa: Record?,
        negative_ttl: u32?,
        response_code: ResponseCode,
        trusted: bool,
    ): NoRecordsFoundData {
        return NoRecordsFoundData {
            query: query,
            soa: soa,
            negative_ttl: negative_ttl,
            response_code: response_code,
            trusted: trusted,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.soa != null) {
            _.soa.?.deinit(alloc);
            _.soa = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!NoRecordsFoundData {
        let cloned_soa: Record? = null;
        if (s := _.soa) {
            cloned_soa = s.clone(alloc) catch {
                return ResolveErr.OutOfMemory;
            };
        }
        return NoRecordsFoundData {
            query: _.query,
            soa: cloned_soa,
            negative_ttl: _.negative_ttl,
            response_code: _.response_code,
            trusted: _.trusted,
        };
    }

    pub fn getQuery(): Query {
        return _.query;
    }

    pub fn hasSoa(): bool {
        return _.soa != null;
    }

    pub fn getNegativeTtl(): u32? {
        return _.negative_ttl;
    }

    pub fn setNegativeTtl(*_, ttl: u32?) {
        _.negative_ttl = ttl;
    }

    pub fn getResponseCode(): ResponseCode {
        return _.response_code;
    }

    pub fn isTrusted(): bool {
        return _.trusted;
    }

    pub fn isNxDomain(): bool {
        return _.response_code.toU16() == (ResponseCode.NXDomain).toU16();
    }

    pub fn isNoData(): bool {
        return _.response_code.toU16() == (ResponseCode.NoError).toU16();
    }
}

/// Three-way comparison ordering used by `ResolveError.cmpSpecificity` and server ranking.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorOrdering: i8 {
    Less = -1,
    Equal = 0,
    Greater = 1,

    pub fn isLess(): bool {
        return _ == ErrorOrdering.Less;
    }

    pub fn isEqual(): bool {
        return _ == ErrorOrdering.Equal;
    }

    pub fn isGreater(): bool {
        return _ == ErrorOrdering.Greater;
    }
}

/// IO error classification mirrored from Rust `std::io::ErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ResolveIoKind: u8 {
    Other = 0,
    NotFound = 1,
    PermissionDenied = 2,
    ConnectionRefused = 3,
    ConnectionReset = 4,
    ConnectionAborted = 5,
    NotConnected = 6,
    AddrInUse = 7,
    AddrNotAvailable = 8,
    BrokenPipe = 9,
    TimedOut = 10,
    Interrupted = 11,
    InvalidInput = 12,
    InvalidData = 13,
    UnexpectedEof = 14,
    WouldBlock = 15,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Other => "other",
            .NotFound => "not found",
            .PermissionDenied => "permission denied",
            .ConnectionRefused => "connection refused",
            .ConnectionReset => "connection reset",
            .ConnectionAborted => "connection aborted",
            .NotConnected => "not connected",
            .AddrInUse => "address in use",
            .AddrNotAvailable => "address not available",
            .BrokenPipe => "broken pipe",
            .TimedOut => "timed out",
            .Interrupted => "interrupted",
            .InvalidInput => "invalid input",
            .InvalidData => "invalid data",
            .UnexpectedEof => "unexpected eof",
            .WouldBlock => "would block",
        };
    }
}

/// Rich error value produced by `trust-dns-resolver` operations.
pub struct ResolveError {
    kind: ResolveErrorKind = ResolveErrorKind.Message;
    msg_buf: [MAX_RESOLVE_ERROR_MSG_LEN]u8 = [0; MAX_RESOLVE_ERROR_MSG_LEN];
    msg_len: usize = 0;
    no_records: NoRecordsFoundData? = null;
    proto_kind: ProtoErrorKind? = null;
    io_kind: ResolveIoKind = ResolveIoKind.Other;

    /// Construct a `ResolveError` from a static or copied message string.
    pub static fn fromMessage(msg: []const u8): ResolveError {
        let e = ResolveError {
            kind: ResolveErrorKind.Message,
        };
        e.setMessageBytes(msg);
        return e;
    }

    /// Construct a `NoConnections` error when no upstream servers are reachable.
    pub static fn noConnections(): ResolveError {
        let e = ResolveError {
            kind: ResolveErrorKind.NoConnections,
        };
        e.setMessageBytes("no connections available");
        return e;
    }

    /// Construct a `Timeout` error.
    pub static fn timeout(): ResolveError {
        let e = ResolveError {
            kind: ResolveErrorKind.Timeout,
        };
        e.setMessageBytes("request timed out");
        return e;
    }

    /// Construct a `NoRecordsFound` error (NXDOMAIN, NODATA, or error RCODE).
    pub static fn nxError(
        query: Query,
        soa: Record?,
        negative_ttl: u32?,
        response_code: ResponseCode,
        trusted: bool,
    ): ResolveError {
        let e = ResolveError {
            kind: ResolveErrorKind.NoRecordsFound,
            no_records: NoRecordsFoundData.init(query, soa, negative_ttl, response_code, trusted),
        };
        e.setMessageBytes("no record found for query");
        return e;
    }

    /// Construct a `ResolveError` from a `ProtoError`.
    /// Maps `ProtoErrorKind.Timeout` directly to `ResolveErrorKind.Timeout` per upstream `From<ProtoError>`.
    pub static fn fromProtoError(proto_err: ProtoError): ResolveError {
        if (proto_err.getKind() == ProtoErrorKind.Timeout) {
            return ResolveError.timeout();
        }
        let e = ResolveError {
            kind: ResolveErrorKind.Proto,
            proto_kind: proto_err.getKind(),
        };
        e.setMessageBytes(proto_err.message());
        return e;
    }

    /// Construct a `ResolveError` from a `ProtoErr` error code.
    pub static fn fromProtoErr(err: ProtoErr): ResolveError {
        const pk = protoErrToKind(err);
        if (pk == ProtoErrorKind.Timeout) {
            return ResolveError.timeout();
        }
        let e = ResolveError {
            kind: ResolveErrorKind.Proto,
            proto_kind: pk,
        };
        e.setMessageBytes(pk.asStr());
        return e;
    }

    /// Construct a `ResolveError` from an I/O error kind and diagnostic message.
    /// Maps `ResolveIoKind.TimedOut` directly to `ResolveErrorKind.Timeout`.
    pub static fn fromIo(io_kind: ResolveIoKind, msg: []const u8): ResolveError {
        if (io_kind == ResolveIoKind.TimedOut) {
            return ResolveError.timeout();
        }
        let e = ResolveError {
            kind: ResolveErrorKind.Io,
            io_kind: io_kind,
        };
        if (msg.len > 0) {
            e.setMessageBytes(msg);
        } else {
            e.setMessageBytes(io_kind.asStr());
        }
        return e;
    }

    /// Construct a `ResolveError` from a `ResolveErr` tag.
    pub static fn fromResolveErr(err: ResolveErr): ResolveError {
        return switch (err) {
            ResolveErr.NoConnections => ResolveError.noConnections(),
            ResolveErr.Timeout => ResolveError.timeout(),
            ResolveErr.NoRecordsFound => ResolveError.nxError(
                Query.new(),
                null,
                null,
                ResponseCode.NXDomain,
                false,
            ),
            ResolveErr.Io => ResolveError.fromIo(ResolveIoKind.Other, "io error"),
            ResolveErr.Proto => ResolveError {
                kind: ResolveErrorKind.Proto,
                proto_kind: ProtoErrorKind.Message,
            },
            ResolveErr.InvalidName => ResolveError.fromMessage("invalid domain name"),
            ResolveErr.InvalidConfig => ResolveError.fromMessage("invalid resolver configuration"),
            ResolveErr.ParseError => ResolveError.fromMessage("configuration parse error"),
            ResolveErr.BufferTooSmall => ResolveError.fromMessage("buffer too small"),
            ResolveErr.OutOfMemory => ResolveError.fromMessage("out of memory"),
            ResolveErr.DnssecFailed => ResolveError.fromMessage("dnssec validation failed"),
            ResolveErr.MaxQueryDepth => ResolveError.fromMessage("max query depth exceeded"),
            ResolveErr.UnsupportedRecordType => ResolveError.fromMessage("unsupported record type"),
            ResolveErr.CacheMiss => ResolveError.fromMessage("cache miss"),
            ResolveErr.Message => ResolveError.fromMessage("resolver error"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.no_records != null) {
            _.no_records.?.deinit(alloc);
            _.no_records = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!ResolveError {
        let cloned_nr: NoRecordsFoundData? = null;
        if (nr := _.no_records) {
            cloned_nr = nr.clone(alloc)?;
        }
        return ResolveError {
            kind: _.kind,
            msg_buf: _.msg_buf,
            msg_len: _.msg_len,
            no_records: cloned_nr,
            proto_kind: _.proto_kind,
            io_kind: _.io_kind,
        };
    }

    fn setMessageBytes(*_, msg: []const u8) {
        const n = if (msg.len > MAX_RESOLVE_ERROR_MSG_LEN) MAX_RESOLVE_ERROR_MSG_LEN else msg.len;
        let i: usize = 0;
        while (i < n) {
            _.msg_buf[i] = msg[i];
            i += 1;
        }
        _.msg_len = n;
    }

    // --- Accessors & predicates ---

    pub fn getKind(): ResolveErrorKind {
        return _.kind;
    }

    pub fn message(): []const u8 {
        return _.msg_buf[0.._.msg_len];
    }

    pub fn isNoConnections(): bool {
        return _.kind == ResolveErrorKind.NoConnections;
    }

    pub fn isNoRecordsFound(): bool {
        return _.kind == ResolveErrorKind.NoRecordsFound;
    }

    pub fn isTimeout(): bool {
        return _.kind == ResolveErrorKind.Timeout;
    }

    pub fn isIo(): bool {
        return _.kind == ResolveErrorKind.Io;
    }

    pub fn isProto(): bool {
        return _.kind == ResolveErrorKind.Proto;
    }

    pub fn getIoKind(): ResolveIoKind {
        return _.io_kind;
    }

    pub fn getProtoKind(): ProtoErrorKind? {
        return _.proto_kind;
    }

    pub fn noRecordsData(*_): (*const NoRecordsFoundData)? {
        if (_.no_records != null) {
            return &_.no_records.?;
        }
        return null;
    }

    pub fn getResponseCode(): ResponseCode? {
        if (nr := _.no_records) {
            return nr.response_code;
        }
        return null;
    }

    pub fn getNegativeTtl(): u32? {
        if (nr := _.no_records) {
            return nr.negative_ttl;
        }
        return null;
    }

    pub fn setNegativeTtl(*_, ttl: u32?) {
        if (_.no_records != null) {
            _.no_records.?.negative_ttl = ttl;
        }
    }

    pub fn isTrustedNegative(): bool {
        if (nr := _.no_records) {
            return nr.trusted;
        }
        return false;
    }

    pub fn isNxDomain(): bool {
        if (nr := _.no_records) {
            return nr.isNxDomain();
        }
        return false;
    }

    /// Evaluate a `DnsResponse` and classify error RCODEs or empty NXDOMAIN/NOERROR responses
    /// into a `ResolveError`, matching `ResolveError::from_response` in `trust-dns-resolver`.
    /// Returns `null` if the response is a valid answer (or truncated response requiring TCP retry).
    pub static fn classifyResponse(
        alloc: std.mem.Allocator,
        response: *const DnsResponse,
        trust_nx: bool,
    ): ResolveErr!ResolveError? {
        const rcode = response.getResponseCode();
        const rcode_u16 = rcode.toU16();

        // Extract first query if present.
        let query = Query.new();
        const q_slice = response.queries();
        if (q_slice.len > 0) {
            query = q_slice[0];
        }

        // Extract first SOA record from authority section if present.
        let soa_opt: Record? = null;
        const ns_slice = response.nameServers();
        let i: usize = 0;
        while (i < ns_slice.len) {
            if (ns_slice[i].getRecordType().equals(RecordType.SOA)) {
                soa_opt = ns_slice[i].clone(alloc) catch {
                    return ResolveErr.OutOfMemory;
                };
                break;
            }
            i += 1;
        }

        const no_error_code = (ResponseCode.NoError).toU16();
        const nx_domain_code = (ResponseCode.NXDomain).toU16();

        // Non-NoError and non-NXDomain RCODEs (ServFail, Refused, FormErr, NotImp, BADVERS, etc.)
        if (rcode_u16 != no_error_code && rcode_u16 != nx_domain_code) {
            // Unknown high RCODEs (> 23) pass through like upstream ResponseCode::Unknown(_).
            if (rcode_u16 > 23) {
                if (soa_opt != null) {
                    soa_opt.?.deinit(alloc);
                }
                return null;
            }
            return ResolveError.nxError(query, soa_opt, null, rcode, false);
        }

        // NXDOMAIN or NoError with no answers and not truncated => negative response.
        if (response.answerCount() == 0 && !response.isTruncated()) {
            let neg_ttl: u32? = null;
            if (soa_rec := soa_opt) {
                if (rd := soa_rec.rdata) {
                    if (soa_data := rd.asSoa()) {
                        const soa_ttl = soa_rec.getTtl();
                        const soa_min = soa_data.minimum;
                        neg_ttl = if (soa_ttl < soa_min) soa_ttl else soa_min;
                    }
                }
            }
            const trusted = trust_nx && soa_opt != null;
            return ResolveError.nxError(query, soa_opt, neg_ttl, rcode, trusted);
        }

        if (soa_opt != null) {
            soa_opt.?.deinit(alloc);
        }
        return null;
    }

    /// Compare two errors to see which one is more specific (contains a server response or
    /// higher-priority diagnostic), matching `ResolveError::cmp_specificity`.
    /// Priority order: `NoRecordsFound` > `Io` > `Proto` > `Timeout` > others.
    pub fn cmpSpecificity(other: *const ResolveError): ErrorOrdering {
        const a_rank = errorSpecificityRank(_.kind);
        const b_rank = errorSpecificityRank(other.kind);
        if (a_rank > b_rank) {
            return ErrorOrdering.Greater;
        }
        if (a_rank < b_rank) {
            return ErrorOrdering.Less;
        }
        return ErrorOrdering.Equal;
    }

    /// Returns `true` if the error is transient and eligible for retry (`RetryableError::should_retry`).
    pub fn shouldRetry(): bool {
        return switch (_.kind) {
            .Message => false,
            .NoConnections => false,
            .NoRecordsFound => false,
            .Io => true,
            .Proto => true,
            .Timeout => true,
        };
    }

    /// Returns `true` if a query attempt was actually sent (`RetryableError::attempted`).
    /// A `ProtoErrorKind.Busy` error does not count as an attempt.
    pub fn attempted(): bool {
        if (_.kind == ResolveErrorKind.Proto) {
            if (pk := _.proto_kind) {
                return pk != ProtoErrorKind.Busy;
            }
        }
        return true;
    }

    /// Format a human-readable diagnostic string into `dst`.
    pub fn formatInto(dst: []u8): ResolveErr![]const u8 {
        if (dst.len < 64) {
            return ResolveErr.BufferTooSmall;
        }
        let pos: usize = 0;
        switch (_.kind) {
            .Message => {
                pos = fmtStrInto(dst, pos, _.message());
            },
            .NoConnections => {
                pos = fmtStrInto(dst, pos, "No connections available");
            },
            .NoRecordsFound => {
                pos = fmtStrInto(dst, pos, "no record found");
                if (nr := _.no_records) {
                    pos = fmtStrInto(dst, pos, " (rcode=");
                    pos = fmtU64Into(dst, pos, nr.response_code.toU16() as u64);
                    if (ttl := nr.negative_ttl) {
                        pos = fmtStrInto(dst, pos, ", neg_ttl=");
                        pos = fmtU64Into(dst, pos, ttl as u64);
                    }
                    if (nr.trusted) {
                        pos = fmtStrInto(dst, pos, ", trusted");
                    }
                    pos = fmtStrInto(dst, pos, ")");
                }
            },
            .Io => {
                pos = fmtStrInto(dst, pos, "io error: ");
                pos = fmtStrInto(dst, pos, _.message());
            },
            .Proto => {
                pos = fmtStrInto(dst, pos, "proto error: ");
                pos = fmtStrInto(dst, pos, _.message());
            },
            .Timeout => {
                pos = fmtStrInto(dst, pos, "request timed out");
            },
        }
        return dst[0..pos];
    }

    pub fn equals(other: *const ResolveError): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == ResolveErrorKind.NoRecordsFound) {
            if (a := _.no_records) {
                if (b := other.no_records) {
                    return a.response_code.toU16() == b.response_code.toU16()
                        && a.trusted == b.trusted
                        && a.query.toLower().equals(b.query.toLower());
                }
                return false;
            }
            return other.no_records == null;
        }
        if (_.kind == ResolveErrorKind.Io) {
            return _.io_kind == other.io_kind;
        }
        if (_.kind == ResolveErrorKind.Proto) {
            return _.proto_kind == other.proto_kind;
        }
        return bytesEq(_.message(), other.message());
    }
}

/// Rank helper for `ResolveError.cmpSpecificity`.
pub fn errorSpecificityRank(kind: ResolveErrorKind): u8 {
    return switch (kind) {
        .NoRecordsFound => 4,
        .Io => 3,
        .Proto => 2,
        .Timeout => 1,
        .Message => 0,
        .NoConnections => 0,
    };
}

/// Check whether a `ResponseCode` is a hard server error that should be retried on other servers.
pub fn isRetryableRcode(rcode: ResponseCode): bool {
    const code = rcode.toU16();
    // ServFail (2), Refused (5), FormErr (1), NotImp (4), BADVERS (16)
    return code == 2 || code == 5 || code == 1 || code == 4 || code == 16;
}
