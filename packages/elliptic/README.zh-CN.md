[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# elliptic

> 版本：`6.6.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast elliptic-curve cryptography in pure CP (ECDSA, ECDH, EdDSA, secp256k1, NIST P-192/P-224/P-256/P-384/P-521, Curve25519, Ed25519)

## 安装与导入

```bash
cap add elliptic
```

```cp
import { ec } from "elliptic";
```

## 核心导出 API

- `export fn ec(curve_name: string): !EC;`
- `export fn eddsa(curve_name: string): !EdDSA;`
- `export fn rand(alloc: std.mem.Allocator, len: usize): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`elliptic@6.6.1`)，许可证：MIT
