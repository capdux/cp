// Type definitions for CP

import { strEq } from "cap:ascii";
import { fillRandom, TAG_BOOLEAN, TAG_INTEGER, TAG_BIT_STRING, TAG_OCTET_STRING, TAG_OID, TAG_UTF8_STRING, TAG_PRINTABLE_STRING, TAG_UTC_TIME, TAG_SEQUENCE, TAG_SET } from "cap:crypto";
import { wrapDerTlv, appendDerTlv, encodePemBlock } from "./pkcs7.cp";
export class CertificateField {
    name: (&[]u8)?,
    short_name: (&[]u8)?,
    value: &[]u8,
}

export class AltName {
    alt_type: u8,
    value: &[]u8,
    ip: (&[]u8)?,
}

export class ExtensionSpec {
    name: &[]u8,
    critical: bool,
    cA: bool,
    path_len_constraint: u32?,
    digital_signature: bool,
    non_repudiation: bool,
    key_encipherment: bool,
    data_encipherment: bool,
    key_agreement: bool,
    key_cert_sign: bool,
    crl_sign: bool,
    server_auth: bool,
    client_auth: bool,
    code_signing: bool,
    email_protection: bool,
    time_stamping: bool,
    alt_names: (&[]AltName)?,
}

export class ClientCertOptions {
    enabled: bool,
    cn: &[]u8,
    key_size: u32,
    algorithm: (&[]u8)?,
    not_before_unix: i64?,
    not_after_unix: i64?,
}

export class CaOptions {
    cert: &[]u8,
    key: &[]u8,
}

export class GenerateOptions {
    key_type: &[]u8,
    key_size: u32,
    curve: &[]u8,
    algorithm: &[]u8,
    days: u32,
    not_before_unix: i64?,
    not_after_unix: i64?,
    extensions: (&[]ExtensionSpec)?,
    client_certificate: ClientCertOptions,
    ca: CaOptions?,
}

export class GeneratedCert {
    private_pem: []u8,
    public_pem: []u8,
    cert: []u8,
    fingerprint: []u8,
    subject: []u8,
    serial_hex: []u8,
    client_private: ([]u8)?,
    client_public: ([]u8)?,
    client_cert: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn toPositiveHex(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;
export fn getAlgorithmName(key: &[]u8): &[]u8;
export fn normalizeECCurve(curve_name: &[]u8): &[]u8;
export fn attrShortOidName(attr: CertificateField): &[]u8;
export fn convertAttributes(alloc: std.mem.Allocator, attrs: &[]CertificateField): ![]u8;
export fn oidBytesForAttr(short_name: &[]u8): &[]u8;
export fn encodeX509Name(alloc: std.mem.Allocator, attrs: &[]CertificateField): ![]u8;
export fn encodeDerPositiveInt(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn encodeDerUtcTime(alloc: std.mem.Allocator, unix_secs: i64): ![]u8;
export fn encodeEcAlgId(alloc: std.mem.Allocator): ![]u8;
export fn encodeEcSpki(alloc: std.mem.Allocator, pub_key: EcdsaP256.PublicKey): ![]u8;
export fn encodeEcPkcs8(alloc: std.mem.Allocator, kp: EcdsaP256.KeyPair): ![]u8;
export fn encodeExtensionEntry(alloc: std.mem.Allocator, oid: &[]u8, critical: bool, extn_value: &[]u8): ![]u8;
export fn encodeBasicConstraints(alloc: std.mem.Allocator, is_ca: bool, critical: bool): ![]u8;
export fn encodeKeyUsage(alloc: std.mem.Allocator, bits: u16, critical: bool): ![]u8;
export fn encodeSan(alloc: std.mem.Allocator, common_name: &[]u8, alt_names_opt: (&[]AltName)?, critical: bool): ![]u8;
export fn buildExtensionsDer(alloc: std.mem.Allocator, user_exts_opt: (&[]ExtensionSpec)?, common_name: &[]u8): ![]u8;
export fn signCertificateDer(alloc: std.mem.Allocator, serial_bytes: &[]u8, subject_attrs: &[]CertificateField, issuer_attrs: &[]CertificateField, not_before_unix: i64, not_after_unix: i64, subject_pub: EcdsaP256.PublicKey, signing_kp: EcdsaP256.KeyPair, extensions: (&[]ExtensionSpec)?): ![]u8;
export fn formatSha1Fingerprint(alloc: std.mem.Allocator, cert_der: &[]u8): ![]u8;
export fn formatSerialHex(alloc: std.mem.Allocator, serial_bytes: &[]u8): ![]u8;
export fn generate(alloc: std.mem.Allocator, attrs_opt: (&[]CertificateField)?, options: GenerateOptions): !GeneratedCert;
