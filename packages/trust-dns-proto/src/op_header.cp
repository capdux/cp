// Source: crates.io/trust-dns-proto@0.23.2 (src/op/header.rs, src/op/op_code.rs, src/op/response_code.rs)
// DNS DnsMessage Header (RFC 1035 §4.1.1, RFC 4035 AD/CD, RFC 6891 Extended RCODE), OpCode, ResponseCode, Flags, HeaderCounts.

import { bytesEq, readU16BE, writeU16BE } from "cap:bin";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { BinEncoder, BinDecoder } from "./serialize_binary.cp";

const std = @import("std");

/// Fixed DNS header wire length in bytes (RFC 1035 §4.1.1).
pub const DNS_HEADER_LEN: usize = 12;

/// Bitmasks for the 16-bit DNS header flags field (bytes 2..4).
pub const HEADER_FLAG_QR: u16 = 0x8000;
pub const HEADER_FLAG_OPCODE_MASK: u16 = 0x7800;
pub const HEADER_FLAG_OPCODE_SHIFT: u4 = 11;
pub const HEADER_FLAG_AA: u16 = 0x0400;
pub const HEADER_FLAG_TC: u16 = 0x0200;
pub const HEADER_FLAG_RD: u16 = 0x0100;
pub const HEADER_FLAG_RA: u16 = 0x0080;
pub const HEADER_FLAG_Z: u16 = 0x0040;
pub const HEADER_FLAG_AD: u16 = 0x0020;
pub const HEADER_FLAG_CD: u16 = 0x0010;
pub const HEADER_FLAG_RCODE_MASK: u16 = 0x000F;

/// Extended RCODE high-8-bits shift (RFC 6891 §6.1.3).
pub const EXTENDED_RCODE_SHIFT: u4 = 4;
pub const HEADER_RCODE_LOW_MASK: u16 = 0x000F;

// ============================================================================
// MessageType (QR bit)
// ============================================================================

/// DNS DnsMessage Type: Query (QR=0) or Response (QR=1).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MessageType: u8 {
    /// Client request (standard query, dynamic update, notify, etc.).
    Query = 0,
    /// Server or resolver response.
    Response = 1,

    pub static fn fromBit(is_response: bool): MessageType {
        return if (is_response) MessageType.Response else MessageType.Query;
    }

    pub static fn fromU8(val: u8): ProtoErr!MessageType {
        return switch (val) {
            0 => MessageType.Query,
            1 => MessageType.Response,
            else => error.DecodeError,
        };
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Query => 0,
            .Response => 1,
        };
    }

    pub fn isQuery(): bool {
        return _ == MessageType.Query;
    }

    pub fn isResponse(): bool {
        return _ == MessageType.Response;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Query => "QUERY",
            .Response => "RESPONSE",
        };
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        const s = _.asStr();
        if (dst.len < s.len) {
            return error.BufferTooSmall;
        }
        const pos = fmtStrInto(dst, 0, s);
        return dst[0..pos];
    }
}

// ============================================================================
// OpCode (RFC 1035 / RFC 1996 / RFC 2136)
// ============================================================================

/// Operation code specifying the kind of query in a DNS message (4-bit field).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OpCode: u8 {
    /// Query request (RFC 1035).
    Query = 0,
    /// Server status request (RFC 1035).
    Status = 2,
    /// Notify of zone change (RFC 1996).
    Notify = 4,
    /// Dynamic update request (RFC 2136).
    Update = 5,

    pub static fn fromU8(val: u8): ProtoErr!OpCode {
        return switch (val) {
            0 => OpCode.Query,
            2 => OpCode.Status,
            4 => OpCode.Notify,
            5 => OpCode.Update,
            else => error.DecodeError,
        };
    }

    /// Lenient conversion mapping unknown/obsolete opcodes (e.g. IQUERY=1) to `OpCode.Query`
    /// or returning an error when strict validation is required.
    pub static fn fromU8Strict(val: u8): ProtoErr!OpCode {
        return OpCode.fromU8(val);
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Query => 0,
            .Status => 2,
            .Notify => 4,
            .Update => 5,
        };
    }

    pub fn isQuery(): bool { return _ == OpCode.Query; }
    pub fn isStatus(): bool { return _ == OpCode.Status; }
    pub fn isNotify(): bool { return _ == OpCode.Notify; }
    pub fn isUpdate(): bool { return _ == OpCode.Update; }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Query => "QUERY",
            .Status => "STATUS",
            .Notify => "NOTIFY",
            .Update => "UPDATE",
        };
    }

    pub static fn fromStr(s: []const u8): ProtoErr!OpCode {
        if (bytesEq(s, "QUERY") || bytesEq(s, "query")) { return OpCode.Query; }
        if (bytesEq(s, "STATUS") || bytesEq(s, "status")) { return OpCode.Status; }
        if (bytesEq(s, "NOTIFY") || bytesEq(s, "notify")) { return OpCode.Notify; }
        if (bytesEq(s, "UPDATE") || bytesEq(s, "update")) { return OpCode.Update; }
        return error.ParseError;
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        const s = _.asStr();
        if (dst.len < s.len) {
            return error.BufferTooSmall;
        }
        const pos = fmtStrInto(dst, 0, s);
        return dst[0..pos];
    }
}

// ============================================================================
// ResponseCode (RFC 1035, RFC 2136, RFC 6891, RFC 8945, RFC 7873)
// ============================================================================

