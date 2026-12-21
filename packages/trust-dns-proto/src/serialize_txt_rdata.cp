// Source: crates.io/trust-dns-proto@0.23.2 (src/serialize/txt/parse_rdata.rs, rdata_parsers/*.rs)
// Presentation-format text parsers for all DNS & DNSSEC RDATA types plus RFC 3597 generic `\# <len> <hex>`.

import { Base64Variant, decodeAlloc } from "cap:base64";
import { ProtoErr } from "./error.cp";
import { BinDecoder, decodeHexAlloc } from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { RecordType, TypeBitMap } from "./rr_types.cp";
import {
    A,
    AAAA,
    ANAME,
    CNAME,
    NS,
    PTR,
    MX,
    SOA,
    SRV,
    TXT,
    NULL,
    HINFO,
    OPENPGPKEY,
    parseIpv4Bytes,
    parseIpv6Bytes,
} from "./rr_rdata_basic.cp";
import {
    CAA,
    CSYNC,
    NAPTR,
    SSHFP,
    SshfpAlgorithm,
    SshfpFingerprintType,
    TLSA,
    CertUsage,
    Selector,
    Matching,
    SVCB,
    HTTPS,
    SvcParam,
    SvcParamKey,
    ClientSubnet,
    UnknownRData,
} from "./rr_rdata_ext.cp";
import {
    Algorithm,
    DigestType,
    Nsec3HashAlgorithm,
} from "./rr_dnssec_types.cp";
import {
    DNSKEY,
    CDNSKEY,
    DS,
    CDS,
    KEY,
    RRSIG,
    parseDnssecTimestamp,
} from "./rr_dnssec_rdata_1.cp";
import {
    NSEC,
    NSEC3,
    NSEC3PARAM,
    decodeBase32HexAlloc,
} from "./rr_dnssec_rdata_2.cp";
import { RData } from "./rr_record_data.cp";
import {
    Lexer,
    Token,
    TokenKind,
    parseTtlDuration,
    parseU32Strict,
    parseU16Strict,
    parseU8Strict,
    parseI32Duration,
} from "./serialize_txt_lexer.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Concatenate multiple tokens (e.g., Base64 or hex split across whitespace/lines) into a single buffer.
fn concatTokensAlloc(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr![]u8 {
    let total: usize = 0;
    let i: usize = 0;
    while (i < tokens.len) {
        total += tokens[i].asStr().len;
        i += 1;
    }
    let out = unsafe { alloc.alloc(u8, total) } catch return error.OutOfMemory;
    let pos: usize = 0;
    i = 0;
    while (i < tokens.len) {
        const s = tokens[i].asStr();
        let j: usize = 0;
        while (j < s.len) {
            out[pos] = s[j];
            pos += 1;
            j += 1;
        }
        i += 1;
    }
    return out;
}

/// Decode Base64 spread across one or more presentation tokens via `cap:base64`.
fn decodeBase64TokensAlloc(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr![]u8 {
    if (tokens.len == 0) {
        return error.ParseError;
    }
    const joined = concatTokensAlloc(alloc, tokens)?;
    defer { unsafe { alloc.free(joined); } }
    return decodeAlloc(alloc, joined, Base64Variant.Standard) catch return error.InvalidBase64;
}

/// Decode hexadecimal bytes spread across one or more presentation tokens.
fn decodeHexTokensAlloc(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr![]u8 {
    if (tokens.len == 0) {
        return error.ParseError;
    }
    const joined = concatTokensAlloc(alloc, tokens)?;
    defer { unsafe { alloc.free(joined); } }
    return decodeHexAlloc(alloc, joined);
}

// ============================================================================
// Basic RDATA Text Parsers
// ============================================================================

pub fn parseA(tokens: []const Token): ProtoErr!A {
    if (tokens.len != 1) { return error.ParseError; }
    return A.parse(tokens[0].asStr());
}

pub fn parseAAAA(tokens: []const Token): ProtoErr!AAAA {
    if (tokens.len != 1) { return error.ParseError; }
    return AAAA.parse(tokens[0].asStr());
}

pub fn parseNameToken(tokens: []const Token, origin: Name?): ProtoErr!Name {
    if (tokens.len != 1) { return error.ParseError; }
    return Name.parse(tokens[0].asStr(), origin);
}

pub fn parseMX(tokens: []const Token, origin: Name?): ProtoErr!MX {
    if (tokens.len != 2) { return error.ParseError; }
    const pref = parseU16Strict(tokens[0].asStr())?;
    const exchange = Name.parse(tokens[1].asStr(), origin)?;
    return MX.init(pref, exchange);
}

pub fn parseSOA(tokens: []const Token, origin: Name?): ProtoErr!SOA {
    if (tokens.len != 7) { return error.ParseError; }
    const mname = Name.parse(tokens[0].asStr(), origin)?;
    const rname = Name.parse(tokens[1].asStr(), origin)?;
    const serial = parseU32Strict(tokens[2].asStr())?;
    const refresh = parseI32Duration(tokens[3].asStr())?;
    const retry = parseI32Duration(tokens[4].asStr())?;
    const expire = parseI32Duration(tokens[5].asStr())?;
    const minimum = parseTtlDuration(tokens[6].asStr())?;
    return SOA.init(mname, rname, serial, refresh, retry, expire, minimum);
}

pub fn parseSRV(tokens: []const Token, origin: Name?): ProtoErr!SRV {
    if (tokens.len != 4) { return error.ParseError; }
    const priority = parseU16Strict(tokens[0].asStr())?;
    const weight = parseU16Strict(tokens[1].asStr())?;
    const port = parseU16Strict(tokens[2].asStr())?;
    const target = Name.parse(tokens[3].asStr(), origin)?;
    return SRV.init(priority, weight, port, target);
}

pub fn parseTXT(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!TXT {
    if (tokens.len == 0) { return error.ParseError; }
    let txt = TXT.empty();
    errdefer txt.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        txt.pushSegment(alloc, tokens[i].asStr())?;
        i += 1;
    }
    return txt;
}

pub fn parseHINFO(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!HINFO {
    if (tokens.len != 2) { return error.ParseError; }
    return HINFO.init(alloc, tokens[0].asStr(), tokens[1].asStr());
}

pub fn parseOPENPGPKEY(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!OPENPGPKEY {
    const raw = decodeBase64TokensAlloc(alloc, tokens)?;
    defer { unsafe { alloc.free(raw); } }
    return OPENPGPKEY.init(alloc, raw);
}

// ============================================================================
// Extended RDATA Text Parsers (CAA, CSYNC, NAPTR, SSHFP, TLSA, SVCB/HTTPS)
// ============================================================================

pub fn parseCAA(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!CAA {
    if (tokens.len != 3) { return error.ParseError; }
    const flags = parseU8Strict(tokens[0].asStr())?;
    const issuer_critical = (flags & 0x80) != 0;
    return CAA.init(alloc, issuer_critical, tokens[1].asStr(), tokens[2].asStr());
}

pub fn parseCSYNC(tokens: []const Token): ProtoErr!CSYNC {
    if (tokens.len < 2) { return error.ParseError; }
    const serial = parseU32Strict(tokens[0].asStr())?;
    const flags = parseU16Strict(tokens[1].asStr())?;
    if ((flags & 0xFFFC) != 0) {
        return error.UnrecognizedCsyncFlags;
    }
    let tbm = TypeBitMap.empty();
    let i: usize = 2;
    while (i < tokens.len) {
        const rt = RecordType.fromStr(tokens[i].asStr())?;
        tbm.insert(rt)?;
        i += 1;
    }
    return CSYNC.init(serial, (flags & 0x0001) != 0, (flags & 0x0002) != 0, tbm);
}

pub fn parseNAPTR(alloc: std.mem.Allocator, tokens: []const Token, origin: Name?): ProtoErr!NAPTR {
    if (tokens.len != 6) { return error.ParseError; }
    const order = parseU16Strict(tokens[0].asStr())?;
    const preference = parseU16Strict(tokens[1].asStr())?;
    const replacement = Name.parse(tokens[5].asStr(), origin)?;
    return NAPTR.init(
        alloc,
        order,
        preference,
        tokens[2].asStr(),
        tokens[3].asStr(),
        tokens[4].asStr(),
        replacement,
    );
}

pub fn parseSSHFP(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!SSHFP {
    if (tokens.len < 3) { return error.ParseError; }
    const alg = SshfpAlgorithm.fromU8(parseU8Strict(tokens[0].asStr())?);
    const fpt = SshfpFingerprintType.fromU8(parseU8Strict(tokens[1].asStr())?);
    const fp = decodeHexTokensAlloc(alloc, tokens[2..tokens.len])?;
    defer { unsafe { alloc.free(fp); } }
    return SSHFP.init(alloc, alg, fpt, fp);
}

pub fn parseTLSA(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!TLSA {
    if (tokens.len < 4) { return error.ParseError; }
    const usage = CertUsage.fromU8(parseU8Strict(tokens[0].asStr())?);
    const sel = Selector.fromU8(parseU8Strict(tokens[1].asStr())?);
    const mat = Matching.fromU8(parseU8Strict(tokens[2].asStr())?);
    const data = decodeHexTokensAlloc(alloc, tokens[3..tokens.len])?;
    defer { unsafe { alloc.free(data); } }
    return TLSA.init(alloc, usage, sel, mat, data);
}

/// Split a comma-separated list of items (e.g., `alpn=h2,h3` or `ipv4hint=1.2.3.4,5.6.7.8`).
fn splitCommaAlloc(alloc: std.mem.Allocator, s: []const u8): ProtoErr!std.ArrayListUnmanaged([]const u8) {
    let parts = std.ArrayListUnmanaged([]const u8).empty;
    errdefer parts.deinit(alloc);
    let start: usize = 0;
    let i: usize = 0;
    while (i <= s.len) {
        if (i == s.len || s[i] == ',') {
            parts.append(alloc, s[start..i]) catch return error.OutOfMemory;
            start = i + 1;
        }
        i += 1;
    }
    return parts;
}

/// Parse a single RFC 9460 SvcParam token (`key` or `key=value`).
fn parseSvcParamToken(alloc: std.mem.Allocator, raw: []const u8): ProtoErr!SvcParam {
    let eq_idx: usize? = null;
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '=') {
            eq_idx = i;
            break;
        }
        i += 1;
    }

    if (eq_pos := eq_idx) {
        const key_str = raw[0..eq_pos];
        let val_str = raw[(eq_pos + 1)..raw.len];
        if (val_str.len >= 2 && val_str[0] == '"' && val_str[val_str.len - 1] == '"') {
            val_str = val_str[1..(val_str.len - 1)];
        }
        const key = SvcParamKey.fromStr(key_str)?;
        return switch (key) {
            .Port => SvcParam.port(alloc, parseU16Strict(val_str)?),
            .Alpn => blk: {
                let parts = splitCommaAlloc(alloc, val_str)?;
                defer parts.deinit(alloc);
                break :blk SvcParam.alpn(alloc, parts.items);
            },
            .Ipv4Hint => blk: {
                let parts = splitCommaAlloc(alloc, val_str)?;
                defer parts.deinit(alloc);
                let addrs = std.ArrayListUnmanaged([4]u8).empty;
                defer addrs.deinit(alloc);
                let k: usize = 0;
                while (k < parts.items.len) {
                    const ip = parseIpv4Bytes(parts.items[k])?;
                    addrs.append(alloc, ip) catch return error.OutOfMemory;
                    k += 1;
                }
                break :blk SvcParam.ipv4Hint(alloc, addrs.items);
            },
            .Ipv6Hint => blk: {
                let parts = splitCommaAlloc(alloc, val_str)?;
                defer parts.deinit(alloc);
                let addrs = std.ArrayListUnmanaged([16]u8).empty;
                defer addrs.deinit(alloc);
                let k: usize = 0;
                while (k < parts.items.len) {
                    const ip = parseIpv6Bytes(parts.items[k])?;
                    addrs.append(alloc, ip) catch return error.OutOfMemory;
                    k += 1;
                }
                break :blk SvcParam.ipv6Hint(alloc, addrs.items);
            },
            .EchConfigList => blk: {
                const decoded = decodeAlloc(alloc, val_str, Base64Variant.Standard) catch return error.InvalidBase64;
                defer { unsafe { alloc.free(decoded); } }
                break :blk SvcParam.echConfig(alloc, decoded);
            },
            .NoDefaultAlpn => error.InvalidSvcParam,
            else => SvcParam.init(alloc, key, val_str),
        };
    }

    const key = SvcParamKey.fromStr(raw)?;
    if (key.toU16() == 2) {
        return SvcParam.noDefaultAlpn();
    }
    return SvcParam.init(alloc, key, "");
}

pub fn parseSVCB(alloc: std.mem.Allocator, tokens: []const Token, origin: Name?): ProtoErr!SVCB {
    if (tokens.len < 2) { return error.ParseError; }
    const priority = parseU16Strict(tokens[0].asStr())?;
    const target = Name.parse(tokens[1].asStr(), origin)?;
    let svcb = SVCB.init(priority, target);
    errdefer svcb.deinit(alloc);

    if (priority == 0 && tokens.len > 2) {
        return error.InvalidSvcParam;
    }
    let i: usize = 2;
    while (i < tokens.len) {
        const param = parseSvcParamToken(alloc, tokens[i].asStr())?;
        svcb.addParam(alloc, param)?;
        i += 1;
    }
    return svcb;
}

pub fn parseHTTPS(alloc: std.mem.Allocator, tokens: []const Token, origin: Name?): ProtoErr!HTTPS {
    const svcb = parseSVCB(alloc, tokens, origin)?;
    return HTTPS.init(svcb);
}

// ============================================================================
// DNSSEC RDATA Text Parsers (DNSKEY, CDNSKEY, DS, CDS, KEY, RRSIG, NSEC, NSEC3, NSEC3PARAM)
// ============================================================================

pub fn parseDNSKEY(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!DNSKEY {
    if (tokens.len < 4) { return error.ParseError; }
    const flags = parseU16Strict(tokens[0].asStr())?;
    const protocol = parseU8Strict(tokens[1].asStr())?;
    const alg = Algorithm.fromStr(tokens[2].asStr())?;
    const pk = decodeBase64TokensAlloc(alloc, tokens[3..tokens.len])?;
    defer { unsafe { alloc.free(pk); } }
    return DNSKEY.withFlags(alloc, flags, protocol, alg, pk);
}

pub fn parseCDNSKEY(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!CDNSKEY {
    if (tokens.len < 4) { return error.ParseError; }
    const flags = parseU16Strict(tokens[0].asStr())?;
    const protocol = parseU8Strict(tokens[1].asStr())?;
    const alg = Algorithm.fromStr(tokens[2].asStr())?;
    const pk = decodeBase64TokensAlloc(alloc, tokens[3..tokens.len])?;
    defer { unsafe { alloc.free(pk); } }
    return CDNSKEY.init(alloc, flags, protocol, alg, pk);
}

pub fn parseDS(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!DS {
    if (tokens.len < 4) { return error.ParseError; }
    const key_tag = parseU16Strict(tokens[0].asStr())?;
    const alg = Algorithm.fromStr(tokens[1].asStr())?;
    const dt = DigestType.fromStr(tokens[2].asStr())?;
    const digest = decodeHexTokensAlloc(alloc, tokens[3..tokens.len])?;
    defer { unsafe { alloc.free(digest); } }
    return DS.init(alloc, key_tag, alg, dt, digest);
}

pub fn parseCDS(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!CDS {
    if (tokens.len < 4) { return error.ParseError; }
    const key_tag = parseU16Strict(tokens[0].asStr())?;
    const alg = Algorithm.fromStr(tokens[1].asStr())?;
    const dt = DigestType.fromStr(tokens[2].asStr())?;
    const digest = decodeHexTokensAlloc(alloc, tokens[3..tokens.len])?;
    defer { unsafe { alloc.free(digest); } }
    return CDS.init(alloc, key_tag, alg, dt, digest);
}

pub fn parseKEY(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!KEY {
    if (tokens.len < 4) { return error.ParseError; }
    const flags = parseU16Strict(tokens[0].asStr())?;
    const protocol = parseU8Strict(tokens[1].asStr())?;
    const alg = Algorithm.fromStr(tokens[2].asStr())?;
    const pk = decodeBase64TokensAlloc(alloc, tokens[3..tokens.len])?;
    defer { unsafe { alloc.free(pk); } }
    return KEY.init(alloc, flags, protocol, alg, pk);
}

pub fn parseRRSIG(alloc: std.mem.Allocator, tokens: []const Token, origin: Name?): ProtoErr!RRSIG {
    if (tokens.len < 9) { return error.ParseError; }
    const type_covered = RecordType.fromStr(tokens[0].asStr())?;
    const alg = Algorithm.fromStr(tokens[1].asStr())?;
    const num_labels = parseU8Strict(tokens[2].asStr())?;
    const original_ttl = parseTtlDuration(tokens[3].asStr())?;
    const sig_expiration = parseDnssecTimestamp(tokens[4].asStr())?;
    const sig_inception = parseDnssecTimestamp(tokens[5].asStr())?;
    const key_tag = parseU16Strict(tokens[6].asStr())?;
    const signer_name = Name.parse(tokens[7].asStr(), origin)?;
    const sig = decodeBase64TokensAlloc(alloc, tokens[8..tokens.len])?;
    defer { unsafe { alloc.free(sig); } }
    return RRSIG.init(
        alloc,
        type_covered,
        alg,
        num_labels,
        original_ttl,
        sig_expiration,
        sig_inception,
        key_tag,
        signer_name,
        sig,
    );
}

pub fn parseNSEC(tokens: []const Token, origin: Name?): ProtoErr!NSEC {
    if (tokens.len < 1) { return error.ParseError; }
    const next_name = Name.parse(tokens[0].asStr(), origin)?;
    let tbm = TypeBitMap.empty();
    let i: usize = 1;
    while (i < tokens.len) {
        const rt = RecordType.fromStr(tokens[i].asStr())?;
        tbm.insert(rt)?;
        i += 1;
    }
    return NSEC.init(next_name, tbm);
}

pub fn parseNSEC3(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!NSEC3 {
    if (tokens.len < 5) { return error.ParseError; }
    const alg = Nsec3HashAlgorithm.fromU8(parseU8Strict(tokens[0].asStr())?);
    const flags = parseU8Strict(tokens[1].asStr())?;
    if ((flags & 0xFE) != 0) {
        return error.UnrecognizedNsec3Flags;
    }
    const opt_out = (flags & 0x01) != 0;
    const iterations = parseU16Strict(tokens[2].asStr())?;

    const salt_tok = tokens[3].asStr();
    let salt: []u8 = "";
    let salt_owned = false;
    if (!(salt_tok.len == 1 && salt_tok[0] == '-')) {
        salt = decodeHexAlloc(alloc, salt_tok)?;
        salt_owned = true;
    }
    defer if (salt_owned) { unsafe { alloc.free(salt); } }

    const next_hash = decodeBase32HexAlloc(alloc, tokens[4].asStr())?;
    defer { unsafe { alloc.free(next_hash); } }

    let tbm = TypeBitMap.empty();
    let i: usize = 5;
    while (i < tokens.len) {
        const rt = RecordType.fromStr(tokens[i].asStr())?;
        tbm.insert(rt)?;
        i += 1;
    }
    return NSEC3.init(alloc, alg, opt_out, iterations, salt, next_hash, tbm);
}

pub fn parseNSEC3PARAM(alloc: std.mem.Allocator, tokens: []const Token): ProtoErr!NSEC3PARAM {
    if (tokens.len != 4) { return error.ParseError; }
    const alg = Nsec3HashAlgorithm.fromU8(parseU8Strict(tokens[0].asStr())?);
    const flags = parseU8Strict(tokens[1].asStr())?;
    const opt_out = (flags & 0x01) != 0;
    const iterations = parseU16Strict(tokens[2].asStr())?;

    const salt_tok = tokens[3].asStr();
    if (salt_tok.len == 1 && salt_tok[0] == '-') {
        return NSEC3PARAM.init(alloc, alg, opt_out, iterations, "");
    }
    const salt = decodeHexAlloc(alloc, salt_tok)?;
    defer { unsafe { alloc.free(salt); } }
    return NSEC3PARAM.init(alloc, alg, opt_out, iterations, salt);
}

// ============================================================================
// RFC 3597 Generic RDATA Parser (`\# <length> [hex...]`) & Unified Dispatcher
// ============================================================================

/// Parse RFC 3597 generic RDATA (`\# <len> <hex>`) and optionally decode it into the typed `RData`.
pub fn parseRfc3597RData(alloc: std.mem.Allocator, record_type: RecordType, tokens: []const Token): ProtoErr!RData {
    if (tokens.len < 2) { return error.ParseError; }
    const expected_len = parseU16Strict(tokens[1].asStr())? as usize;
    let raw: []u8 = "";
    let raw_owned = false;
    if (expected_len > 0) {
        if (tokens.len < 3) { return error.ParseError; }
        raw = decodeHexTokensAlloc(alloc, tokens[2..tokens.len])?;
        raw_owned = true;
    }
    defer if (raw_owned) { unsafe { alloc.free(raw); } }
    if (raw.len != expected_len) {
        return error.IncorrectRDataLengthRead;
    }
    if (record_type.isUnknown()) {
        return RData { Unknown: UnknownRData.init(alloc, record_type.toU16(), raw)? };
    }
    let decoder = BinDecoder.init(raw);
    return RData.read(alloc, record_type, *decoder, raw.len);
}

/// Unified presentation-format RDATA parser dispatching by `RecordType` (also handles RFC 3597 `\#`).
pub fn parseRData(
    alloc: std.mem.Allocator,
    record_type: RecordType,
    tokens: []const Token,
    origin: Name?,
): ProtoErr!RData {
    // Check RFC 3597 generic notation: first token is `#` (lexer unescaped `\#` to `#`)
    if (tokens.len >= 2) {
        const t0 = tokens[0].asStr();
        if ((t0.len == 1 && t0[0] == '#') || (t0.len == 2 && t0[0] == '\\' && t0[1] == '#')) {
            return parseRfc3597RData(alloc, record_type, tokens);
        }
    }

    return switch (record_type) {
        .A => RData { A: parseA(tokens)? },
        .AAAA => RData { AAAA: parseAAAA(tokens)? },
        .ANAME => RData { ANAME: ANAME.init(parseNameToken(tokens, origin)?) },
        .CAA => RData { CAA: parseCAA(alloc, tokens)? },
        .CDNSKEY => RData { CDNSKEY: parseCDNSKEY(alloc, tokens)? },
        .CDS => RData { CDS: parseCDS(alloc, tokens)? },
        .CNAME => RData { CNAME: CNAME.init(parseNameToken(tokens, origin)?) },
        .CSYNC => RData { CSYNC: parseCSYNC(tokens)? },
        .DNSKEY => RData { DNSKEY: parseDNSKEY(alloc, tokens)? },
        .DS => RData { DS: parseDS(alloc, tokens)? },
        .HINFO => RData { HINFO: parseHINFO(alloc, tokens)? },
        .HTTPS => RData { HTTPS: parseHTTPS(alloc, tokens, origin)? },
        .KEY => RData { KEY: parseKEY(alloc, tokens)? },
        .MX => RData { MX: parseMX(tokens, origin)? },
        .NAPTR => RData { NAPTR: parseNAPTR(alloc, tokens, origin)? },
        .NS => RData { NS: NS.init(parseNameToken(tokens, origin)?) },
        .NSEC => RData { NSEC: parseNSEC(tokens, origin)? },
        .NSEC3 => RData { NSEC3: parseNSEC3(alloc, tokens)? },
        .NSEC3PARAM => RData { NSEC3PARAM: parseNSEC3PARAM(alloc, tokens)? },
        .NULL => RData { NULL: NULL.empty() },
        .OPENPGPKEY => RData { OPENPGPKEY: parseOPENPGPKEY(alloc, tokens)? },
        .PTR => RData { PTR: PTR.init(parseNameToken(tokens, origin)?) },
        .RRSIG => RData { RRSIG: parseRRSIG(alloc, tokens, origin)? },
        .SIG => RData { SIG: parseRRSIG(alloc, tokens, origin)? },
        .SOA => RData { SOA: parseSOA(tokens, origin)? },
        .SRV => RData { SRV: parseSRV(tokens, origin)? },
        .SSHFP => RData { SSHFP: parseSSHFP(alloc, tokens)? },
        .SVCB => RData { SVCB: parseSVCB(alloc, tokens, origin)? },
        .TLSA => RData { TLSA: parseTLSA(alloc, tokens)? },
        .TXT => RData { TXT: parseTXT(alloc, tokens)? },
        .ZERO => RData.zero(),
        else => error.UnknownRecordTypeStr,
    };
}

// ============================================================================
// Single-String RDATA Parser, EDNS Client Subnet CIDR Parser, SPF & DMARC Parsers
// ============================================================================

/// Convenience function: lex and parse a single presentation-format RDATA string directly.
pub fn parseRDataFromStr(
    alloc: std.mem.Allocator,
    record_type: RecordType,
    rdata_text: []const u8,
    origin: Name?,
): ProtoErr!RData {
    let lexer = Lexer.init(rdata_text);
    let stream = lexer.tokenizeAll(alloc)?;
    defer stream.deinit(alloc);

    let data_toks = ManagedVec<Token>.init(alloc);
    let i: usize = 0;
    while (i < stream.tokens.items.len) {
        const tok = stream.tokens.items[i];
        if (tok.kind == TokenKind.CharData || tok.kind == TokenKind.QuotedString || tok.kind == TokenKind.At) {
            data_toks.push(tok) catch return error.OutOfMemory;
        }
        i += 1;
    }
    return parseRData(alloc, record_type, data_toks.items, origin);
}

/// Parse an EDNS Client Subnet CIDR string (e.g., `"192.0.2.0/24"` or `"2001:db8::/32"`).
pub fn parseEdnsClientSubnet(cidr: []const u8): ProtoErr!ClientSubnet {
    let slash_pos: usize? = null;
    let i: usize = 0;
    while (i < cidr.len) {
        if (cidr[i] == '/') {
            slash_pos = i;
            break;
        }
        i += 1;
    }
    const sp = slash_pos ?? return error.InvalidEdnsOption;
    const addr_str = cidr[0..sp];
    const prefix = parseU8Strict(cidr[(sp + 1)..cidr.len])?;

    if (v4 := parseIpv4Bytes(addr_str) catch null) {
        return ClientSubnet.initV4(v4, prefix, 0);
    }
    if (v6 := parseIpv6Bytes(addr_str) catch null) {
        return ClientSubnet.initV6(v6, prefix, 0);
    }
    return error.InvalidIpAddr;
}

/// RFC 7489 DMARC Policy action.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum DmarcPolicy: u8 {
    None = 0,
    Quarantine = 1,
    Reject = 2,
}

/// Parsed RFC 7489 DMARC TXT record summary.
@[Copy, Clone, Debug]
pub struct ParsedDmarc {
    valid_version: bool = false;
    policy: DmarcPolicy = DmarcPolicy.None;
    subdomain_policy: DmarcPolicy? = null;
    pct: u8 = 100;
    adkim_strict: bool = false;
    aspf_strict: bool = false;

    pub static fn parse(txt_value: []const u8): ProtoErr!ParsedDmarc {
        let out = ParsedDmarc {};
        let pos: usize = 0;
        while (pos < txt_value.len) {
            while (pos < txt_value.len && (txt_value[pos] == ' ' || txt_value[pos] == '\t' || txt_value[pos] == ';')) {
                pos += 1;
            }
            if (pos >= txt_value.len) { break; }
            const seg_start = pos;
            while (pos < txt_value.len && txt_value[pos] != ';') {
                pos += 1;
            }
            let seg = txt_value[seg_start..pos];
            while (seg.len > 0 && (seg[seg.len - 1] == ' ' || seg[seg.len - 1] == '\t')) {
                seg = seg[0..(seg.len - 1)];
            }
            // Split key=value
            let eq: usize? = null;
            let k: usize = 0;
            while (k < seg.len) {
                if (seg[k] == '=') { eq = k; break; }
                k += 1;
            }
            if (ep := eq) {
                const key = seg[0..ep];
                const val = seg[(ep + 1)..seg.len];
                if (key.len == 1 && key[0] == 'v') {
                    if (val.len == 6 && val[0] == 'D' && val[1] == 'M' && val[2] == 'A' && val[3] == 'R' && val[4] == 'C' && val[5] == '1') {
                        out.valid_version = true;
                    }
                } else if (key.len == 1 && key[0] == 'p') {
                    if (val.len == 4 && val[0] == 'n') { out.policy = DmarcPolicy.None; }
                    else if (val.len == 10 && val[0] == 'q') { out.policy = DmarcPolicy.Quarantine; }
                    else if (val.len == 6 && val[0] == 'r') { out.policy = DmarcPolicy.Reject; }
                } else if (key.len == 2 && key[0] == 's' && key[1] == 'p') {
                    if (val.len == 4 && val[0] == 'n') { out.subdomain_policy = DmarcPolicy.None; }
                    else if (val.len == 10 && val[0] == 'q') { out.subdomain_policy = DmarcPolicy.Quarantine; }
                    else if (val.len == 6 && val[0] == 'r') { out.subdomain_policy = DmarcPolicy.Reject; }
                } else if (key.len == 3 && key[0] == 'p' && key[1] == 'c' && key[2] == 't') {
                    out.pct = parseU8Strict(val) catch 100;
                } else if (key.len == 5 && key[0] == 'a' && key[1] == 'd') {
                    out.adkim_strict = val.len == 1 && val[0] == 's';
                } else if (key.len == 4 && key[0] == 'a' && key[1] == 's') {
                    out.aspf_strict = val.len == 1 && val[0] == 's';
                }
            }
        }
        if (!out.valid_version) {
            return error.ParseError;
        }
        return out;
    }
}

/// RFC 7208 SPF Qualifier (`+` pass, `-` fail, `~` softfail, `?` neutral).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum SpfQualifier: u8 {
    Pass = 0,
    Fail = 1,
    SoftFail = 2,
    Neutral = 3,
}

/// Summary of a parsed RFC 7208 SPF (`v=spf1 ...`) TXT record.
@[Copy, Clone, Debug]
pub struct ParsedSpf {
    valid_version: bool = false;
    all_qualifier: SpfQualifier? = null;
    include_count: usize = 0;
    ip4_count: usize = 0;
    ip6_count: usize = 0;
    mechanism_count: usize = 0;

    pub static fn parse(txt_value: []const u8): ProtoErr!ParsedSpf {
        let out = ParsedSpf {};
        let pos: usize = 0;
        let first = true;
        while (pos < txt_value.len) {
            while (pos < txt_value.len && (txt_value[pos] == ' ' || txt_value[pos] == '\t')) {
                pos += 1;
            }
            if (pos >= txt_value.len) { break; }
            const start = pos;
            while (pos < txt_value.len && txt_value[pos] != ' ' && txt_value[pos] != '\t') {
                pos += 1;
            }
            const term = txt_value[start..pos];
            if (first) {
                first = false;
                if (term.len == 6 && term[0] == 'v' && term[1] == '=' && term[2] == 's' && term[3] == 'p' && term[4] == 'f' && term[5] == '1') {
                    out.valid_version = true;
                } else {
                    return error.ParseError;
                }
                continue;
            }
            let qual = SpfQualifier.Pass;
            let body = term;
            if (body.len > 0) {
                if (body[0] == '+') { qual = SpfQualifier.Pass; body = body[1..body.len]; }
                else if (body[0] == '-') { qual = SpfQualifier.Fail; body = body[1..body.len]; }
                else if (body[0] == '~') { qual = SpfQualifier.SoftFail; body = body[1..body.len]; }
                else if (body[0] == '?') { qual = SpfQualifier.Neutral; body = body[1..body.len]; }
            }
            out.mechanism_count += 1;
            if (body.len == 3 && body[0] == 'a' && body[1] == 'l' && body[2] == 'l') {
                out.all_qualifier = qual;
            } else if (body.len > 8 && body[0] == 'i' && body[1] == 'n' && body[2] == 'c' && body[7] == ':') {
                out.include_count += 1;
            } else if (body.len > 4 && body[0] == 'i' && body[1] == 'p' && body[2] == '4' && body[3] == ':') {
                out.ip4_count += 1;
            } else if (body.len > 4 && body[0] == 'i' && body[1] == 'p' && body[2] == '6' && body[3] == ':') {
                out.ip6_count += 1;
            }
        }
        if (!out.valid_version) {
            return error.ParseError;
        }
        return out;
    }
}
