// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// PEM and ASN.1 DER key decoder for RSA (PKCS#1 & PKCS#8), ECDSA (PKCS#8), and EdDSA (PKCS#8).

import { FEATURE_USE_PEM, JwtError, ErrorKind, JwtResult, new_error, strEql, bytesEql } from "./errors.cp";
import { b64_standard_decode } from "./serialization.cp";

/// Supported PEM files for EC, Ed, and RSA Public and Private Keys.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum PemType {
    /// SubjectPublicKeyInfo EC public key.
    EcPublic,
    /// PKCS#8 EC private key.
    EcPrivate,
    /// PKCS#1 or SubjectPublicKeyInfo RSA public key.
    RsaPublic,
    /// PKCS#1 or PKCS#8 RSA private key.
    RsaPrivate,
    /// SubjectPublicKeyInfo Ed25519 public key.
    EdPublic,
    /// PKCS#8 Ed25519 private key.
    EdPrivate,
}

/// Key container standard (PKCS#1 vs PKCS#8).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Standard {
    /// PKCS#1 (Only for RSA).
    Pkcs1,
    /// PKCS#8 (RSA / EC / Ed).
    Pkcs8,
}

/// Cryptographic key algorithm classification derived from ASN.1 OIDs.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Classification {
    /// Elliptic Curve key (`1.2.840.10045.2.1`).
    Ec,
    /// Ed25519 key (`1.3.101.112`).
    Ed,
    /// RSA key (`1.2.840.113549.1.1.1`).
    Rsa,
}

/// ASN.1 DER tag identifiers used during PKCS#1 / PKCS#8 key inspection.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Asn1Tag {
    /// INTEGER (`0x02`).
    Integer,
    /// BIT STRING (`0x03`).
    BitString,
    /// OCTET STRING (`0x04`).
    OctetString,
    /// NULL (`0x05`).
    Null,
    /// OBJECT IDENTIFIER (`0x06`).
    ObjectIdentifier,
    /// SEQUENCE (`0x30`).
    Sequence,
    /// SET (`0x31`).
    Set,
    /// Context-specific or other tag.
    Other,

    /// Decodes a raw DER tag byte into an `Asn1Tag`.
    pub static fn from_byte(b: u8): Asn1Tag {
        return match (b) {
            0x02 => .Integer,
            0x03 => .BitString,
            0x04 => .OctetString,
            0x05 => .Null,
            0x06 => .ObjectIdentifier,
            0x30 => .Sequence,
            0x31 => .Set,
            else => .Other,
        };
    }
}

/// A parsed ASN.1 DER TLV (Tag-Length-Value) node referencing a zero-copy slice of the DER buffer.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Asn1Element {
    /// Raw tag byte.
    pub raw_tag: u8,
    /// Classified ASN.1 tag.
    pub tag: Asn1Tag,
    /// Value bytes (excluding tag and length header).
    pub value: []const u8,
    /// Total byte length consumed including tag, length, and value.
    pub total_len: usize,

    /// Returns true if this element is a constructed type (bit 5 of tag set).
    pub fn is_constructed(): bool {
        return (_.raw_tag & 0x20) != 0;
    }

    /// For a `BitString`, returns the payload bytes after stripping the leading unused-bits byte.
    pub fn bitstring_bytes(): []const u8 {
        if (_.tag == .BitString && _.value.len > 0) {
            return _.value[1..];
        }
        return _.value;
    }

    /// For an `Integer`, strips a single leading `0x00` sign byte if present.
    pub fn unsigned_int_bytes(): []const u8 {
        if (_.value.len > 1 && _.value[0] == 0x00) {
            return _.value[1..];
        }
        return _.value;
    }
}

/// Parses a single ASN.1 DER TLV element starting at `offset` in `der`.
pub fn parse_der_element(der: []const u8, offset: usize): Asn1Element? {
    if (offset >= der.len) {
        return null;
    }
    const raw_tag = der[offset];
    if (offset + 1 >= der.len) {
        return null;
    }
    const len_byte = der[offset + 1];
    let val_start: usize = offset + 2;
    let val_len: usize = 0;

    if ((len_byte & 0x80) == 0) {
        val_len = len_byte as usize;
    } else {
        const num_octets: usize = (len_byte & 0x7F) as usize;
        if (num_octets == 0 || num_octets > 4 || val_start + num_octets > der.len) {
            return null;
        }
        let k: usize = 0;
        while (k < num_octets) {
            val_len = (val_len << 8) | (der[val_start + k] as usize);
            k += 1;
        }
        val_start += num_octets;
    }

    if (val_start + val_len > der.len) {
        return null;
    }
    return Asn1Element {
        raw_tag: raw_tag,
        tag: Asn1Tag.from_byte(raw_tag),
        value: der[val_start .. val_start + val_len],
        total_len: (val_start + val_len) - offset,
    };
}

