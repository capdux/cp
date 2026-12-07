[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# emojis-list

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Complete list of 3075 standard Unicode emoji sequences with lookup utilities

## 安装与导入

```bash
cap add emojis-list
```

```cp
import { len } from "emojis-list";
```

## 核心导出 API

- `export fn len(): usize;`
- `export fn get(index: usize): string?;`
- `export fn indexOf(emoji: string): usize?;`
- `export fn isEmoji(s: string): bool;`
- `export fn countMatchingPrefix(prefix: string): usize;`
