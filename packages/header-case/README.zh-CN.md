[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# header-case

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into a dash separated string of capitalized words (npm header-case 1:1 port in pure CP)

## 安装与导入

```bash
cap add header-case
```

```cp
import { headerCaseWithOptions } from "header-case";
```

## 核心导出 API

- `export fn headerCaseWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn headerCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`header-case@3.0.0`)，许可证：MIT
