[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ts-interface-checker

> 版本：`1.0.2` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Runtime library to validate data against TypeScript interfaces, unions, intersections, tuples, enums, and literals (npm ts-interface-checker 1:1 port in pure CP)

## 安装与导入

```bash
cap add ts-interface-checker
```

```cp
import { createCheckers } from "ts-interface-checker";
```

## 核心导出 API

- `export fn createCheckers(allocator: std.mem.Allocator, entries: &[]NamedTypeEntry): !CheckerSuite;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`ts-interface-checker@1.0.2`)，许可证：Apache-2.0