/// DNS Response Code (4-bit base RCODE + 8-bit EDNS extended RCODE = 12-bit space,
/// plus 16-bit TSIG/OPT extended error codes).
@[Copy, Clone, Debug]
pub enum ResponseCode {
    /// 0: No Error (RFC 1035).
    NoError: void,
    /// 1: Format Error (RFC 1035).
    FormErr: void,
    /// 2: Server Failure (RFC 1035).
    ServFail: void,
    /// 3: Non-Existent Domain (RFC 1035).
    NXDomain: void,
    /// 4: Not Implemented (RFC 1035).
    NotImp: void,
    /// 5: Query Refused (RFC 1035).
    Refused: void,
    /// 6: Name Exists when it should not (RFC 2136).
    YXDomain: void,
    /// 7: RR Set Exists when it should not (RFC 2136).
    YXRRSet: void,
    /// 8: RR Set that should exist does not (RFC 2136).
    NXRRSet: void,
    /// 9: Server Not Authoritative for zone (RFC 2136) or Not Authorized (RFC 8945).
    NotAuth: void,
    /// 10: Name not contained in zone (RFC 2136).
    NotZone: void,
    /// 16: Bad OPT Version (RFC 6891) / TSIG Signature Failure (RFC 8945).
    BADVERS: void,
    /// 16 (TSIG context): TSIG Signature Failure (RFC 8945).
    BADSIG: void,
    /// 17: Key not recognized (RFC 8945).
    BADKEY: void,
    /// 18: Signature out of time window (RFC 8945).
    BADTIME: void,
    /// 19: Bad TKEY Mode (RFC 2930).
    BADMODE: void,
    /// 20: Duplicate key name (RFC 2930).
    BADNAME: void,
    /// 21: Algorithm not supported (RFC 2930).
    BADALG: void,
    /// 22: Bad Truncation (RFC 4635).
    BADTRUNC: void,
    /// 23: Bad/missing Server Cookie (RFC 7873).
    BADCOOKIE: void,
    /// Unassigned or private-use RCODE value.
    Unknown: u16,

    /// Construct a `ResponseCode` from a 16-bit integer (base 4-bit or EDNS/TSIG extended).
    pub static fn fromU16(val: u16): ResponseCode {
        return switch (val) {
            0 => ResponseCode.NoError,
            1 => ResponseCode.FormErr,
            2 => ResponseCode.ServFail,
            3 => ResponseCode.NXDomain,
            4 => ResponseCode.NotImp,
            5 => ResponseCode.Refused,
            6 => ResponseCode.YXDomain,
            7 => ResponseCode.YXRRSet,
            8 => ResponseCode.NXRRSet,
            9 => ResponseCode.NotAuth,
            10 => ResponseCode.NotZone,
            16 => ResponseCode.BADVERS,
            17 => ResponseCode.BADKEY,
            18 => ResponseCode.BADTIME,
            19 => ResponseCode.BADMODE,
            20 => ResponseCode.BADNAME,
            21 => ResponseCode.BADALG,
            22 => ResponseCode.BADTRUNC,
            23 => ResponseCode.BADCOOKIE,
            else => ResponseCode { Unknown: val },
        };
    }

    /// Construct from high 8 bits (EDNS OPT TTL upper byte) and low 4 bits (Header RCODE).
    pub static fn fromParts(hi: u8, lo: u8): ResponseCode {
        const combined: u16 = ((hi as u16) << 4) | ((lo as u16) & 0x000F);
        return ResponseCode.fromU16(combined);
    }

    /// Convert to 16-bit wire value.
    pub fn toU16(): u16 {
        return switch (_) {
            .NoError => 0,
            .FormErr => 1,
            .ServFail => 2,
            .NXDomain => 3,
            .NotImp => 4,
            .Refused => 5,
            .YXDomain => 6,
            .YXRRSet => 7,
            .NXRRSet => 8,
            .NotAuth => 9,
            .NotZone => 10,
            .BADVERS => 16,
            .BADSIG => 16,
            .BADKEY => 17,
            .BADTIME => 18,
            .BADMODE => 19,
            .BADNAME => 20,
            .BADALG => 21,
            .BADTRUNC => 22,
            .BADCOOKIE => 23,
            .Unknown => |v| v,
        };
    }

    /// Return the low 4 bits stored in the DNS Header flags field.
    pub fn low(): u8 {
        return (_.toU16() & 0x000F) as u8;
    }

    /// Return the high 8 bits stored in the EDNS0 OPT pseudo-RR TTL upper byte.
    pub fn high(): u8 {
        return ((_.toU16() >> 4) & 0x00FF) as u8;
    }

    /// Whether this response code requires an EDNS0 OPT record to transmit its high bits.
    pub fn isExtended(): bool {
        return _.toU16() > 15;
    }

    /// True if this is `NoError`.
    pub fn isNoError(): bool {
        return _.toU16() == 0;
    }

    /// True if this is `NXDomain`.
    pub fn isNxDomain(): bool {
        return _.toU16() == 3;
    }

    /// True if this is a transient server error suitable for retry (`ServFail`, `Refused`, `BADCOOKIE`).
    pub fn isRetryable(): bool {
        const v = _.toU16();
        return v == 2 || v == 5 || v == 23;
    }

    /// True if this is a TSIG/SIG0 authentication failure code (16..22).
    pub fn isAuthFailure(): bool {
        const v = _.toU16();
        return v >= 16 && v <= 22;
    }

    /// True if this is an RFC 2136 Dynamic Update response code (6..10).
    pub fn isUpdateCode(): bool {
        const v = _.toU16();
        return v >= 6 && v <= 10;
    }

    pub fn equals(other: ResponseCode): bool {
        return _.toU16() == other.toU16();
    }

