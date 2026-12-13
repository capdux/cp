# @cap/blst@1.0.0 (Agent Quickref)

> blst native Rust BLS12-381 signature & pairing library C-ABI bindings for CP | License: Apache-2.0
> Import: `import { ... } from "@cap/blst";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error BlstError { InvalidInput, KeyGenFailed, SignFailed, AggregateFailed }`
- `export class KeyPair`

## Functions
- `export fn version(): &[]u8;`
- `export fn keyGen(ikm: &[]u8): !KeyPair;`
- `export fn sign(sk: [32]u8, msg: &[]u8, dst: &[]u8): ![96]u8;`
- `export fn verify(pk: [48]u8, sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;`
- `export fn aggregateSigs(sigs_flat: &[]u8, count: usize): ![96]u8;`
- `export fn fastAggregateVerify(pks_flat: &[]u8, count: usize, agg_sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;`
