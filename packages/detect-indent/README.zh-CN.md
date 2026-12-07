[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# detect-indent

> 版本：`7.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect the indentation of code

## 安装与导入

```bash
cap add detect-indent
```

```cp
import { indentTypeToString } from "detect-indent";
```

## 核心导出 API

- `export enum IndentType`
- `export fn indentTypeToString(kind: IndentType): &[]u8;`
- `export fn shouldIgnoreSingleSpace(ignoreSingleSpaces: bool, indentKind: IndentType, value: usize): bool;`
- `export fn encodeIndentsKey(allocator: std.mem.Allocator, indentKind: IndentType, indentAmount: usize): ![]u8;`
- `export fn decodeIndentsKey(indentsKey: &[]u8): !DecodedIndentsKey;`
- `export fn makeIndentString(allocator: std.mem.Allocator, kind: IndentType, amount: usize): ![]u8;`
- `export fn matchLeadingIndent(line: &[]u8): LeadingMatch?;`
- `export fn findEntryIndex(entries: &[]IndentMapEntry, key: &[]u8): usize?;`
- `export fn freeEntries(allocator: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(IndentMapEntry));`
- `export fn makeIndentsMap(allocator: std.mem.Allocator, text: &[]u8, ignoreSingleSpaces: bool): !std.ArrayListUnmanaged(IndentMapEntry);`
- `export fn getMostUsedKey(indents: &[]IndentMapEntry): (&[]u8)?;`
- `export fn detectIndent(allocator: std.mem.Allocator, text: &[]u8): !Indent;`