    /// Short mnemonic string (e.g. `"NOERROR"`, `"NXDOMAIN"`, `"SERVFAIL"`).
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
            .BADSIG => "BADSIG",
            .BADKEY => "BADKEY",
            .BADTIME => "BADTIME",
            .BADMODE => "BADMODE",
            .BADNAME => "BADNAME",
            .BADALG => "BADALG",
            .BADTRUNC => "BADTRUNC",
            .BADCOOKIE => "BADCOOKIE",
            .Unknown => "UNKNOWN",
        };
    }

    /// Human-readable description matching upstream `trust-dns-proto` Display impl.
    pub fn toDescription(): []const u8 {
        return switch (_) {
            .NoError => "No Error",
            .FormErr => "Form Error",
            .ServFail => "Server Failure",
            .NXDomain => "Non-Existent Domain",
            .NotImp => "Not Implemented",
            .Refused => "Query Refused",
            .YXDomain => "Name should not exist",
            .YXRRSet => "RR Set should not exist",
            .NXRRSet => "RR Set does not exist",
            .NotAuth => "Not authorized",
            .NotZone => "Name not in zone",
            .BADVERS => "Bad OPT Version",
            .BADSIG => "TSIG Signature Failure",
            .BADKEY => "Key not recognized",
            .BADTIME => "Signature out of time window",
            .BADMODE => "Bad TKEY Mode",
            .BADNAME => "Duplicate key name",
            .BADALG => "Algorithm not supported",
            .BADTRUNC => "Bad Truncation",
            .BADCOOKIE => "Bad/missing Server Cookie",
            .Unknown => "Unknown Error",
        };
    }

    pub static fn fromStr(s: []const u8): ProtoErr!ResponseCode {
        if (bytesEq(s, "NOERROR") || bytesEq(s, "NoError")) { return ResponseCode.NoError; }
        if (bytesEq(s, "FORMERR") || bytesEq(s, "FormErr")) { return ResponseCode.FormErr; }
        if (bytesEq(s, "SERVFAIL") || bytesEq(s, "ServFail")) { return ResponseCode.ServFail; }
        if (bytesEq(s, "NXDOMAIN") || bytesEq(s, "NXDomain")) { return ResponseCode.NXDomain; }
        if (bytesEq(s, "NOTIMP") || bytesEq(s, "NotImp")) { return ResponseCode.NotImp; }
        if (bytesEq(s, "REFUSED") || bytesEq(s, "Refused")) { return ResponseCode.Refused; }
        if (bytesEq(s, "YXDOMAIN") || bytesEq(s, "YXDomain")) { return ResponseCode.YXDomain; }
        if (bytesEq(s, "YXRRSET") || bytesEq(s, "YXRRSet")) { return ResponseCode.YXRRSet; }
        if (bytesEq(s, "NXRRSET") || bytesEq(s, "NXRRSet")) { return ResponseCode.NXRRSet; }
        if (bytesEq(s, "NOTAUTH") || bytesEq(s, "NotAuth")) { return ResponseCode.NotAuth; }
        if (bytesEq(s, "NOTZONE") || bytesEq(s, "NotZone")) { return ResponseCode.NotZone; }
        if (bytesEq(s, "BADVERS")) { return ResponseCode.BADVERS; }
        if (bytesEq(s, "BADSIG")) { return ResponseCode.BADSIG; }
        if (bytesEq(s, "BADKEY")) { return ResponseCode.BADKEY; }
        if (bytesEq(s, "BADTIME")) { return ResponseCode.BADTIME; }
        if (bytesEq(s, "BADMODE")) { return ResponseCode.BADMODE; }
        if (bytesEq(s, "BADNAME")) { return ResponseCode.BADNAME; }
        if (bytesEq(s, "BADALG")) { return ResponseCode.BADALG; }
        if (bytesEq(s, "BADTRUNC")) { return ResponseCode.BADTRUNC; }
        if (bytesEq(s, "BADCOOKIE")) { return ResponseCode.BADCOOKIE; }
        return error.ParseError;
    }

    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        switch (_) {
            .Unknown => |v| {
                if (dst.len < 16) {
                    return error.BufferTooSmall;
                }
                let pos = fmtStrInto(dst, 0, "RCODE(");
                pos = fmtU64Into(dst, pos, v as u64);
                pos = fmtStrInto(dst, pos, ")");
                return dst[0..pos];
            },
            else => {
                const s = _.asStr();
                if (dst.len < s.len) {
                    return error.BufferTooSmall;
                }
                const pos = fmtStrInto(dst, 0, s);
                return dst[0..pos];
            },
        }
    }
}

// ============================================================================
// HeaderFlags (AA, TC, RD, RA, AD, CD)
// ============================================================================

/// Boolean flags carried in the DNS header (dig-style formatting: `RD,AA,RA;`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HeaderFlags {
    authoritative: bool = false;
    truncation: bool = false;
    recursion_desired: bool = false;
    recursion_available: bool = false;
    authentic_data: bool = false;
    checking_disabled: bool = false;

    pub static fn empty(): HeaderFlags {
        return HeaderFlags {};
    }

    pub static fn fromBits(bits: u16): HeaderFlags {
        return HeaderFlags {
            authoritative: (bits & HEADER_FLAG_AA) != 0,
            truncation: (bits & HEADER_FLAG_TC) != 0,
            recursion_desired: (bits & HEADER_FLAG_RD) != 0,
            recursion_available: (bits & HEADER_FLAG_RA) != 0,
            authentic_data: (bits & HEADER_FLAG_AD) != 0,
            checking_disabled: (bits & HEADER_FLAG_CD) != 0,
        };
    }

    pub fn toBits(): u16 {
        let bits: u16 = 0;
        if (_.authoritative) { bits |= HEADER_FLAG_AA; }
        if (_.truncation) { bits |= HEADER_FLAG_TC; }
        if (_.recursion_desired) { bits |= HEADER_FLAG_RD; }
        if (_.recursion_available) { bits |= HEADER_FLAG_RA; }
        if (_.authentic_data) { bits |= HEADER_FLAG_AD; }
        if (_.checking_disabled) { bits |= HEADER_FLAG_CD; }
        return bits;
    }

    pub fn isAuthoritative(): bool { return _.authoritative; }
    pub fn isTruncated(): bool { return _.truncation; }
    pub fn isRecursionDesired(): bool { return _.recursion_desired; }
    pub fn isRecursionAvailable(): bool { return _.recursion_available; }
    pub fn isAuthenticData(): bool { return _.authentic_data; }
    pub fn isCheckingDisabled(): bool { return _.checking_disabled; }

    pub fn anySet(): bool {
        return _.toBits() != 0;
    }

    /// Format flags in `dig` style (e.g. `"RD,AA,RA"`).
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 24) {
            return error.BufferTooSmall;
        }
        let pos: usize = 0;
        let first = true;
        if (_.recursion_desired) {
            pos = fmtStrInto(dst, pos, "RD");
            first = false;
        }
        if (_.truncation) {
            if (!first) { pos = fmtStrInto(dst, pos, ","); }
            pos = fmtStrInto(dst, pos, "TC");
            first = false;
        }
        if (_.authoritative) {
            if (!first) { pos = fmtStrInto(dst, pos, ","); }
            pos = fmtStrInto(dst, pos, "AA");
            first = false;
        }
        if (_.recursion_available) {
            if (!first) { pos = fmtStrInto(dst, pos, ","); }
            pos = fmtStrInto(dst, pos, "RA");
            first = false;
        }
        if (_.authentic_data) {
            if (!first) { pos = fmtStrInto(dst, pos, ","); }
            pos = fmtStrInto(dst, pos, "AD");
            first = false;
        }
        if (_.checking_disabled) {
            if (!first) { pos = fmtStrInto(dst, pos, ","); }
            pos = fmtStrInto(dst, pos, "CD");
        }
        return dst[0..pos];
    }
}