/// Raw DER-encoded OID bytes for `ecPublicKey` (`1.2.840.10045.2.1`).
pub const OID_EC_PUBLIC_KEY: [7]u8 = [0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01];

/// Raw DER-encoded OID bytes for `rsaEncryption` (`1.2.840.113549.1.1.1`).
pub const OID_RSA_ENCRYPTION: [9]u8 = [0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x01, 0x01];

/// Raw DER-encoded OID bytes for `id-Ed25519` (`1.3.101.112`, RFC 8410 Section 3).
pub const OID_ED25519: [3]u8 = [0x2B, 0x65, 0x70];

/// Raw DER-encoded OID bytes for `prime256v1` / `secp256r1` (`1.2.840.10045.3.1.7`).
pub const OID_SECP256R1: [8]u8 = [0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07];

/// Raw DER-encoded OID bytes for `secp384r1` (`1.3.132.0.34`).
pub const OID_SECP384R1: [5]u8 = [0x2B, 0x81, 0x04, 0x00, 0x22];

/// Recursively searches a DER byte stream for an OID matching EC, RSA, or Ed25519.
///
/// Mirrors `jsonwebtoken::pem::decoder::classify_pem`.
pub fn classify_der(der: []const u8): Classification? {
    let pos: usize = 0;
    while (pos < der.len) {
        const elem = parse_der_element(der, pos) orelse return null;
        if (elem.tag == .ObjectIdentifier) {
            if (bytesEql(elem.value, OID_EC_PUBLIC_KEY[0..])) {
                return .Ec;
            }
            if (bytesEql(elem.value, OID_RSA_ENCRYPTION[0..])) {
                return .Rsa;
            }
            if (bytesEql(elem.value, OID_ED25519[0..])) {
                return .Ed;
            }
        } else if (elem.tag == .Sequence || elem.is_constructed()) {
            if (found := classify_der(elem.value)) {
                return found;
            }
        }
        pos += elem.total_len;
    }
    return null;
}

/// Recursively finds and returns the first `BIT STRING` (with unused-bits byte stripped)
/// or `OCTET STRING` inside a DER byte stream.
///
/// Mirrors `jsonwebtoken::pem::decoder::extract_first_bitstring`.
pub fn extract_first_bitstring(der: []const u8): JwtResult<[]const u8> {
    let pos: usize = 0;
    while (pos < der.len) {
        const elem = parse_der_element(der, pos) orelse {
            return JwtResult<[]const u8>.fail_kind(.InvalidEcdsaKey);
        };
        if (elem.tag == .Sequence) {
            const sub = extract_first_bitstring(elem.value);
            if (sub.is_ok()) {
                return sub;
            }
        } else if (elem.tag == .BitString) {
            return JwtResult<[]const u8>.ok(elem.bitstring_bytes());
        } else if (elem.tag == .OctetString) {
            return JwtResult<[]const u8>.ok(elem.value);
        }
        pos += elem.total_len;
    }
    return JwtResult<[]const u8>.fail_kind(.InvalidEcdsaKey);
}

/// Extracted RSA public key modulus (`n`) and public exponent (`e`) byte slices.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RsaModExp {
    /// Big-endian unsigned modulus bytes.
    pub n: []const u8,
    /// Big-endian unsigned public exponent bytes.
    pub e: []const u8,
}

/// Extracts RSA `(n, e)` components from a PKCS#1 `RSAPublicKey` DER sequence:
/// `SEQUENCE { modulus INTEGER, publicExponent INTEGER }`.
pub fn extract_rsa_pub_from_pkcs1_public(der: []const u8): JwtResult<RsaModExp> {
    const seq = parse_der_element(der, 0) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("invalid DER sequence"));
    };
    if (seq.tag != .Sequence) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("expected ASN.1 SEQUENCE"));
    }
    const n_elem = parse_der_element(seq.value, 0) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("missing RSA modulus"));
    };
    if (n_elem.tag != .Integer) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("RSA modulus is not INTEGER"));
    }
    const e_elem = parse_der_element(seq.value, n_elem.total_len) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("missing RSA exponent"));
    };
    if (e_elem.tag != .Integer) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("RSA exponent is not INTEGER"));
    }
    return JwtResult<RsaModExp>.ok(RsaModExp {
        n: n_elem.unsigned_int_bytes(),
        e: e_elem.unsigned_int_bytes(),
    });
}

