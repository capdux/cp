// packages/acme/src/csr.cp
// Pure-CP RFC 2986 PKCS#10 ASN.1 DER CSR builder with SAN extension,
// RFC 7468 PEM encoder, and RFC 5958 PKCS#8 ECDSA P-256 private key PEM builder.

const std = @import("std");
import { EcdsaP256KeyPair } from "cap:crypto";
import { OwnedBytes } from "cap:col";

pub err CsrError {
    OutOfMemory,
    EmptyDomains,
    InvalidDomain,
    TooManyDomains,
    SigningFailed,
}

const MAX_ACME_DOMAINS: usize = 100;
const B64_STD_ENCODER = std.base64.standard.Encoder;

// Pre-encoded ASN.1 DER OID TLVs
const OID_COMMON_NAME: [5]u8 = [0x06, 0x03, 0x55, 0x04, 0x03]; // 2.5.4.3
const OID_EC_PUBLIC_KEY: [9]u8 = [0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01]; // 1.2.840.10045.2.1
const OID_PRIME256V1: [10]u8 = [0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07]; // 1.2.840.10045.3.1.7
const OID_EXTENSION_REQUEST: [11]u8 = [0x06, 0x09, 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x09, 0x0E]; // 1.2.840.113549.1.9.14
const OID_SUBJECT_ALT_NAME: [5]u8 = [0x06, 0x03, 0x55, 0x1D, 0x11]; // 2.5.29.17
const OID_ECDSA_WITH_SHA256: [10]u8 = [0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02]; // 1.2.840.10045.4.3.2

const DER_VERSION_0: [3]u8 = [0x02, 0x01, 0x00];
const DER_VERSION_1: [3]u8 = [0x02, 0x01, 0x01];

fn appendDerLength(out: *OwnedBytes, len: usize): CsrError!void {
    if (len < 128) {
        out.appendByte(len as u8) catch return CsrError.OutOfMemory;
    } else if (len <= 0xFF) {
        out.appendByte(0x81) catch return CsrError.OutOfMemory;
        out.appendByte(len as u8) catch return CsrError.OutOfMemory;
    } else if (len <= 0xFFFF) {
        out.appendByte(0x82) catch return CsrError.OutOfMemory;
        out.appendByte((len >> 8) as u8) catch return CsrError.OutOfMemory;
        out.appendByte((len & 0xFF) as u8) catch return CsrError.OutOfMemory;
    } else if (len <= 0xFFFFFF) {
        out.appendByte(0x83) catch return CsrError.OutOfMemory;
        out.appendByte((len >> 16) as u8) catch return CsrError.OutOfMemory;
        out.appendByte(((len >> 8) & 0xFF) as u8) catch return CsrError.OutOfMemory;
        out.appendByte((len & 0xFF) as u8) catch return CsrError.OutOfMemory;
    } else {
        out.appendByte(0x84) catch return CsrError.OutOfMemory;
        out.appendByte(((len >> 24) & 0xFF) as u8) catch return CsrError.OutOfMemory;
        out.appendByte(((len >> 16) & 0xFF) as u8) catch return CsrError.OutOfMemory;
        out.appendByte(((len >> 8) & 0xFF) as u8) catch return CsrError.OutOfMemory;
        out.appendByte((len & 0xFF) as u8) catch return CsrError.OutOfMemory;
    }
}

fn appendDerTlv(
    out: *OwnedBytes,
    tag: u8,
    content: []const u8,
): CsrError!void {
    out.appendByte(tag) catch return CsrError.OutOfMemory;
    appendDerLength(out, content.len)?;
    out.appendSlice(content) catch return CsrError.OutOfMemory;
}

fn appendDerBitString(
    out: *OwnedBytes,
    bytes: []const u8,
): CsrError!void {
    out.appendByte(0x03) catch return CsrError.OutOfMemory;
    appendDerLength(out, bytes.len + 1)?;
    out.appendByte(0x00) catch return CsrError.OutOfMemory;
    out.appendSlice(bytes) catch return CsrError.OutOfMemory;
}

fn appendDerPositiveInteger(
    out: *OwnedBytes,
    raw: []const u8,
): CsrError!void {
    let start: usize = 0;
    while (start + 1 < raw.len && raw[start] == 0) {
        start += 1;
    }
    const trimmed = raw[start..];
    const needs_pad = trimmed.len > 0 && (trimmed[0] & 0x80) != 0;
    const total_len = trimmed.len + (if (needs_pad) 1 as usize else 0 as usize);

    out.appendByte(0x02) catch return CsrError.OutOfMemory;
    appendDerLength(out, total_len)?;
    if (needs_pad) {
        out.appendByte(0x00) catch return CsrError.OutOfMemory;
    }
    out.appendSlice(trimmed) catch return CsrError.OutOfMemory;
}

