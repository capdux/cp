[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tweetnacl

> Version: `1.0.3` | License: `Unlicense` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Port of TweetNaCl cryptographic library (XSalsa20-Poly1305 secretbox, Curve25519 box & scalarMult, Ed25519 sign, SHA-512 hash, constant-time verify) (npm tweetnacl 1:1 port in pure CP)

## Install & Import

```bash
cap add tweetnacl
```

```cp
import { checkKeyAndNonce } from "tweetnacl";
```

## Core Exported API

- `export class BoxKeyPair`
- `export class SignKeyPair`
- `export fn checkKeyAndNonce(key: &[]u8, nonce: &[]u8): !void;`
- `export fn checkBoxKeys(public_key: &[]u8, secret_key: &[]u8): !void;`
- `export fn cleanup(buf: []u8);`
- `export fn randomBytes(allocator: std.mem.Allocator, n: usize): ![]u8;`
- `export fn randomBytesInto(buf: []u8);`
- `export fn secretbox(allocator: std.mem.Allocator, msg: &[]u8, nonce: &[]u8, key: &[]u8): ![]u8;`
- `export fn secretboxOpen(allocator: std.mem.Allocator, box_data: &[]u8, nonce: &[]u8, key: &[]u8): !([]u8)?;`
- `export fn scalarMult(n: &[]u8, p: &[]u8): ![32]u8;`
- `export fn scalarMultBase(n: &[]u8): ![32]u8;`
- `export fn boxBefore(public_key: &[]u8, secret_key: &[]u8): ![32]u8;`
- `export fn boxAfter(allocator: std.mem.Allocator, msg: &[]u8, nonce: &[]u8, shared_key: &[]u8): ![]u8;`
- `export fn box(allocator: std.mem.Allocator, msg: &[]u8, nonce: &[]u8, public_key: &[]u8, secret_key: &[]u8): ![]u8;`
- `export fn boxOpenAfter(allocator: std.mem.Allocator, box_data: &[]u8, nonce: &[]u8, shared_key: &[]u8): !([]u8)?;`
- `export fn boxOpen(allocator: std.mem.Allocator, box_data: &[]u8, nonce: &[]u8, public_key: &[]u8, secret_key: &[]u8): !([]u8)?;`
- `export fn boxKeyPair(): BoxKeyPair;`
- `export fn boxKeyPairFromSecretKey(secret_key: &[]u8): !BoxKeyPair;`
- `export fn sign(allocator: std.mem.Allocator, msg: &[]u8, secret_key: &[]u8): ![]u8;`
- `export fn signOpen(allocator: std.mem.Allocator, signed_msg: &[]u8, public_key: &[]u8): !([]u8)?;`
- `export fn signDetached(allocator: std.mem.Allocator, msg: &[]u8, secret_key: &[]u8): ![64]u8;`
- `export fn signDetachedVerify(allocator: std.mem.Allocator, msg: &[]u8, sig: &[]u8, public_key: &[]u8): !bool;`
- `export fn signKeyPair(): SignKeyPair;`
- `export fn signKeyPairFromSecretKey(secret_key: &[]u8): !SignKeyPair;`
- `export fn signKeyPairFromSeed(seed: &[]u8): !SignKeyPair;`
- `export fn hash(msg: &[]u8): [64]u8;`
- `export fn verify(x: &[]u8, y: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`tweetnacl@1.0.3`) (https://github.com/dchest/tweetnacl-js), License: Unlicense
