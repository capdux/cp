// Source: npm/selfsigned@5.5.0 (https://github.com/jfromaniello/selfsigned, MIT) | Upstream LOC: 644 -> CP LOC: 721 (112.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import {
    fillRandom,
    TAG_BOOLEAN,
    TAG_INTEGER,
    TAG_BIT_STRING,
    TAG_OCTET_STRING,
    TAG_OID,
    TAG_UTF8_STRING,
    TAG_PRINTABLE_STRING,
    TAG_UTC_TIME,
    TAG_SEQUENCE,
    TAG_SET,
} from "cap:crypto";
export { createPkcs7, encodePemBlock, decodePemBody, Pkcs7Error } from "./pkcs7.cp";
import { wrapDerTlv, appendDerTlv, encodePemBlock } from "./pkcs7.cp";

const EcdsaP256 = std.crypto.sign.ecdsa.EcdsaP256Sha256;

const OID_EC_PUBLIC_KEY: [7]u8 = [ 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01 ];
const OID_PRIME256V1: [8]u8 = [ 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07 ];
const OID_ECDSA_SHA256: [8]u8 = [ 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02 ];
const OID_CN: [3]u8 = [ 0x55, 0x04, 0x03 ];
const OID_C: [3]u8 = [ 0x55, 0x04, 0x06 ];
const OID_L: [3]u8 = [ 0x55, 0x04, 0x07 ];
const OID_ST: [3]u8 = [ 0x55, 0x04, 0x08 ];
const OID_O: [3]u8 = [ 0x55, 0x04, 0x0A ];
const OID_OU: [3]u8 = [ 0x55, 0x04, 0x0B ];
const OID_EXT_BASIC_CONSTRAINTS: [3]u8 = [ 0x55, 0x1D, 0x13 ];
const OID_EXT_KEY_USAGE: [3]u8 = [ 0x55, 0x1D, 0x0F ];
const OID_EXT_SAN: [3]u8 = [ 0x55, 0x1D, 0x11 ];
const OID_EXT_EKU: [3]u8 = [ 0x55, 0x1D, 0x25 ];
const OID_EKU_SERVER_AUTH: [8]u8 = [ 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x01 ];
const OID_EKU_CLIENT_AUTH: [8]u8 = [ 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x02 ];
const OID_EKU_CODE_SIGNING: [8]u8 = [ 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x03 ];
const OID_EKU_EMAIL_PROTECTION: [8]u8 = [ 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x04 ];
const OID_EKU_TIME_STAMPING: [8]u8 = [ 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x08 ];

pub struct CertificateField {
    name: ([]const u8)? = null,
    short_name: ([]const u8)? = null,
    value: []const u8 = "",
}

pub struct AltName {
    alt_type: u8 = 2,
    value: []const u8 = "",
    ip: ([]const u8)? = null,
}

pub struct ExtensionSpec {
    name: []const u8 = "",
    critical: bool = false,
    cA: bool = false,
    path_len_constraint: u32? = null,
    digital_signature: bool = false,
    non_repudiation: bool = false,
    key_encipherment: bool = false,
    data_encipherment: bool = false,
    key_agreement: bool = false,
    key_cert_sign: bool = false,
    crl_sign: bool = false,
    server_auth: bool = false,
    client_auth: bool = false,
    code_signing: bool = false,
    email_protection: bool = false,
    time_stamping: bool = false,
    alt_names: ([]const AltName)? = null,
}

pub struct ClientCertOptions {
    enabled: bool = false,
    cn: []const u8 = "John Doe jdoe123",
    key_size: u32 = 2048,
    algorithm: ([]const u8)? = null,
    not_before_unix: i64? = null,
    not_after_unix: i64? = null,
}

pub struct CaOptions {
    cert: []const u8 = "",
    key: []const u8 = "",
}

pub struct GenerateOptions {
    key_type: []const u8 = "ec",
    key_size: u32 = 2048,
    curve: []const u8 = "P-256",
    algorithm: []const u8 = "sha256",
    days: u32 = 365,
    not_before_unix: i64? = null,
    not_after_unix: i64? = null,
    extensions: ([]const ExtensionSpec)? = null,
    client_certificate: ClientCertOptions = .{},
    ca: CaOptions? = null,
}

