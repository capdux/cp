[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/blst

> Version: `1.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

blst native Rust BLS12-381 signature & pairing library C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/blst
```

```cp
import { version } from "@cap/blst";
```

## Core Exported API

- `export error BlstError { InvalidInput, KeyGenFailed, SignFailed, AggregateFailed }`
- `export class KeyPair`
- `export fn version(): &[]u8;`
- `export fn keyGen(ikm: &[]u8): !KeyPair;`
- `export fn sign(sk: [32]u8, msg: &[]u8, dst: &[]u8): ![96]u8;`
- `export fn verify(pk: [48]u8, sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;`
- `export fn aggregateSigs(sigs_flat: &[]u8, count: usize): ![96]u8;`
- `export fn fastAggregateVerify(pks_flat: &[]u8, count: usize, agg_sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`blst@0.3.17`) (https://github.com/supranational/blst), License: Apache-2.0