fn encodeEcdsaSigDer(
    alloc: std.mem.Allocator,
    sig_raw: [64]u8,
): CsrError![]u8 {
    let body = OwnedBytes.init(alloc);
    appendDerPositiveInteger(&body, sig_raw[0..32])?;
    appendDerPositiveInteger(&body, sig_raw[32..64])?;

    let seq = OwnedBytes.init(alloc);
    appendDerTlv(&seq, 0x30, body.asSlice())?;
    return seq.toOwnedSlice() catch return CsrError.OutOfMemory;
}

/// Validates an RFC 8555 ACME DNS domain identifier.
/// Accepts standard DNS hostnames and single leading wildcard `*.example.com`.
/// Rejects empty strings, >253 chars, control chars, `..`, leading/trailing `-` or `.`,
/// and multi-wildcards such as `*.*.example.com`.
pub fn isValidAcmeDomain(domain: []const u8): bool {
    if (domain.len == 0 || domain.len > 253) {
        return false;
    }

    let start: usize = 0;
    if (domain.len >= 2 && domain[0] == '*' && domain[1] == '.') {
        start = 2;
        if (start >= domain.len) {
            return false;
        }
    }

    const host = domain[start..];
    if (host.len == 0 || host[0] == '.' || host[host.len - 1] == '.') {
        return false;
    }

    let label_count: usize = 0;
    let label_start: usize = 0;
    let i: usize = 0;
    while (i <= host.len) {
        const at_end = i == host.len;
        const is_dot = !at_end && host[i] == '.';
        if (at_end || is_dot) {
            const label_len = i - label_start;
            if (label_len == 0 || label_len > 63) {
                return false;
            }
            if (host[label_start] == '-' || host[i - 1] == '-') {
                return false;
            }
            label_count += 1;
            label_start = i + 1;
        } else {
            const ch = host[i];
            const is_alpha = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
            const is_digit = ch >= '0' && ch <= '9';
            const is_hyphen = ch == '-';
            if (!is_alpha && !is_digit && !is_hyphen) {
                return false;
            }
        }
        i += 1;
    }

    return label_count >= 2;
}

fn buildEcAlgIdDer(alloc: std.mem.Allocator): CsrError![]u8 {
    let inner = OwnedBytes.init(alloc);
    inner.appendSlice(OID_EC_PUBLIC_KEY[0..]) catch return CsrError.OutOfMemory;
    inner.appendSlice(OID_PRIME256V1[0..]) catch return CsrError.OutOfMemory;

    let seq = OwnedBytes.init(alloc);
    appendDerTlv(&seq, 0x30, inner.asSlice())?;
    return seq.toOwnedSlice() catch return CsrError.OutOfMemory;
}

