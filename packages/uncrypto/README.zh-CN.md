[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uncrypto

> 版本：`0.1.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Universal WebCrypto-compatible API (getRandomValues, randomUUID, subtle digest/HMAC) reusing built-in cap:crypto (migrated from npm/uncrypto@0.1.3)

## 安装与导入

```bash
cap add uncrypto
```

```cp
import { parseAlgorithm } from "uncrypto";
```

## 核心导出 API

- `export enum DigestAlgorithm`
- `export fn parseAlgorithm(name: &[]u8): !DigestAlgorithm;`
- `export fn getRandomValues(out: []u8): []u8;`
- `export fn randomUUID(): &[]u8;`
- `export fn subtleDigest(allocator: std.mem.Allocator, algo_name: &[]u8, data: &[]u8): ![]u8;`
- `export fn subtleSignHmac(allocator: std.mem.Allocator, hash_name: &[]u8, key: &[]u8, data: &[]u8): ![]u8;`
- `export fn subtleVerifyHmac(allocator: std.mem.Allocator, hash_name: &[]u8, key: &[]u8, signature: &[]u8, data: &[]u8): !bool;`
