[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# libsecp256k1-gen-genmult

> 版本：`0.3.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Precomputed secp256k1 ECMultGen 2D table codegen formatter in pure CP (1:1 port of crates.io/libsecp256k1-gen-genmult)

## 安装与导入

```bash
cap add libsecp256k1-gen-genmult
```

```cp
import { generateTo } from "libsecp256k1-gen-genmult";
```

## 核心导出 API

- `export fn generateTo(allocator: std.mem.Allocator, rows: &[]&[]AffineStorage): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`libsecp256k1-gen-genmult@0.3.0`)，许可证：Apache-2.0
