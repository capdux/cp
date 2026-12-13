[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# selfsigned

> Version: `5.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate self-signed X.509 certificates, ECDSA key pairs, SHA-1 fingerprints, and PKCS#7 bundles

## Install & Import

```bash
cap add selfsigned
```

```cp
import { toPositiveHex } from "selfsigned";
```

## Core Exported API

- `export class CertificateField`
- `export class AltName`
- `export class ExtensionSpec`
- `export class ClientCertOptions`
- `export class CaOptions`
- `export class GenerateOptions`
- `export class GeneratedCert`
- `export fn toPositiveHex(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;`
- `export fn getAlgorithmName(key: &[]u8): &[]u8;`
- `export fn normalizeECCurve(curve_name: &[]u8): &[]u8;`
- `export fn attrShortOidName(attr: CertificateField): &[]u8;`
- `export fn convertAttributes(alloc: std.mem.Allocator, attrs: &[]CertificateField): ![]u8;`
- `export fn oidBytesForAttr(short_name: &[]u8): &[]u8;`
- `export fn encodeX509Name(alloc: std.mem.Allocator, attrs: &[]CertificateField): ![]u8;`
- `export fn encodeDerPositiveInt(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn encodeDerUtcTime(alloc: std.mem.Allocator, unix_secs: i64): ![]u8;`
- `export fn encodeEcAlgId(alloc: std.mem.Allocator): ![]u8;`
- `export fn encodeEcSpki(alloc: std.mem.Allocator, pub_key: EcdsaP256.PublicKey): ![]u8;`
- `export fn encodeEcPkcs8(alloc: std.mem.Allocator, kp: EcdsaP256.KeyPair): ![]u8;`
- `export fn encodeExtensionEntry(alloc: std.mem.Allocator, oid: &[]u8, critical: bool, extn_value: &[]u8): ![]u8;`
- `export fn encodeBasicConstraints(alloc: std.mem.Allocator, is_ca: bool, critical: bool): ![]u8;`
- `export fn encodeKeyUsage(alloc: std.mem.Allocator, bits: u16, critical: bool): ![]u8;`
- `export fn encodeSan(alloc: std.mem.Allocator, common_name: &[]u8, alt_names_opt: (&[]AltName)?, critical: bool): ![]u8;`
- `export fn buildExtensionsDer(alloc: std.mem.Allocator, user_exts_opt: (&[]ExtensionSpec)?, common_name: &[]u8): ![]u8;`
- `export fn signCertificateDer(alloc: std.mem.Allocator, serial_bytes: &[]u8, subject_attrs: &[]CertificateField, issuer_attrs: &[]CertificateField, not_before_unix: i64, not_after_unix: i64, subject_pub: EcdsaP256.PublicKey, signing_kp: EcdsaP256.KeyPair, extensions: (&[]ExtensionSpec)?): ![]u8;`
- `export fn formatSha1Fingerprint(alloc: std.mem.Allocator, cert_der: &[]u8): ![]u8;`
- `export fn formatSerialHex(alloc: std.mem.Allocator, serial_bytes: &[]u8): ![]u8;`
- `export fn generate(alloc: std.mem.Allocator, attrs_opt: (&[]CertificateField)?, options: GenerateOptions): !GeneratedCert;`
