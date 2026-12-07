[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# filename-reserved-regex

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Regular expression and matchers for reserved filename characters and Windows device names (npm filename-reserved-regex 1:1 port in pure CP)

## 安装与导入

```bash
cap add filename-reserved-regex
```

```cp
import { isReservedChar } from "filename-reserved-regex";
```

## 核心导出 API

- `export fn isReservedChar(c: u8): bool;`
- `export fn hasFilenameReserved(input: &[]u8): bool;`
- `export fn replaceFilenameReserved(alloc: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn isWindowsReservedName(input: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`filename-reserved-regex@4.1.0`)，许可证：MIT
