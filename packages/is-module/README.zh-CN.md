[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-module

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if a JavaScript source string contains ES6 module import/export syntax

## 安装与导入

```bash
cap add is-module
```

```cp
import { isWs } from "is-module";
```

## 核心导出 API

- `export fn isWs(c: u8): bool;`
- `export fn isBoundaryChar(c: u8): bool;`
- `export fn isIdentStart(c: u8): bool;`
- `export fn isIdentContinue(c: u8): bool;`
- `export fn skipSpaces(src: &[]u8, start: usize): usize;`
- `export fn matchesImportStmt(src: &[]u8, pos: usize): bool;`
- `export fn matchesExportStmt(src: &[]u8, pos: usize): bool;`
- `export fn isModule(source: &[]u8): bool;`
