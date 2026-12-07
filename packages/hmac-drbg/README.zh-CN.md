[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hmac-drbg

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Deterministic random bit generator (HMAC-DRBG, NIST SP 800-90A) in pure CP

## 安装与导入

```bash
cap add hmac-drbg
```

```cp
import { hmacStrength } from "hmac-drbg";
```

## 核心导出 API

- `export enum Encoding`
- `export fn hmacStrength(alg: HashAlg): usize;`
- `export fn hexNibble(c: u8): !u8;`
- `export fn decodeInput(alloc: std.mem.Allocator, data: &[]u8, enc: Encoding): ![]u8;`