// ============================================================================
// HeaderCounts (QDCOUNT / ANCOUNT / NSCOUNT / ARCOUNT)
// ============================================================================

/// Section record counts stored in bytes 4..12 of a DNS header.
/// For RFC 2136 Dynamic Updates these correspond to ZCOUNT, PRCOUNT, UPCOUNT, ADCOUNT.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HeaderCounts {
    /// QDCOUNT (queries) or ZCOUNT (zones in UPDATE).
    queries: u16 = 0;
    /// ANCOUNT (answers) or PRCOUNT (prerequisites in UPDATE).
    answers: u16 = 0;
    /// NSCOUNT (authority/name servers) or UPCOUNT (updates in UPDATE).
    authorities: u16 = 0;
    /// ARCOUNT (additionals) or ADCOUNT (additionals in UPDATE).
    additionals: u16 = 0;

    pub static fn zero(): HeaderCounts {
        return HeaderCounts {};
    }

    pub static fn init(queries: u16, answers: u16, authorities: u16, additionals: u16): HeaderCounts {
        return HeaderCounts {
            queries: queries,
            answers: answers,
            authorities: authorities,
            additionals: additionals,
        };
    }

    pub fn totalRecords(): usize {
        return (_.answers as usize) + (_.authorities as usize) + (_.additionals as usize);
    }

    pub fn totalEntries(): usize {
        return (_.queries as usize) + _.totalRecords();
    }

    pub fn isEmpty(): bool {
        return _.queries == 0 && _.answers == 0 && _.authorities == 0 && _.additionals == 0;
    }

    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.queries)?;
        encoder.emitU16(_.answers)?;
        encoder.emitU16(_.authorities)?;
        return encoder.emitU16(_.additionals);
    }

    pub static fn read(decoder: *BinDecoder): ProtoErr!HeaderCounts {
        const q = (decoder.readU16()?).unverified();
        const an = (decoder.readU16()?).unverified();
        const ns = (decoder.readU16()?).unverified();
        const ar = (decoder.readU16()?).unverified();
        return HeaderCounts {
            queries: q,
            answers: an,
            authorities: ns,
            additionals: ar,
        };
    }
}

// ============================================================================
// Header (RFC 1035 §4.1.1 — 12-byte DNS DnsMessage Header)
// ============================================================================

/// Metadata header for a DNS `DnsMessage` (12 bytes on the wire).
@[Copy, Clone, Debug]
pub struct Header {
    id: u16 = 0;
    message_type: MessageType = MessageType.Query;
    op_code: OpCode = OpCode.Query;
    authoritative: bool = false;
    truncation: bool = false;
    recursion_desired: bool = false;
    recursion_available: bool = false;
    authentic_data: bool = false;
    checking_disabled: bool = false;
    response_code: ResponseCode = ResponseCode.NoError;
    query_count: u16 = 0;
    answer_count: u16 = 0;
    name_server_count: u16 = 0;
    additional_count: u16 = 0;

    /// Construct a default Query header (all flags false, counts zero, RCODE NoError).
    pub static fn new(): Header {
        return Header {};
    }

    /// Construct a new header with the given ID, message type, and opcode.
    pub static fn init(id: u16, message_type: MessageType, op_code: OpCode): Header {
        return Header {
            id: id,
            message_type: message_type,
            op_code: op_code,
        };
    }

    /// Construct a standard recursive query header (`QR=Query, OpCode=Query, RD=true`).
    pub static fn newQuery(id: u16): Header {
        return Header {
            id: id,
            message_type: MessageType.Query,
            op_code: OpCode.Query,
            recursion_desired: true,
        };
    }

    /// Construct a standard DNSSEC-aware recursive query header (`RD=true, AD=true`).
    pub static fn newDnssecQuery(id: u16): Header {
        return Header {
            id: id,
            message_type: MessageType.Query,
            op_code: OpCode.Query,
            recursion_desired: true,
            authentic_data: true,
        };
    }

    /// Construct an RFC 2136 Dynamic Update request header (`QR=Query, OpCode=Update`).
    pub static fn newUpdate(id: u16): Header {
        return Header {
            id: id,
            message_type: MessageType.Query,
            op_code: OpCode.Update,
        };
    }

    /// Construct a Response header derived from an incoming Request header
    /// (preserves `id`, `op_code`, `recursion_desired`, `checking_disabled`).
    pub static fn responseFromRequest(request_header: Header): Header {
        return Header {
            id: request_header.id,
            message_type: MessageType.Response,
            op_code: request_header.op_code,
            authoritative: false,
            truncation: false,
            recursion_desired: request_header.recursion_desired,
            recursion_available: false,
            authentic_data: false,
            checking_disabled: request_header.checking_disabled,
            response_code: ResponseCode.NoError,
            query_count: 0,
            answer_count: 0,
            name_server_count: 0,
            additional_count: 0,
        };
    }

