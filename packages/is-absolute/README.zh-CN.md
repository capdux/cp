[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-absolute

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

POSIX and Windows absolute, relative, and UNC path checker in pure CP (port of jonschlinkert/is-absolute)

## 安装与导入

```bash
cap add is-absolute
```

```cp
import { posix } from "is-absolute";
```

## 核心导出 API

- `export fn posix(fp: &[]u8): bool;`
- `export fn isUnc(fp: &[]u8): bool;`
- `export fn isRelative(fp: &[]u8): bool;`
- `export fn isRelativePosix(fp: &[]u8): bool;`
- `export fn win32(fp: &[]u8): bool;`
- `export fn isAbsolute(fp: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`is-absolute@1.0.0`)，许可证：MIT
