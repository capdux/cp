[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/blst

> 版本：`1.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

blst native Rust BLS12-381 signature & pairing library C-ABI bindings for CP

## 安装与导入

```bash
cap add @cap/blst
```

```cp
import { version } from "@cap/blst";
```

## 核心导出 API

- `export error BlstError { InvalidInput, KeyGenFailed, SignFailed, AggregateFailed }`
- `export class KeyPair`
- `export fn version(): &[]u8;`
- `export fn keyGen(ikm: &[]u8): !KeyPair;`
- `export fn sign(sk: [32]u8, msg: &[]u8, dst: &[]u8): ![96]u8;`
- `export fn verify(pk: [48]u8, sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;`
- `export fn aggregateSigs(sigs_flat: &[]u8, count: usize): ![96]u8;`
- `export fn fastAggregateVerify(pks_flat: &[]u8, count: usize, agg_sig: [96]u8, msg: &[]u8, dst: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`blst@0.3.17`)（https://github.com/supranational/blst），许可证：Apache-2.0
