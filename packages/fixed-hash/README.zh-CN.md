[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fixed-hash

> 版本：`0.8.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fixed-size hash byte arrays H32/H64/H128/H160/H256/H512 with hex, bitwise, cmp, byteorder, zero, and random — 1:1 port of crates.io/fixed-hash

## 安装与导入

```bash
cap add fixed-hash
```

```cp
import { fixedHashSize } from "fixed-hash";
```

## 核心导出 API

- `export fn fixedHashSize(comptime n_bytes: usize): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`fixed-hash@0.8.0`)，许可证：MIT OR Apache-2.0
