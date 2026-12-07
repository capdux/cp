[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ecc-jsbn

> 版本：`0.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Elliptic Curve Cryptography over jsbn BigInteger: secp128r1/secp160r1/secp192r1/secp224r1/secp256r1, ECPointFp, ECDH

## 安装与导入

```bash
cap add ecc-jsbn
```

```cp
import { getCurveByName } from "ecc-jsbn";
```

## 核心导出 API

- `export enum NamedCurve`
- `export fn getCurveByName(allocator: std.mem.Allocator, kind: NamedCurve): !X9ECParameters;`