pub struct GeneratedCert {
    private_pem: []u8,
    public_pem: []u8,
    cert: []u8,
    fingerprint: []u8,
    subject: []u8,
    serial_hex: []u8,
    client_private: ([]u8)? = null,
    client_public: ([]u8)? = null,
    client_cert: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.private_pem); }
        unsafe { alloc.free(_.public_pem); }
        unsafe { alloc.free(_.cert); }
        unsafe { alloc.free(_.fingerprint); }
        unsafe { alloc.free(_.subject); }
        unsafe { alloc.free(_.serial_hex); }
        if (cp := _.client_private) unsafe { alloc.free(cp); }
        if (cpu := _.client_public) unsafe { alloc.free(cpu); }
        if (cc := _.client_cert) unsafe { alloc.free(cc); }
    }
}

pub const DEFAULT_ATTRS: [6]CertificateField = [
    CertificateField{ name: "commonName", value: "example.org" },
    CertificateField{ name: "countryName", value: "US" },
    CertificateField{ short_name: "ST", value: "Virginia" },
    CertificateField{ name: "localityName", value: "Blacksburg" },
    CertificateField{ name: "organizationName", value: "Test" },
    CertificateField{ short_name: "OU", value: "Test" },
];

/// Ensure serial hex string is positive per RFC 5280 section 4.1.2.2 (MSB must be 0).
pub fn toPositiveHex(alloc: std.mem.Allocator, hex_str: []const u8): ![]u8 {
    if (hex_str.len == 0) return unsafe { alloc.dupe(u8, "01") };
    let out = try unsafe { alloc.dupe(u8, hex_str) };
    const first = out[0];
    let nibble: u8 = 0;
    if (first >= '0' and first <= '9') {
        nibble = first - '0';
    } else if (first >= 'a' and first <= 'f') {
        nibble = first - 'a' + 10;
    } else if (first >= 'A' and first <= 'F') {
        nibble = first - 'A' + 10;
    }
    if (nibble >= 8) out[0] = '0' + (nibble - 8);
    return out;
}

/// Map short hash key to WebCrypto digest algorithm name.
pub fn getAlgorithmName(key: []const u8): []const u8 {
    if (strEq(key, "sha256")) return "SHA-256";
    if (strEq(key, "sha384")) return "SHA-384";
    if (strEq(key, "sha512")) return "SHA-512";
    return "SHA-1";
}

/// Normalize Node.js / OpenSSL curve names to WebCrypto names.
pub fn normalizeECCurve(curve_name: []const u8): []const u8 {
    if (strEq(curve_name, "prime256v1") or strEq(curve_name, "P-256")) return "P-256";
    if (strEq(curve_name, "secp384r1") or strEq(curve_name, "P-384")) return "P-384";
    if (strEq(curve_name, "secp521r1") or strEq(curve_name, "P-521")) return "P-521";
    return curve_name;
}

fn attrShortOidName(attr: CertificateField): []const u8 {
    const key = attr.name ?? attr.short_name ?? "CN";
    if (strEq(key, "commonName") or strEq(key, "CN")) return "CN";
    if (strEq(key, "countryName") or strEq(key, "C")) return "C";
    if (strEq(key, "stateOrProvinceName") or strEq(key, "ST")) return "ST";
    if (strEq(key, "localityName") or strEq(key, "L")) return "L";
    if (strEq(key, "organizationName") or strEq(key, "O")) return "O";
    if (strEq(key, "organizationalUnitName") or strEq(key, "OU")) return "OU";
    return key;
}

/// Convert attribute list into RFC 2253 X.509 distinguished name string.
pub fn convertAttributes(alloc: std.mem.Allocator, attrs: []const CertificateField): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (i of 0..attrs.len) {
        if (i > 0) try out.appendSlice(", ");
        try out.appendSlice(attrShortOidName(attrs[i]));
        try out.appendByte('=');
        try out.appendSlice(attrs[i].value);
    }
    return out.toOwnedSlice();
}

fn oidBytesForAttr(short_name: []const u8): []const u8 {
    if (strEq(short_name, "C")) return &OID_C;
    if (strEq(short_name, "L")) return &OID_L;
    if (strEq(short_name, "ST")) return &OID_ST;
    if (strEq(short_name, "O")) return &OID_O;
    if (strEq(short_name, "OU")) return &OID_OU;
    return &OID_CN;
}

