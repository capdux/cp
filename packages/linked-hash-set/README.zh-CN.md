[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# linked-hash-set

> 版本：`0.1.6` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

HashSet with insertion ordering (pure CP 1:1 port of crates.io/linked_hash_set).

## 安装与导入

```bash
cap add linked-hash-set
```

```cp
import { LinkedHashSetWithContext } from "linked-hash-set";
```

## 核心导出 API

- `export fn LinkedHashSetWithContext(comptime T: type, comptime Context: type): type;`
- `export fn LinkedHashSet(comptime T: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`linked_hash_set@0.1.6`)，许可证：Apache-2.0