    /// Construct an error response header from a request header and `ResponseCode`.
    pub static fn errorResponseFromRequest(request_header: Header, rcode: ResponseCode): Header {
        let h = Header.responseFromRequest(request_header);
        h.response_code = rcode;
        return h;
    }

    // --- Accessors ---
    pub fn getId(): u16 { return _.id; }
    pub fn getMessageType(): MessageType { return _.message_type; }
    pub fn getOpCode(): OpCode { return _.op_code; }
    pub fn isAuthoritative(): bool { return _.authoritative; }
    pub fn isTruncated(): bool { return _.truncation; }
    pub fn isRecursionDesired(): bool { return _.recursion_desired; }
    pub fn isRecursionAvailable(): bool { return _.recursion_available; }
    pub fn isAuthenticData(): bool { return _.authentic_data; }
    pub fn isCheckingDisabled(): bool { return _.checking_disabled; }
    pub fn getResponseCode(): ResponseCode { return _.response_code; }
    pub fn getQueryCount(): u16 { return _.query_count; }
    pub fn getAnswerCount(): u16 { return _.answer_count; }
    pub fn getNameServerCount(): u16 { return _.name_server_count; }
    pub fn getAdditionalCount(): u16 { return _.additional_count; }

    /// RFC 2136 alias for `getQueryCount()`.
    pub fn getZoneCount(): u16 { return _.query_count; }
    /// RFC 2136 alias for `getAnswerCount()`.
    pub fn getPrerequisiteCount(): u16 { return _.answer_count; }
    /// RFC 2136 alias for `getNameServerCount()`.
    pub fn getUpdateCount(): u16 { return _.name_server_count; }

    pub fn isQuery(): bool { return _.message_type == MessageType.Query; }
    pub fn isResponse(): bool { return _.message_type == MessageType.Response; }

    pub fn getFlags(): HeaderFlags {
        return HeaderFlags {
            authoritative: _.authoritative,
            truncation: _.truncation,
            recursion_desired: _.recursion_desired,
            recursion_available: _.recursion_available,
            authentic_data: _.authentic_data,
            checking_disabled: _.checking_disabled,
        };
    }

    pub fn getCounts(): HeaderCounts {
        return HeaderCounts {
            queries: _.query_count,
            answers: _.answer_count,
            authorities: _.name_server_count,
            additionals: _.additional_count,
        };
    }

    // --- Mutators ---
    pub fn setId(*_, id: u16) { _.id = id; }
    pub fn setMessageType(*_, mt: MessageType) { _.message_type = mt; }
    pub fn setOpCode(*_, op: OpCode) { _.op_code = op; }
    pub fn setAuthoritative(*_, aa: bool) { _.authoritative = aa; }
    pub fn setTruncated(*_, tc: bool) { _.truncation = tc; }
    pub fn setRecursionDesired(*_, rd: bool) { _.recursion_desired = rd; }
    pub fn setRecursionAvailable(*_, ra: bool) { _.recursion_available = ra; }
    pub fn setAuthenticData(*_, ad: bool) { _.authentic_data = ad; }
    pub fn setCheckingDisabled(*_, cd: bool) { _.checking_disabled = cd; }
    pub fn setResponseCode(*_, rcode: ResponseCode) { _.response_code = rcode; }
    pub fn setQueryCount(*_, count: u16) { _.query_count = count; }
    pub fn setAnswerCount(*_, count: u16) { _.answer_count = count; }
    pub fn setNameServerCount(*_, count: u16) { _.name_server_count = count; }
    pub fn setAdditionalCount(*_, count: u16) { _.additional_count = count; }

    pub fn setFlags(*_, flags: HeaderFlags) {
        _.authoritative = flags.authoritative;
        _.truncation = flags.truncation;
        _.recursion_desired = flags.recursion_desired;
        _.recursion_available = flags.recursion_available;
        _.authentic_data = flags.authentic_data;
        _.checking_disabled = flags.checking_disabled;
    }

    pub fn setCounts(*_, counts: HeaderCounts) {
        _.query_count = counts.queries;
        _.answer_count = counts.answers;
        _.name_server_count = counts.authorities;
        _.additional_count = counts.additionals;
    }

    /// Merge the high 8 bits of an extended RCODE (from EDNS OPT TTL) with the header's low 4 bits.
    pub fn mergeExtendedRcode(*_, high_bits: u8) {
        const low_bits = _.response_code.low();
        _.response_code = ResponseCode.fromParts(high_bits, low_bits);
    }

    /// Extract the high 8 bits of the response code for placement into an EDNS OPT record.
    pub fn extendedRcodeHigh(): u8 {
        return _.response_code.high();
    }

    /// Encode the 16-bit flags word (QR | OPCODE | AA | TC | RD | RA | Z=0 | AD | CD | RCODE_LOW).
    pub fn encodeFlagsWord(): u16 {
        let word: u16 = 0;
        if (_.message_type == MessageType.Response) {
            word |= HEADER_FLAG_QR;
        }
        word |= ((_.op_code.toU8() as u16) & 0x0F) << HEADER_FLAG_OPCODE_SHIFT;
        if (_.authoritative) { word |= HEADER_FLAG_AA; }
        if (_.truncation) { word |= HEADER_FLAG_TC; }
        if (_.recursion_desired) { word |= HEADER_FLAG_RD; }
        if (_.recursion_available) { word |= HEADER_FLAG_RA; }
        if (_.authentic_data) { word |= HEADER_FLAG_AD; }
        if (_.checking_disabled) { word |= HEADER_FLAG_CD; }
        word |= (_.response_code.low() as u16) & HEADER_FLAG_RCODE_MASK;
        return word;
    }

