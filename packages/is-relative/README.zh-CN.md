[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-relative

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns true if the path appears to be relative (port of jonschlinkert/is-relative)

## 安装与导入

```bash
cap add is-relative
```

```cp
import { isRelative } from "is-relative";
```

## 核心导出 API

- `export fn isRelative(filepath: &[]u8): bool;`
- `export fn isRelativePosix(filepath: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`is-relative@1.0.0`)，许可证：MIT