fn encodeX509Name(alloc: std.mem.Allocator, attrs: []const CertificateField): ![]u8 {
    let seq_body = std.ArrayList(u8).empty;
    defer seq_body.deinit(alloc);
    for (i of 0..attrs.len) {
        const short_name = attrShortOidName(attrs[i]);
        const val_tag: u8 = if (strEq(short_name, "C")) TAG_PRINTABLE_STRING else TAG_UTF8_STRING;
        let atv_body = std.ArrayList(u8).empty;
        defer atv_body.deinit(alloc);
        try appendDerTlv(alloc, &atv_body, TAG_OID, oidBytesForAttr(short_name));
        try appendDerTlv(alloc, &atv_body, val_tag, attrs[i].value);
        const atv = try wrapDerTlv(alloc, TAG_SEQUENCE, atv_body.items);
        defer { unsafe { alloc.free(atv); } }
        try appendDerTlv(alloc, &seq_body, TAG_SET, atv);
    }
    return wrapDerTlv(alloc, TAG_SEQUENCE, seq_body.items);
}

fn encodeDerPositiveInt(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let body = OwnedBytes.init(alloc);
    let start: usize = 0;
    while (start + 1 < raw.len and raw[start] == 0) start += 1;
    if ((raw[start] & 0x80) != 0) try body.appendByte(0x00);
    try body.appendSlice(raw[start..]);
    return wrapDerTlv(alloc, TAG_INTEGER, body.items);
}

fn encodeDerUtcTime(alloc: std.mem.Allocator, unix_secs: i64): ![]u8 {
    const secs: u64 = if (unix_secs > 0) @intCast(unix_secs) else 1704067200;
    const es = std.time.epoch.EpochSeconds{ secs: secs };
    const yd = es.getEpochDay().calculateYearDay();
    const md = yd.calculateMonthDay();
    const ds = es.getDaySeconds();
    let buf: [13]u8 = undefined;
    const parts: [6]u8 = [
        @intCast(yd.year % 100),
        @intCast(md.month.numeric()),
        @intCast(md.day_index + 1),
        @intCast(ds.getHoursIntoDay()),
        @intCast(ds.getMinutesIntoHour()),
        @intCast(ds.getSecondsIntoMinute()),
    ];
    for (i of 0..6) {
        buf[i * 2] = '0' + (parts[i] / 10);
        buf[i * 2 + 1] = '0' + (parts[i] % 10);
    }
    buf[12] = 'Z';
    return wrapDerTlv(alloc, TAG_UTC_TIME, &buf);
}

fn encodeEcAlgId(alloc: std.mem.Allocator): ![]u8 {
    let alg_body = std.ArrayList(u8).empty;
    defer alg_body.deinit(alloc);
    try appendDerTlv(alloc, &alg_body, TAG_OID, &OID_EC_PUBLIC_KEY);
    try appendDerTlv(alloc, &alg_body, TAG_OID, &OID_PRIME256V1);
    return wrapDerTlv(alloc, TAG_SEQUENCE, alg_body.items);
}

fn encodeEcSpki(alloc: std.mem.Allocator, pub_key: EcdsaP256.PublicKey): ![]u8 {
    const alg_id = try encodeEcAlgId(alloc);
    defer { unsafe { alloc.free(alg_id); } }
    const uncompressed = pub_key.toUncompressedSec1();
    let bs_body: [66]u8 = undefined;
    bs_body[0] = 0x00;
    @memcpy(bs_body[1..66], &uncompressed);

    let spki_body = std.ArrayList(u8).empty;
    defer spki_body.deinit(alloc);
    try spki_body.appendSlice(alloc, alg_id);
    try appendDerTlv(alloc, &spki_body, TAG_BIT_STRING, &bs_body);
    return wrapDerTlv(alloc, TAG_SEQUENCE, spki_body.items);
}