    /// Emit the 12-byte DNS header into a `BinEncoder`.
    pub fn emit(encoder: *BinEncoder): ProtoErr!void {
        encoder.emitU16(_.id)?;
        encoder.emitU16(_.encodeFlagsWord())?;
        encoder.emitU16(_.query_count)?;
        encoder.emitU16(_.answer_count)?;
        encoder.emitU16(_.name_server_count)?;
        return encoder.emitU16(_.additional_count);
    }

    /// Emit the 12-byte header directly into a fixed 12-byte array.
    pub fn toBytes(): [12]u8 {
        let out: [12]u8 = [0; 12];
        * = writeU16BE(out[0..12], 0, _.id);
        * = writeU16BE(out[0..12], 2, _.encodeFlagsWord());
        * = writeU16BE(out[0..12], 4, _.query_count);
        * = writeU16BE(out[0..12], 6, _.answer_count);
        * = writeU16BE(out[0..12], 8, _.name_server_count);
        * = writeU16BE(out[0..12], 10, _.additional_count);
        return out;
    }

    /// Read a 12-byte DNS header from a `BinDecoder`.
    pub static fn read(decoder: *BinDecoder): ProtoErr!Header {
        if (decoder.remaining() < DNS_HEADER_LEN) {
            return error.NotEnoughBytes;
        }
        const id = (decoder.readU16()?).unverified();
        const flags = (decoder.readU16()?).unverified();
        const qd = (decoder.readU16()?).unverified();
        const an = (decoder.readU16()?).unverified();
        const ns = (decoder.readU16()?).unverified();
        const ar = (decoder.readU16()?).unverified();

        const is_resp = (flags & HEADER_FLAG_QR) != 0;
        const op_raw: u8 = ((flags & HEADER_FLAG_OPCODE_MASK) >> HEADER_FLAG_OPCODE_SHIFT) as u8;
        const op_code = OpCode.fromU8(op_raw)?;
        const rcode_low: u16 = flags & HEADER_FLAG_RCODE_MASK;

        return Header {
            id: id,
            message_type: MessageType.fromBit(is_resp),
            op_code: op_code,
            authoritative: (flags & HEADER_FLAG_AA) != 0,
            truncation: (flags & HEADER_FLAG_TC) != 0,
            recursion_desired: (flags & HEADER_FLAG_RD) != 0,
            recursion_available: (flags & HEADER_FLAG_RA) != 0,
            authentic_data: (flags & HEADER_FLAG_AD) != 0,
            checking_disabled: (flags & HEADER_FLAG_CD) != 0,
            response_code: ResponseCode.fromU16(rcode_low),
            query_count: qd,
            answer_count: an,
            name_server_count: ns,
            additional_count: ar,
        };
    }

    /// Parse a 12-byte DNS header directly from a raw byte slice.
    pub static fn fromBytes(buf: []const u8): ProtoErr!Header {
        let decoder = BinDecoder.init(buf);
        return Header.read(*decoder);
    }

    /// Equality comparison (comparing all header fields including extended RCODE).
    pub fn equals(other: Header): bool {
        return _.id == other.id
            && _.message_type == other.message_type
            && _.op_code == other.op_code
            && _.authoritative == other.authoritative
            && _.truncation == other.truncation
            && _.recursion_desired == other.recursion_desired
            && _.recursion_available == other.recursion_available
            && _.authentic_data == other.authentic_data
            && _.checking_disabled == other.checking_disabled
            && _.response_code.equals(other.response_code)
            && _.query_count == other.query_count
            && _.answer_count == other.answer_count
            && _.name_server_count == other.name_server_count
            && _.additional_count == other.additional_count;
    }

    /// Check whether this response header matches a given request header (ID & OpCode).
    pub fn matchesRequest(req: Header): bool {
        return _.isResponse() && _.id == req.id && _.op_code == req.op_code;
    }

    /// Format header summary matching upstream `trust-dns-proto` Display format:
    /// `{id}:{message_type}:{flags}:{rcode}:{op_code}:{an}/{ns}/{ar}`.
    pub fn formatInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 64) {
            return error.BufferTooSmall;
        }
        let pos: usize = 0;
        pos = fmtU64Into(dst, pos, _.id as u64);
        pos = fmtStrInto(dst, pos, ":");
        pos = fmtStrInto(dst, pos, _.message_type.asStr());
        pos = fmtStrInto(dst, pos, ":");
        let fbuf: [32]u8 = [0; 32];
        const fstr = _.getFlags().formatInto(fbuf[0..32])?;
        pos = fmtStrInto(dst, pos, fstr);
        pos = fmtStrInto(dst, pos, ":");
        pos = fmtStrInto(dst, pos, _.response_code.asStr());
        pos = fmtStrInto(dst, pos, ":");
        pos = fmtStrInto(dst, pos, _.op_code.asStr());
        pos = fmtStrInto(dst, pos, ":");
        pos = fmtU64Into(dst, pos, _.answer_count as u64);
        pos = fmtStrInto(dst, pos, "/");
        pos = fmtU64Into(dst, pos, _.name_server_count as u64);
        pos = fmtStrInto(dst, pos, "/");
        pos = fmtU64Into(dst, pos, _.additional_count as u64);
        return dst[0..pos];
    }
}

// ============================================================================
// Wire-Level Fast Inspection Helpers (Zero-Copy Packet Triage)
// ============================================================================

/// Fast peek of the 16-bit message ID from a raw DNS wire packet without full decoding.
pub fn peekMessageId(packet: []const u8): ProtoErr!u16 {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    return readU16BE(packet, 0) orelse error.NotEnoughBytes;
}

/// Fast patch of the 16-bit message ID in-place in a mutable DNS wire packet.
pub fn patchMessageId(packet: []u8, new_id: u16): ProtoErr!void {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    * = writeU16BE(packet, 0, new_id);
}

/// Fast peek of the QR bit (true if Response, false if Query).
pub fn peekIsResponse(packet: []const u8): ProtoErr!bool {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    return (flags & HEADER_FLAG_QR) != 0;
}

