[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# simplecss

> 版本：`0.2.2` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A simple CSS 2 parser and selector (pure CP 1:1 port of crates.io/simplecss).

## 安装与导入

```bash
cap add simplecss
```

```cp
import { specificityGreater } from "simplecss";
```

## 核心导出 API

- `export fn specificityGreater(a: [3]u8, b: [3]u8): bool;`
- `export fn consumeStatement(allocator: std.mem.Allocator, s: &mut Stream, rules: &mut std.ArrayList(Rule)): UnitResult;`
- `export fn consumeAtRule(s: &mut Stream): UnitResult;`
- `export fn consumeRuleSet(allocator: std.mem.Allocator, s: &mut Stream, rules: &mut std.ArrayList(Rule)): UnitResult;`
- `export fn consumeBlock(s: &mut Stream);`
- `export fn consumeUntilBlockEnd(s: &mut Stream);`
- `export fn consumeDeclarations(allocator: std.mem.Allocator, s: &mut Stream): std.ArrayList(Declaration);`
- `export fn consumeDeclaration(s: &mut Stream): DeclarationResult;`
- `export fn consumeDigits(s: &mut Stream);`
- `export fn consumeTerm(s: &mut Stream): UnitResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`simplecss@0.2.2`)，许可证：Apache-2.0 OR MIT