/// Builds an RFC 2986 PKCS#10 ASN.1 DER CertificationRequest for an ECDSA P-256 key
/// with `CN=<domains[0]>` and a `subjectAltName` extension listing all `domains`.
pub fn buildP256CsrDer(
    alloc: std.mem.Allocator,
    kp: EcdsaP256KeyPair,
    domains: []const []const u8,
): CsrError![]u8 {
    if (domains.len == 0) {
        return CsrError.EmptyDomains;
    }
    if (domains.len > MAX_ACME_DOMAINS) {
        return CsrError.TooManyDomains;
    }
    let d_idx: usize = 0;
    while (d_idx < domains.len) {
        if (!isValidAcmeDomain(domains[d_idx])) {
            return CsrError.InvalidDomain;
        }
        d_idx += 1;
    }
    if (kp.uncompressed_public_key[0] != 0x04) {
        return CsrError.SigningFailed;
    }

    // 1. Subject: SEQUENCE { SET { SEQUENCE { OID(2.5.4.3), UTF8String(domains[0]) } } }
    let atv_inner = OwnedBytes.init(alloc);
    atv_inner.appendSlice(OID_COMMON_NAME[0..]) catch return CsrError.OutOfMemory;
    appendDerTlv(&atv_inner, 0x0C, domains[0])?;

    let atv_seq = OwnedBytes.init(alloc);
    appendDerTlv(&atv_seq, 0x30, atv_inner.asSlice())?;

    let rdn_set = OwnedBytes.init(alloc);
    appendDerTlv(&rdn_set, 0x31, atv_seq.asSlice())?;

    let subject_seq = OwnedBytes.init(alloc);
    appendDerTlv(&subject_seq, 0x30, rdn_set.asSlice())?;

    // 2. SubjectPublicKeyInfo: SEQUENCE { AlgorithmIdentifier(EC, P-256), BIT STRING(uncompressed_pubkey) }
    const ec_alg_id = buildEcAlgIdDer(alloc)?;
    defer { unsafe { alloc.free(ec_alg_id); } }

    let spki_inner = OwnedBytes.init(alloc);
    spki_inner.appendSlice(ec_alg_id) catch return CsrError.OutOfMemory;
    appendDerBitString(&spki_inner, kp.uncompressed_public_key[0..])?;

    let spki_seq = OwnedBytes.init(alloc);
    appendDerTlv(&spki_seq, 0x30, spki_inner.asSlice())?;

    // 3. Attributes [0] -> extensionRequest -> subjectAltName -> SEQUENCE OF [2] dNSName
    let general_names_inner = OwnedBytes.init(alloc);
    let san_idx: usize = 0;
    while (san_idx < domains.len) {
        appendDerTlv(&general_names_inner, 0x82, domains[san_idx])?;
        san_idx += 1;
    }

    let general_names_seq = OwnedBytes.init(alloc);
    appendDerTlv(&general_names_seq, 0x30, general_names_inner.asSlice())?;

    let ext_inner = OwnedBytes.init(alloc);
    ext_inner.appendSlice(OID_SUBJECT_ALT_NAME[0..]) catch return CsrError.OutOfMemory;
    appendDerTlv(&ext_inner, 0x04, general_names_seq.asSlice())?;

    let ext_seq = OwnedBytes.init(alloc);
    appendDerTlv(&ext_seq, 0x30, ext_inner.asSlice())?;

    let extensions_seq = OwnedBytes.init(alloc);
    appendDerTlv(&extensions_seq, 0x30, ext_seq.asSlice())?;

    let attr_values_set = OwnedBytes.init(alloc);
    appendDerTlv(&attr_values_set, 0x31, extensions_seq.asSlice())?;

    let attr_inner = OwnedBytes.init(alloc);
    attr_inner.appendSlice(OID_EXTENSION_REQUEST[0..]) catch return CsrError.OutOfMemory;
    attr_inner.appendSlice(attr_values_set.asSlice()) catch return CsrError.OutOfMemory;

    let attr_seq = OwnedBytes.init(alloc);
    appendDerTlv(&attr_seq, 0x30, attr_inner.asSlice())?;

    let attrs_ctx = OwnedBytes.init(alloc);
    appendDerTlv(&attrs_ctx, 0xA0, attr_seq.asSlice())?;

    // 4. CertificationRequestInfo ::= SEQUENCE { version(0), subject, spki, attributes[0] }
    let cri_inner = OwnedBytes.init(alloc);
    cri_inner.appendSlice(DER_VERSION_0[0..]) catch return CsrError.OutOfMemory;
    cri_inner.appendSlice(subject_seq.asSlice()) catch return CsrError.OutOfMemory;
    cri_inner.appendSlice(spki_seq.asSlice()) catch return CsrError.OutOfMemory;
    cri_inner.appendSlice(attrs_ctx.asSlice()) catch return CsrError.OutOfMemory;

    let cri_seq = OwnedBytes.init(alloc);
    appendDerTlv(&cri_seq, 0x30, cri_inner.asSlice())?;

    // 5. Sign CertificationRequestInfo and wrap DER ECDSA signature
    const raw_sig = kp.sign(cri_seq.asSlice());
    const sig_der = encodeEcdsaSigDer(alloc, raw_sig)?;
    defer { unsafe { alloc.free(sig_der); } }

    let sig_alg_seq = OwnedBytes.init(alloc);
    appendDerTlv(&sig_alg_seq, 0x30, OID_ECDSA_WITH_SHA256[0..])?;

    // 6. CertificationRequest ::= SEQUENCE { cri, sigAlg, BIT STRING(sig_der) }
    let csr_inner = OwnedBytes.init(alloc);
    csr_inner.appendSlice(cri_seq.asSlice()) catch return CsrError.OutOfMemory;
    csr_inner.appendSlice(sig_alg_seq.asSlice()) catch return CsrError.OutOfMemory;
    appendDerBitString(&csr_inner, sig_der)?;

    let csr_seq = OwnedBytes.init(alloc);
    appendDerTlv(&csr_seq, 0x30, csr_inner.asSlice())?;

    return csr_seq.toOwnedSlice() catch return CsrError.OutOfMemory;
}