fn encodeEcPkcs8(alloc: std.mem.Allocator, kp: EcdsaP256.KeyPair): ![]u8 {
    const alg_id = try encodeEcAlgId(alloc);
    defer { unsafe { alloc.free(alg_id); } }
    const one_ver: [1]u8 = [ 0x01 ];
    const sec_bytes = kp.secret_key.toBytes();
    let ec_priv_body = std.ArrayList(u8).empty;
    defer ec_priv_body.deinit(alloc);
    try appendDerTlv(alloc, &ec_priv_body, TAG_INTEGER, &one_ver);
    try appendDerTlv(alloc, &ec_priv_body, TAG_OCTET_STRING, &sec_bytes);
    const ec_priv_seq = try wrapDerTlv(alloc, TAG_SEQUENCE, ec_priv_body.items);
    defer { unsafe { alloc.free(ec_priv_seq); } }

    const zero_ver: [1]u8 = [ 0x00 ];
    let pkcs8_body = std.ArrayList(u8).empty;
    defer pkcs8_body.deinit(alloc);
    try appendDerTlv(alloc, &pkcs8_body, TAG_INTEGER, &zero_ver);
    try pkcs8_body.appendSlice(alloc, alg_id);
    try appendDerTlv(alloc, &pkcs8_body, TAG_OCTET_STRING, ec_priv_seq);
    return wrapDerTlv(alloc, TAG_SEQUENCE, pkcs8_body.items);
}

fn encodeExtensionEntry(
    alloc: std.mem.Allocator,
    oid: []const u8,
    critical: bool,
    extn_value: []const u8,
): ![]u8 {
    let body = std.ArrayList(u8).empty;
    defer body.deinit(alloc);
    try appendDerTlv(alloc, &body, TAG_OID, oid);
    if (critical) {
        const b_true: [1]u8 = [ 0xFF ];
        try appendDerTlv(alloc, &body, TAG_BOOLEAN, &b_true);
    }
    try appendDerTlv(alloc, &body, TAG_OCTET_STRING, extn_value);
    return wrapDerTlv(alloc, TAG_SEQUENCE, body.items);
}

fn encodeBasicConstraints(alloc: std.mem.Allocator, is_ca: bool, critical: bool): ![]u8 {
    let bc_body = std.ArrayList(u8).empty;
    defer bc_body.deinit(alloc);
    if (is_ca) {
        const b_true: [1]u8 = [ 0xFF ];
        try appendDerTlv(alloc, &bc_body, TAG_BOOLEAN, &b_true);
    }
    const bc_seq = try wrapDerTlv(alloc, TAG_SEQUENCE, bc_body.items);
    defer { unsafe { alloc.free(bc_seq); } }
    return encodeExtensionEntry(alloc, &OID_EXT_BASIC_CONSTRAINTS, critical, bc_seq);
}

fn encodeKeyUsage(alloc: std.mem.Allocator, bits: u16, critical: bool): ![]u8 {
    const hi: u8 = @intCast((bits >> 8) & 0xFF);
    const lo: u8 = @intCast(bits & 0xFF);
    let ku_bs: []u8 = undefined;
    if (lo != 0) {
        const bs3: [3]u8 = [ 0x07, hi, lo ];
        ku_bs = try wrapDerTlv(alloc, TAG_BIT_STRING, &bs3);
    } else {
        const bs2: [2]u8 = [ 0x00, hi ];
        ku_bs = try wrapDerTlv(alloc, TAG_BIT_STRING, &bs2);
    }
    defer { unsafe { alloc.free(ku_bs); } }
    return encodeExtensionEntry(alloc, &OID_EXT_KEY_USAGE, critical, ku_bs);
}

fn encodeSan(alloc: std.mem.Allocator, common_name: []const u8, alt_names_opt: ([]const AltName)?, critical: bool): ![]u8 {
    let san_body = std.ArrayList(u8).empty;
    defer san_body.deinit(alloc);
    if (alt_names := alt_names_opt) {
        for (i of 0..alt_names.len) {
            const alt = alt_names[i];
            const tag: u8 = if (alt.alt_type == 1) 0x81 else if (alt.alt_type == 6) 0x86 else 0x82;
            try appendDerTlv(alloc, &san_body, tag, alt.value);
        }
    } else {
        try appendDerTlv(alloc, &san_body, 0x82, common_name);
        if (strEq(common_name, "localhost")) {
            const ip_bytes: [4]u8 = [ 127, 0, 0, 1 ];
            try appendDerTlv(alloc, &san_body, 0x87, &ip_bytes);
        }
    }
    const san_seq = try wrapDerTlv(alloc, TAG_SEQUENCE, san_body.items);
    defer { unsafe { alloc.free(san_seq); } }
    return encodeExtensionEntry(alloc, &OID_EXT_SAN, critical, san_seq);
}

