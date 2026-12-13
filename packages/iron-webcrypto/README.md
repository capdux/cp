[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# iron-webcrypto

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Iron v2 authenticated encrypted cookie/token seal & unseal (PBKDF2-SHA1 + AES-256-CBC / AES-128-CTR + HMAC-SHA256 + base64url, reuses cap:crypto & cap:base64)

## Install & Import

```bash
cap add iron-webcrypto
```

```cp
import { randomBits } from "iron-webcrypto";
```

## Core Exported API

- `export error IronError { EmptyPassword, PasswordTooShort, KeyTooSmall, MissingSalt, InvalidPasswordId, InvalidSealFormat, WrongMacPrefix, InvalidExpiration, ExpiredSeal, BadHmac, InvalidIvLength, InvalidCiphertext, InvalidPadding, PasswordNotFound, OutOfMemory }`
- `export enum AlgorithmKind`
- `export class KeyOptions`
- `export class SealOptions`
- `export class PasswordSpec`
- `export class GeneratedKey`
- `export class EncryptResult`
- `export class HmacResult`
- `export fn randomBits(alloc: std.mem.Allocator, bits: usize): ![]u8;`
- `export fn bytesToHexAlloc(alloc: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn generateKey(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions): !GeneratedKey;`
- `export fn aes256CbcEncrypt(alloc: std.mem.Allocator, key: [32]u8, iv: [16]u8, data: &[]u8): ![]u8;`
- `export fn aes256CbcDecrypt(alloc: std.mem.Allocator, key: [32]u8, iv: [16]u8, data: &[]u8): ![]u8;`
- `export fn aes128CtrCrypt(alloc: std.mem.Allocator, key: [16]u8, iv: [16]u8, data: &[]u8): ![]u8;`
- `export fn encrypt(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions, data: &[]u8): !EncryptResult;`
- `export fn decrypt(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions, data: &[]u8): ![]u8;`
- `export fn hmacWithPassword(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions, data: &[]u8): !HmacResult;`
- `export fn isValidPasswordId(id: &[]u8): bool;`
- `export fn seal(alloc: std.mem.Allocator, payload: &[]u8, pass: PasswordSpec, opts: SealOptions, now_ms: i64): ![]u8;`
- `export fn unseal(alloc: std.mem.Allocator, sealed: &[]u8, pass: PasswordSpec, opts: SealOptions, now_ms: i64): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`iron-webcrypto@2.0.0`) (https://github.com/brc-dd/iron-webcrypto), License: MIT
