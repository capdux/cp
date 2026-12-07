[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# merlin

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Composable proof transcripts for public-coin arguments of knowledge

## 安装与导入

```bash
cap add merlin
```

```cp
import { encodeU64 } from "merlin";
```

## 核心导出 API

- `export fn encodeU64(x: u64): [8]u8;`
- `export fn encodeUsizeAsU32(x: usize): [4]u8;`