fn buildExtensionsDer(
    alloc: std.mem.Allocator,
    user_exts_opt: ([]const ExtensionSpec)?,
    common_name: []const u8,
): ![]u8 {
    let ext_list = OwnedBytes.init(alloc);

    if (user_exts := user_exts_opt) {
        for (i of 0..user_exts.len) {
            const ext = user_exts[i];
            if (strEq(ext.name, "basicConstraints")) {
                const bc = try encodeBasicConstraints(alloc, ext.cA, ext.critical);
                defer { unsafe { alloc.free(bc); } }
                try ext_list.appendSlice(bc);
            } else if (strEq(ext.name, "keyUsage")) {
                let bits: u16 = 0;
                if (ext.digital_signature) bits |= 0x8000;
                if (ext.non_repudiation) bits |= 0x4000;
                if (ext.key_encipherment) bits |= 0x2000;
                if (ext.data_encipherment) bits |= 0x1000;
                if (ext.key_agreement) bits |= 0x0800;
                if (ext.key_cert_sign) bits |= 0x0400;
                if (ext.crl_sign) bits |= 0x0200;
                const ku = try encodeKeyUsage(alloc, bits, ext.critical);
                defer { unsafe { alloc.free(ku); } }
                try ext_list.appendSlice(ku);
            } else if (strEq(ext.name, "extKeyUsage")) {
                let eku_body = std.ArrayList(u8).empty;
                defer eku_body.deinit(alloc);
                if (ext.server_auth) try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_SERVER_AUTH);
                if (ext.client_auth) try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_CLIENT_AUTH);
                if (ext.code_signing) try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_CODE_SIGNING);
                if (ext.email_protection) try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_EMAIL_PROTECTION);
                if (ext.time_stamping) try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_TIME_STAMPING);
                const seq = try wrapDerTlv(alloc, TAG_SEQUENCE, eku_body.items);
                defer { unsafe { alloc.free(seq); } }
                const eku = try encodeExtensionEntry(alloc, &OID_EXT_EKU, ext.critical, seq);
                defer { unsafe { alloc.free(eku); } }
                try ext_list.appendSlice(eku);
            } else if (strEq(ext.name, "subjectAltName")) {
                const san = try encodeSan(alloc, common_name, ext.alt_names, ext.critical);
                defer { unsafe { alloc.free(san); } }
                try ext_list.appendSlice(san);
            }
        }
    } else {
        const bc = try encodeBasicConstraints(alloc, false, true);
        defer { unsafe { alloc.free(bc); } }
        const ku = try encodeKeyUsage(alloc, 0xA000, true);
        defer { unsafe { alloc.free(ku); } }
        let eku_body = std.ArrayList(u8).empty;
        defer eku_body.deinit(alloc);
        try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_SERVER_AUTH);
        try appendDerTlv(alloc, &eku_body, TAG_OID, &OID_EKU_CLIENT_AUTH);
        const eku_seq = try wrapDerTlv(alloc, TAG_SEQUENCE, eku_body.items);
        defer { unsafe { alloc.free(eku_seq); } }
        const eku = try encodeExtensionEntry(alloc, &OID_EXT_EKU, false, eku_seq);
        defer { unsafe { alloc.free(eku); } }
        const san = try encodeSan(alloc, common_name, null, false);
        defer { unsafe { alloc.free(san); } }
        try ext_list.appendSlice(bc);
        try ext_list.appendSlice(ku);
        try ext_list.appendSlice(eku);
        try ext_list.appendSlice(san);
    }
    const ext_seq = try wrapDerTlv(alloc, TAG_SEQUENCE, ext_list.items);
    defer { unsafe { alloc.free(ext_seq); } }
    return wrapDerTlv(alloc, 0xA3, ext_seq);
}