/// Encodes DER bytes into standard 64-char-wrapped RFC 7468 PEM format:
/// `-----BEGIN <label>-----\n...\n-----END <label>-----\n`
pub fn encodePem(
    alloc: std.mem.Allocator,
    label: []const u8,
    der: []const u8,
): CsrError![]u8 {
    const b64_len = B64_STD_ENCODER.calcSize(der.len);
    const b64_buf = unsafe { alloc.alloc(u8, b64_len) } catch return CsrError.OutOfMemory;
    defer { unsafe { alloc.free(b64_buf); } }
    * = B64_STD_ENCODER.encode(b64_buf, der);

    let out = OwnedBytes.init(alloc);
    out.appendSlice("-----BEGIN ") catch return CsrError.OutOfMemory;
    out.appendSlice(label) catch return CsrError.OutOfMemory;
    out.appendSlice("-----\n") catch return CsrError.OutOfMemory;

    let offset: usize = 0;
    while (offset < b64_buf.len) {
        const remaining = b64_buf.len - offset;
        const line_len = if (remaining > 64) 64 as usize else remaining;
        out.appendSlice(b64_buf[offset..offset + line_len]) catch return CsrError.OutOfMemory;
        out.appendByte('\n') catch return CsrError.OutOfMemory;
        offset += line_len;
    }

    out.appendSlice("-----END ") catch return CsrError.OutOfMemory;
    out.appendSlice(label) catch return CsrError.OutOfMemory;
    out.appendSlice("-----\n") catch return CsrError.OutOfMemory;

    return out.toOwnedSlice() catch return CsrError.OutOfMemory;
}

/// Builds an RFC 5958 PKCS#8 `PRIVATE KEY` PEM wrapping an RFC 5915 `ECPrivateKey`
/// for `prime256v1`, directly loadable by CapTun, CapGate, OpenSSL, and BoringSSL.
pub fn buildP256PrivateKeyPem(
    alloc: std.mem.Allocator,
    kp: EcdsaP256KeyPair,
): CsrError![]u8 {
    if (kp.uncompressed_public_key[0] != 0x04) {
        return CsrError.SigningFailed;
    }

    // ECPrivateKey ::= SEQUENCE { version(1), privateKey OCTET STRING(32), [1] EXPLICIT BIT STRING(pubkey) }
    let pub_bit_str = OwnedBytes.init(alloc);
    appendDerBitString(&pub_bit_str, kp.uncompressed_public_key[0..])?;

    let pub_ctx = OwnedBytes.init(alloc);
    appendDerTlv(&pub_ctx, 0xA1, pub_bit_str.asSlice())?;

    let ec_priv_inner = OwnedBytes.init(alloc);
    ec_priv_inner.appendSlice(DER_VERSION_1[0..]) catch return CsrError.OutOfMemory;
    appendDerTlv(&ec_priv_inner, 0x04, kp.secret_key[0..])?;
    ec_priv_inner.appendSlice(pub_ctx.asSlice()) catch return CsrError.OutOfMemory;

    let ec_priv_seq = OwnedBytes.init(alloc);
    appendDerTlv(&ec_priv_seq, 0x30, ec_priv_inner.asSlice())?;

    // PrivateKeyInfo ::= SEQUENCE { version(0), AlgorithmIdentifier(EC, P-256), OCTET STRING(ECPrivateKey) }
    const ec_alg_id = buildEcAlgIdDer(alloc)?;
    defer { unsafe { alloc.free(ec_alg_id); } }

    let pkcs8_inner = OwnedBytes.init(alloc);
    pkcs8_inner.appendSlice(DER_VERSION_0[0..]) catch return CsrError.OutOfMemory;
    pkcs8_inner.appendSlice(ec_alg_id) catch return CsrError.OutOfMemory;
    appendDerTlv(&pkcs8_inner, 0x04, ec_priv_seq.asSlice())?;

    let pkcs8_seq = OwnedBytes.init(alloc);
    appendDerTlv(&pkcs8_seq, 0x30, pkcs8_inner.asSlice())?;

    return encodePem(alloc, "PRIVATE KEY", pkcs8_seq.asSlice());
}
