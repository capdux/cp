[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sparse-bitfield

> 版本：`3.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Bitfield implementation that allocates a series of 1kb buffers instead of one big buffer

## 安装与导入

```bash
cap add sparse-bitfield
```

```cp
import { powerOfTwo } from "sparse-bitfield";
```

## 核心导出 API

- `export fn powerOfTwo(x: usize): bool;`