fn signCertificateDer(
    alloc: std.mem.Allocator,
    serial_bytes: []const u8,
    subject_attrs: []const CertificateField,
    issuer_attrs: []const CertificateField,
    not_before_unix: i64,
    not_after_unix: i64,
    subject_pub: EcdsaP256.PublicKey,
    signing_kp: EcdsaP256.KeyPair,
    extensions: ([]const ExtensionSpec)?,
): ![]u8 {
    const v3_int_bytes: [1]u8 = [ 0x02 ];
    const v3_int = try wrapDerTlv(alloc, TAG_INTEGER, &v3_int_bytes);
    defer { unsafe { alloc.free(v3_int); } }
    const v3_tag = try wrapDerTlv(alloc, 0xA0, v3_int);
    defer { unsafe { alloc.free(v3_tag); } }

    const serial_tlv = try encodeDerPositiveInt(alloc, serial_bytes);
    defer { unsafe { alloc.free(serial_tlv); } }

    const sig_oid = try wrapDerTlv(alloc, TAG_OID, &OID_ECDSA_SHA256);
    defer { unsafe { alloc.free(sig_oid); } }
    const sig_alg = try wrapDerTlv(alloc, TAG_SEQUENCE, sig_oid);
    defer { unsafe { alloc.free(sig_alg); } }

    const issuer_der = try encodeX509Name(alloc, issuer_attrs);
    defer { unsafe { alloc.free(issuer_der); } }

    const nb_tlv = try encodeDerUtcTime(alloc, not_before_unix);
    defer { unsafe { alloc.free(nb_tlv); } }
    const na_tlv = try encodeDerUtcTime(alloc, not_after_unix);
    defer { unsafe { alloc.free(na_tlv); } }
    let val_body = OwnedBytes.init(alloc);
    try val_body.appendSlice(nb_tlv);
    try val_body.appendSlice(na_tlv);
    const validity_der = try wrapDerTlv(alloc, TAG_SEQUENCE, val_body.items);
    defer { unsafe { alloc.free(validity_der); } }

    const subject_der = try encodeX509Name(alloc, subject_attrs);
    defer { unsafe { alloc.free(subject_der); } }
    const spki_der = try encodeEcSpki(alloc, subject_pub);
    defer { unsafe { alloc.free(spki_der); } }

    let cn: []const u8 = "localhost";
    for (i of 0..subject_attrs.len) {
        if (strEq(attrShortOidName(subject_attrs[i]), "CN")) {
            cn = subject_attrs[i].value;
            break;
        }
    }
    const exts_der = try buildExtensionsDer(alloc, extensions, cn);
    defer { unsafe { alloc.free(exts_der); } }

    let tbs_body = OwnedBytes.init(alloc);
    try tbs_body.appendSlice(v3_tag);
    try tbs_body.appendSlice(serial_tlv);
    try tbs_body.appendSlice(sig_alg);
    try tbs_body.appendSlice(issuer_der);
    try tbs_body.appendSlice(validity_der);
    try tbs_body.appendSlice(subject_der);
    try tbs_body.appendSlice(spki_der);
    try tbs_body.appendSlice(exts_der);
    const tbs_cert = try wrapDerTlv(alloc, TAG_SEQUENCE, tbs_body.items);
    defer { unsafe { alloc.free(tbs_cert); } }

    const sig = try signing_kp.sign(tbs_cert, null);
    let sig_der_buf: [EcdsaP256.Signature.der_encoded_length_max]u8 = undefined;
    const sig_der = sig.toDer(&sig_der_buf);
    let sig_bs_body = OwnedBytes.init(alloc);
    try sig_bs_body.appendByte(0x00);
    try sig_bs_body.appendSlice(sig_der);

    let cert_body = std.ArrayList(u8).empty;
    defer cert_body.deinit(alloc);
    try cert_body.appendSlice(alloc, tbs_cert);
    try cert_body.appendSlice(alloc, sig_alg);
    try appendDerTlv(alloc, &cert_body, TAG_BIT_STRING, sig_bs_body.items);
    return wrapDerTlv(alloc, TAG_SEQUENCE, cert_body.items);
}

fn formatSha1Fingerprint(alloc: std.mem.Allocator, cert_der: []const u8): ![]u8 {
    let digest: [20]u8 = undefined;
    std.crypto.hash.Sha1.hash(cert_der, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, 20 * 3 - 1) };
    for (i of 0..20) {
        out[i * 3] = hex_chars[(digest[i] >> 4) & 0x0F];
        out[i * 3 + 1] = hex_chars[digest[i] & 0x0F];
        if (i < 19) out[i * 3 + 2] = ':';
    }
    return out;
}