/// Fast peek of the TC (Truncation) bit from a raw DNS wire packet.
pub fn peekIsTruncated(packet: []const u8): ProtoErr!bool {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    return (flags & HEADER_FLAG_TC) != 0;
}

/// Fast peek of the 4-bit base RCODE from a raw DNS wire packet.
pub fn peekBaseResponseCode(packet: []const u8): ProtoErr!ResponseCode {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    return ResponseCode.fromU16(flags & HEADER_FLAG_RCODE_MASK);
}

/// Fast peek of the 4-bit OpCode from a raw DNS wire packet.
pub fn peekOpCode(packet: []const u8): ProtoErr!OpCode {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    const raw: u8 = ((flags & HEADER_FLAG_OPCODE_MASK) >> HEADER_FLAG_OPCODE_SHIFT) as u8;
    return OpCode.fromU8(raw);
}

/// Fast patch of the TC (Truncation) bit in a mutable DNS wire packet.
pub fn patchTruncatedFlag(packet: []u8, truncated: bool): ProtoErr!void {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    const updated: u16 = if (truncated) (flags | HEADER_FLAG_TC) else (flags & (~HEADER_FLAG_TC));
    * = writeU16BE(packet, 2, updated);
}

/// Fast patch of the 4-bit base RCODE in a mutable DNS wire packet.
pub fn patchBaseResponseCode(packet: []u8, rcode: ResponseCode): ProtoErr!void {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    const updated: u16 = (flags & (~HEADER_FLAG_RCODE_MASK)) | ((rcode.low() as u16) & HEADER_FLAG_RCODE_MASK);
    * = writeU16BE(packet, 2, updated);
}

/// Fast patch of the 4 section counts in a mutable DNS wire packet.
pub fn patchHeaderCounts(packet: []u8, counts: HeaderCounts): ProtoErr!void {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    * = writeU16BE(packet, 4, counts.queries);
    * = writeU16BE(packet, 6, counts.answers);
    * = writeU16BE(packet, 8, counts.authorities);
    * = writeU16BE(packet, 10, counts.additionals);
}

/// Fast read of the 4 section counts from a raw DNS wire packet.
pub fn peekHeaderCounts(packet: []const u8): ProtoErr!HeaderCounts {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const q = readU16BE(packet, 4) orelse return error.NotEnoughBytes;
    const an = readU16BE(packet, 6) orelse return error.NotEnoughBytes;
    const ns = readU16BE(packet, 8) orelse return error.NotEnoughBytes;
    const ar = readU16BE(packet, 10) orelse return error.NotEnoughBytes;
    return HeaderCounts.init(q, an, ns, ar);
}

/// Validate header invariants for standard DNS queries and responses (RFC 1035 / RFC 6895).
pub struct HeaderValidationReport {
    valid: bool = true;
    reserved_z_nonzero: bool = false;
    query_has_ra: bool = false;
    query_has_aa: bool = false;
    query_has_rcode: bool = false;
    zero_queries_in_std_query: bool = false;
    multi_queries_in_std_query: bool = false;

    pub fn isStrictValid(): bool {
        return _.valid
            && !_.reserved_z_nonzero
            && !_.query_has_ra
            && !_.query_has_aa
            && !_.query_has_rcode
            && !_.zero_queries_in_std_query
            && !_.multi_queries_in_std_query;
    }
}

/// Inspect a raw 12-byte DNS header for RFC compliance anomalies.
pub fn inspectHeaderCompliance(packet: []const u8): ProtoErr!HeaderValidationReport {
    if (packet.len < DNS_HEADER_LEN) {
        return error.NotEnoughBytes;
    }
    const header = Header.fromBytes(packet)?;
    const raw_flags = readU16BE(packet, 2) orelse return error.NotEnoughBytes;
    let report = HeaderValidationReport {};
    if ((raw_flags & HEADER_FLAG_Z) != 0) {
        report.reserved_z_nonzero = true;
    }
    if (header.isQuery()) {
        if (header.isRecursionAvailable()) { report.query_has_ra = true; }
        if (header.isAuthoritative()) { report.query_has_aa = true; }
        if (!header.getResponseCode().isNoError()) { report.query_has_rcode = true; }
        if (header.getOpCode() == OpCode.Query) {
            if (header.getQueryCount() == 0) { report.zero_queries_in_std_query = true; }
            if (header.getQueryCount() > 1) { report.multi_queries_in_std_query = true; }
        }
    }
    return report;
}

/// Header builder with fluent configuration helpers.
@[Copy, Clone, Debug]
pub struct HeaderBuilder {
    inner: Header = Header.new();

    pub static fn new(): HeaderBuilder {
        return HeaderBuilder {};
    }

    pub static fn fromHeader(h: Header): HeaderBuilder {
        return HeaderBuilder { inner: h };
    }

    pub fn withId(id: u16): HeaderBuilder {
        let b = _;
        b.inner.setId(id);
        return b;
    }

    pub fn withMessageType(mt: MessageType): HeaderBuilder {
        let b = _;
        b.inner.setMessageType(mt);
        return b;
    }

    pub fn withOpCode(op: OpCode): HeaderBuilder {
        let b = _;
        b.inner.setOpCode(op);
        return b;
    }

    pub fn withAuthoritative(aa: bool): HeaderBuilder {
        let b = _;
        b.inner.setAuthoritative(aa);
        return b;
    }

    pub fn withTruncated(tc: bool): HeaderBuilder {
        let b = _;
        b.inner.setTruncated(tc);
        return b;
    }

    pub fn withRecursionDesired(rd: bool): HeaderBuilder {
        let b = _;
        b.inner.setRecursionDesired(rd);
        return b;
    }

    pub fn withRecursionAvailable(ra: bool): HeaderBuilder {
        let b = _;
        b.inner.setRecursionAvailable(ra);
        return b;
    }

    pub fn withAuthenticData(ad: bool): HeaderBuilder {
        let b = _;
        b.inner.setAuthenticData(ad);
        return b;
    }

