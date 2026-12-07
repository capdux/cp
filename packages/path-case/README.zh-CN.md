[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# path-case

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into a lower case string with slashes between words (npm path-case 1:1 port in pure CP)

## 安装与导入

```bash
cap add path-case
```

```cp
import { pathCase } from "path-case";
```

## 核心导出 API

- `export fn pathCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn pathCaseWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`path-case@4.0.0`)，许可证：MIT
