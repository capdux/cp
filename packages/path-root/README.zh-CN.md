[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# path-root

> 版本：`0.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get the root of a posix or windows filepath.

## 安装与导入

```bash
cap add path-root
```

```cp
import { pathRoot } from "path-root";
```

## 核心导出 API

- `export fn pathRoot(filepath: &[]u8): &[]u8;`
- `export fn pathRootOpt(filepath: (&[]u8)?): !&[]u8;`
- `export fn pathRootParts(filepath: &[]u8): PathRootMatch;`
- `export fn hasPathRoot(filepath: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`path-root@0.1.1`)，许可证：MIT