    pub fn withCheckingDisabled(cd: bool): HeaderBuilder {
        let b = _;
        b.inner.setCheckingDisabled(cd);
        return b;
    }

    pub fn withResponseCode(rcode: ResponseCode): HeaderBuilder {
        let b = _;
        b.inner.setResponseCode(rcode);
        return b;
    }

    pub fn withCounts(counts: HeaderCounts): HeaderBuilder {
        let b = _;
        b.inner.setCounts(counts);
        return b;
    }

    pub fn build(): Header {
        return _.inner;
    }
}

/// Extended DNS Error (EDE) info-code categories defined in RFC 8914 §4.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ExtendedDnsErrorCode: u16 {
    Other = 0,
    UnsupportedDnskeyAlgorithm = 1,
    UnsupportedDsDigestType = 2,
    StaleAnswer = 3,
    ForgedAnswer = 4,
    DnssecIndeterminate = 5,
    DnssecBogus = 6,
    SignatureExpired = 7,
    SignatureNotYetValid = 8,
    DnskeyMissing = 9,
    RrsigsMissing = 10,
    NoZoneKeyBitSet = 11,
    NsecMissing = 12,
    CachedError = 13,
    NotReady = 14,
    Blocked = 15,
    Censored = 16,
    Filtered = 17,
    Prohibited = 18,
    StaleNxdomainAnswer = 19,
    NotAuthoritative = 20,
    NotSupported = 21,
    NoReachableAuthority = 22,
    NetworkError = 23,
    InvalidData = 24,

    pub static fn fromU16(code: u16): ExtendedDnsErrorCode? {
        return switch (code) {
            0 => ExtendedDnsErrorCode.Other,
            1 => ExtendedDnsErrorCode.UnsupportedDnskeyAlgorithm,
            2 => ExtendedDnsErrorCode.UnsupportedDsDigestType,
            3 => ExtendedDnsErrorCode.StaleAnswer,
            4 => ExtendedDnsErrorCode.ForgedAnswer,
            5 => ExtendedDnsErrorCode.DnssecIndeterminate,
            6 => ExtendedDnsErrorCode.DnssecBogus,
            7 => ExtendedDnsErrorCode.SignatureExpired,
            8 => ExtendedDnsErrorCode.SignatureNotYetValid,
            9 => ExtendedDnsErrorCode.DnskeyMissing,
            10 => ExtendedDnsErrorCode.RrsigsMissing,
            11 => ExtendedDnsErrorCode.NoZoneKeyBitSet,
            12 => ExtendedDnsErrorCode.NsecMissing,
            13 => ExtendedDnsErrorCode.CachedError,
            14 => ExtendedDnsErrorCode.NotReady,
            15 => ExtendedDnsErrorCode.Blocked,
            16 => ExtendedDnsErrorCode.Censored,
            17 => ExtendedDnsErrorCode.Filtered,
            18 => ExtendedDnsErrorCode.Prohibited,
            19 => ExtendedDnsErrorCode.StaleNxdomainAnswer,
            20 => ExtendedDnsErrorCode.NotAuthoritative,
            21 => ExtendedDnsErrorCode.NotSupported,
            22 => ExtendedDnsErrorCode.NoReachableAuthority,
            23 => ExtendedDnsErrorCode.NetworkError,
            24 => ExtendedDnsErrorCode.InvalidData,
            else => null,
        };
    }

    pub fn toU16(): u16 {
        return @intFromEnum(_);
    }

    pub fn isDnssecRelated(): bool {
        const v = _.toU16();
        return v == 1 || v == 2 || (v >= 5 && v <= 12);
    }

    pub fn isPolicyBlock(): bool {
        const v = _.toU16();
        return v >= 15 && v <= 18;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Other => "Other",
            .UnsupportedDnskeyAlgorithm => "Unsupported DNSKEY Algorithm",
            .UnsupportedDsDigestType => "Unsupported DS Digest Type",
            .StaleAnswer => "Stale Answer",
            .ForgedAnswer => "Forged Answer",
            .DnssecIndeterminate => "DNSSEC Indeterminate",
            .DnssecBogus => "DNSSEC Bogus",
            .SignatureExpired => "Signature Expired",
            .SignatureNotYetValid => "Signature Not Yet Valid",
            .DnskeyMissing => "DNSKEY Missing",
            .RrsigsMissing => "RRSIGs Missing",
            .NoZoneKeyBitSet => "No Zone Key Bit Set",
            .NsecMissing => "NSEC Missing",
            .CachedError => "Cached Error",
            .NotReady => "Not Ready",
            .Blocked => "Blocked",
            .Censored => "Censored",
            .Filtered => "Filtered",
            .Prohibited => "Prohibited",
            .StaleNxdomainAnswer => "Stale NXDOMAIN Answer",
            .NotAuthoritative => "Not Authoritative",
            .NotSupported => "Not Supported",
            .NoReachableAuthority => "No Reachable Authority",
            .NetworkError => "Network Error",
            .InvalidData => "Invalid Data",
        };
    }
}

/// Deterministic 16-bit DNS transaction ID generator (SplitMix64-backed PRNG).
pub struct TransactionIdGenerator {
    state: u64 = 0x9E3779B97F4A7C15;

    pub static fn init(seed: u64): TransactionIdGenerator {
        const s: u64 = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
        return TransactionIdGenerator { state: s };
    }

    pub fn nextId(*_): u16 {
        _.state +%= 0x9E3779B97F4A7C15;
        let z: u64 = _.state;
        z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
        z = z ^ (z >> 31);
        return ((z >> 16) & 0xFFFF) as u16;
    }

    /// Generate a non-zero transaction ID (useful when 0 is reserved for DoQ/sentinel).
    pub fn nextNonZeroId(*_): u16 {
        let id = _.nextId();
        if (id == 0) {
            id = _.nextId();
            if (id == 0) {
                return 1;
            }
        }
        return id;
    }
}