/// Extracts RSA `(n, e)` components from a PKCS#1 `RSAPrivateKey` DER sequence:
/// `SEQUENCE { version INTEGER, modulus INTEGER, publicExponent INTEGER, ... }`.
pub fn extract_rsa_pub_from_pkcs1_private(der: []const u8): JwtResult<RsaModExp> {
    const seq = parse_der_element(der, 0) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("invalid DER private key sequence"));
    };
    if (seq.tag != .Sequence) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("expected ASN.1 SEQUENCE"));
    }
    const ver_elem = parse_der_element(seq.value, 0) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("missing RSA version"));
    };
    if (ver_elem.tag != .Integer) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("RSA version is not INTEGER"));
    }
    const n_off = ver_elem.total_len;
    const n_elem = parse_der_element(seq.value, n_off) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("missing RSA modulus"));
    };
    if (n_elem.tag != .Integer) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("RSA modulus is not INTEGER"));
    }
    const e_elem = parse_der_element(seq.value, n_off + n_elem.total_len) orelse {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("missing RSA exponent"));
    };
    if (e_elem.tag != .Integer) {
        return JwtResult<RsaModExp>.fail_kind(.InvalidRsaKey("RSA exponent is not INTEGER"));
    }
    return JwtResult<RsaModExp>.ok(RsaModExp {
        n: n_elem.unsigned_int_bytes(),
        e: e_elem.unsigned_int_bytes(),
    });
}

/// Parsed PEM armor block (tag label + decoded DER payload).
@[Debug]
pub struct ParsedPem {
    /// PEM label between `-----BEGIN ` and `-----` (e.g., `"PRIVATE KEY"`, `"RSA PUBLIC KEY"`).
    pub tag: string,
    /// Decoded DER bytes.
    pub contents: []u8,

    /// Releases the decoded DER buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.contents.len > 0) {
            unsafe { alloc.free(_.contents); }
            _.contents = _.contents[0..0];
        }
    }
}

