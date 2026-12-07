[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# path-root-regex

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Regular expression for getting the root of a posix or windows filepath.

## 安装与导入

```bash
cap add path-root-regex
```

```cp
import { isSlash } from "path-root-regex";
```

## 核心导出 API

- `export fn isSlash(c: u8): bool;`
- `export fn pathRootRegex(): &[]u8;`
- `export fn matchPathRoot(filepath: &[]u8): PathRootMatch;`
- `export fn execPathRoot(filepath: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`path-root-regex@0.1.2`)，许可证：MIT