fn formatSerialHex(alloc: std.mem.Allocator, serial_bytes: []const u8): ![]u8 {
    const hex_chars = "0123456789abcdef";
    let raw_hex = try unsafe { alloc.alloc(u8, serial_bytes.len * 2) };
    defer { unsafe { alloc.free(raw_hex); } }
    for (i of 0..serial_bytes.len) {
        raw_hex[i * 2] = hex_chars[(serial_bytes[i] >> 4) & 0x0F];
        raw_hex[i * 2 + 1] = hex_chars[serial_bytes[i] & 0x0F];
    }
    return toPositiveHex(alloc, raw_hex);
}

/// Generate a self-signed X.509 v3 certificate, ECDSA P-256 key pair, and SHA-1 fingerprint.
pub fn generate(
    alloc: std.mem.Allocator,
    attrs_opt: ([]const CertificateField)?,
    options: GenerateOptions,
): !GeneratedCert {
    const attrs: []const CertificateField = attrs_opt ?? &DEFAULT_ATTRS;
    let seed: [32]u8 = undefined;
    fillRandom(&seed);
    const kp = try EcdsaP256.KeyPair.generateDeterministic(seed);

    let serial_bytes: [9]u8 = undefined;
    fillRandom(&serial_bytes);
    serial_bytes[0] = (serial_bytes[0] & 0x7F) | 0x01;

    const not_before: i64 = options.not_before_unix ?? 1735689600;
    const days_secs: i64 = @as(i64, @intCast(options.days)) * 86400;
    const not_after: i64 = options.not_after_unix ?? (not_before + days_secs);

    const cert_der = try signCertificateDer(
        alloc, &serial_bytes, attrs, attrs, not_before, not_after, kp.public_key, kp, options.extensions,
    );
    defer { unsafe { alloc.free(cert_der); } }
    const pkcs8_der = try encodeEcPkcs8(alloc, kp);
    defer { unsafe { alloc.free(pkcs8_der); } }
    const spki_der = try encodeEcSpki(alloc, kp.public_key);
    defer { unsafe { alloc.free(spki_der); } }

    let result = GeneratedCert{
        private_pem: try encodePemBlock(alloc, "PRIVATE KEY", pkcs8_der),
        public_pem: try encodePemBlock(alloc, "PUBLIC KEY", spki_der),
        cert: try encodePemBlock(alloc, "CERTIFICATE", cert_der),
        fingerprint: try formatSha1Fingerprint(alloc, cert_der),
        subject: try convertAttributes(alloc, attrs),
        serial_hex: try formatSerialHex(alloc, &serial_bytes),
    };
    errdefer result.deinit(alloc);

    if (options.client_certificate.enabled) {
        let cli_seed: [32]u8 = undefined;
        fillRandom(&cli_seed);
        const cli_kp = try EcdsaP256.KeyPair.generateDeterministic(cli_seed);
        let cli_serial: [9]u8 = undefined;
        fillRandom(&cli_serial);
        cli_serial[0] = (cli_serial[0] & 0x7F) | 0x01;

        let cli_attrs = try unsafe { alloc.alloc(CertificateField, attrs.len) };
        defer { unsafe { alloc.free(cli_attrs); } }
        for (i of 0..attrs.len) {
            cli_attrs[i] = attrs[i];
            if (strEq(attrShortOidName(attrs[i]), "CN")) {
                cli_attrs[i] = CertificateField{ name: "commonName", value: options.client_certificate.cn };
            }
        }
        const cli_nb = options.client_certificate.not_before_unix ?? not_before;
        const cli_na = options.client_certificate.not_after_unix ?? (cli_nb + 365 * 86400);
        const cli_cert_der = try signCertificateDer(
            alloc, &cli_serial, cli_attrs, attrs, cli_nb, cli_na, cli_kp.public_key, kp, null,
        );
        defer { unsafe { alloc.free(cli_cert_der); } }
        const cli_pkcs8 = try encodeEcPkcs8(alloc, cli_kp);
        defer { unsafe { alloc.free(cli_pkcs8); } }
        const cli_spki = try encodeEcSpki(alloc, cli_kp.public_key);
        defer { unsafe { alloc.free(cli_spki); } }

        result.client_private = try encodePemBlock(alloc, "PRIVATE KEY", cli_pkcs8);
        result.client_public = try encodePemBlock(alloc, "PUBLIC KEY", cli_spki);
        result.client_cert = try encodePemBlock(alloc, "CERTIFICATE", cli_cert_der);
    }
    return result;
}