fn findBytes(haystack: []const u8, needle: []const u8, start: usize): usize? {
    if (needle.len == 0 || start + needle.len > haystack.len) {
        return null;
    }
    let i: usize = start;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (bytesEql(haystack[i .. i + needle.len], needle)) {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Parses an RFC 7468 PEM-armored block (`-----BEGIN <TAG>----- ... -----END <TAG>-----`).
@cfg(FEATURE_USE_PEM)
pub fn parse_pem(alloc: std.mem.Allocator, input: []const u8): JwtResult<ParsedPem> {
    const begin_marker = "-----BEGIN ";
    const end_marker = "-----END ";
    const dashes = "-----";

    const begin_pos = findBytes(input, begin_marker, 0) orelse {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    };
    const tag_start = begin_pos + begin_marker.len;
    const tag_end = findBytes(input, dashes, tag_start) orelse {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    };
    const tag = input[tag_start..tag_end];
    if (tag.len == 0) {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    }

    const body_start = tag_end + dashes.len;
    const end_pos = findBytes(input, end_marker, body_start) orelse {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    };
    const end_tag_start = end_pos + end_marker.len;
    const end_tag_end = findBytes(input, dashes, end_tag_start) orelse {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    };
    const end_tag = input[end_tag_start..end_tag_end];
    if (!bytesEql(tag, end_tag)) {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    }

    // Strip ASCII whitespace from the Base64 body before decoding.
    const raw_body = input[body_start..end_pos];
    let cleaned = unsafe { alloc.alloc(u8, raw_body.len) } catch {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    };
    defer { unsafe { alloc.free(cleaned); } }
    let w: usize = 0;
    let i: usize = 0;
    while (i < raw_body.len) {
        const c = raw_body[i];
        if (c != 32 && c != 9 && c != 10 && c != 13) {
            cleaned[w] = c;
            w += 1;
        }
        i += 1;
    }

    const der = b64_standard_decode(alloc, cleaned[0..w]);
    if (der.is_err()) {
        return JwtResult<ParsedPem>.fail_kind(.InvalidKeyFormat);
    }

    return JwtResult<ParsedPem>.ok(ParsedPem {
        tag: tag,
        contents: der.unwrap(),
    });
}

/// The return type of a successful PEM-encoded key parse.
///
/// PEM public/private keys are encoded in PKCS#1 (RFC 8017) or PKCS#8 (RFC 5958).
/// Mirrors `jsonwebtoken::pem::decoder::PemEncodedKey`.
@cfg(FEATURE_USE_PEM)
@[Debug]
pub struct PemEncodedKey {
    /// Decoded DER bytes.
    pub content: []u8,
    /// Detected PEM key type (RSA / EC / Ed, Public / Private).
    pub pem_type: PemType,
    /// Detected container standard (PKCS#1 / PKCS#8).
    pub standard: Standard,

    /// Read and classify a PEM-encoded key for later use.
    pub static fn new(alloc: std.mem.Allocator, input: []const u8): JwtResult<PemEncodedKey> {
        const parsed = parse_pem(alloc, input);
        if (parsed.is_err()) {
            return JwtResult<PemEncodedKey>.fail_kind(.InvalidKeyFormat);
        }
        const pem_block = parsed.unwrap();
        // Verify root DER element parses cleanly.
        if (parse_der_element(pem_block.contents, 0) == null) {
            unsafe { alloc.free(pem_block.contents); }
            return JwtResult<PemEncodedKey>.fail_kind(.InvalidKeyFormat);
        }

        if (strEql(pem_block.tag, "RSA PRIVATE KEY")) {
            return JwtResult<PemEncodedKey>.ok(PemEncodedKey {
                content: pem_block.contents,
                pem_type: .RsaPrivate,
                standard: .Pkcs1,
            });
        }
        if (strEql(pem_block.tag, "RSA PUBLIC KEY")) {
            return JwtResult<PemEncodedKey>.ok(PemEncodedKey {
                content: pem_block.contents,
                pem_type: .RsaPublic,
                standard: .Pkcs1,
            });
        }

        if (strEql(pem_block.tag, "PRIVATE KEY") || strEql(pem_block.tag, "PUBLIC KEY") || strEql(pem_block.tag, "CERTIFICATE")) {
            const cls = classify_der(pem_block.contents) orelse {
                unsafe { alloc.free(pem_block.contents); }
                return JwtResult<PemEncodedKey>.fail_kind(.InvalidKeyFormat);
            };
            const is_private = strEql(pem_block.tag, "PRIVATE KEY");
            const ptype: PemType = match (cls) {
                .Ec => if (is_private) { PemType.EcPrivate } else { PemType.EcPublic },
                .Ed => if (is_private) { PemType.EdPrivate } else { PemType.EdPublic },
                .Rsa => if (is_private) { PemType.RsaPrivate } else { PemType.RsaPublic },
            };
            return JwtResult<PemEncodedKey>.ok(PemEncodedKey {
                content: pem_block.contents,
                pem_type: ptype,
                standard: .Pkcs8,
            });
        }

        unsafe { alloc.free(pem_block.contents); }
        return JwtResult<PemEncodedKey>.fail_kind(.InvalidKeyFormat);
    }

    /// Extracts the EC private key DER bytes (must be PKCS#8).
    pub fn as_ec_private_key(): JwtResult<[]const u8> {
        if (_.standard != .Pkcs8 || _.pem_type != .EcPrivate) {
            return JwtResult<[]const u8>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<[]const u8>.ok(_.content);
    }

    /// Extracts the EC public key SEC1 bitstring bytes (must be PKCS#8).
    pub fn as_ec_public_key(): JwtResult<[]const u8> {
        if (_.standard != .Pkcs8 || _.pem_type != .EcPublic) {
            return JwtResult<[]const u8>.fail_kind(.InvalidKeyFormat);
        }
        return extract_first_bitstring(_.content);
    }

    /// Extracts the Ed25519 private key DER bytes (must be PKCS#8).
    pub fn as_ed_private_key(): JwtResult<[]const u8> {
        if (_.standard != .Pkcs8 || _.pem_type != .EdPrivate) {
            return JwtResult<[]const u8>.fail_kind(.InvalidKeyFormat);
        }
        return JwtResult<[]const u8>.ok(_.content);
    }

    /// Extracts the Ed25519 public key bitstring bytes (must be PKCS#8).
    pub fn as_ed_public_key(): JwtResult<[]const u8> {
        if (_.standard != .Pkcs8 || _.pem_type != .EdPublic) {
            return JwtResult<[]const u8>.fail_kind(.InvalidKeyFormat);
        }
        return extract_first_bitstring(_.content);
    }

    /// Extracts the RSA key DER bytes (supports both PKCS#1 and PKCS#8).
    pub fn as_rsa_key(): JwtResult<[]const u8> {
        if (_.standard == .Pkcs1) {
            return JwtResult<[]const u8>.ok(_.content);
        }
        if (_.pem_type == .RsaPrivate || _.pem_type == .RsaPublic) {
            return extract_first_bitstring(_.content);
        }
        return JwtResult<[]const u8>.fail_kind(.InvalidKeyFormat);
    }

    /// Releases the internal DER buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.content.len > 0) {
            unsafe { alloc.free(_.content); }
            _.content = _.content[0..0];
        }
    }
}
