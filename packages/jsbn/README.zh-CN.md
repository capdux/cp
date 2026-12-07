[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# jsbn

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Arbitrary-precision BigInteger arithmetic library (RSA, modular exponentiation, primality)

## 安装与导入

```bash
cap add jsbn
```

```cp
import { nbi } from "jsbn";
```

## 核心导出 API

- `export fn nbi(allocator: std.mem.Allocator): !BigInteger;`
- `export fn nbv(allocator: std.mem.Allocator, v: i32): !BigInteger;`
