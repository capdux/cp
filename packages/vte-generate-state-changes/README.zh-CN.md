[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# vte-generate-state-changes

> 版本：`0.2.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

VT500 state transition table generator and DSL parser in pure CP (1:1 port of crates.io/vte_generate_state_changes)

## 安装与导入

```bash
cap add vte-generate-state-changes
```

```cp
import { pack } from "vte-generate-state-changes";
```

## 核心导出 API

- `export fn pack(state: u8, action: u8): u8;`
- `export fn unpackState(entry: u8): u8;`
- `export fn unpackAction(entry: u8): u8;`
- `export fn emptyTable(): StateTable;`
- `export fn applyRule(table: &mut StateTable, rule: StateChangeRule): !void;`
- `export fn generateStateChanges(rules: &[]StateChangeRule): !StateTable;`
- `export fn parseByteLiteral(raw: &[]u8): !u8;`
- `export fn parseRuleLine(line: &[]u8): !StateChangeRule;`
- `export fn parseStateChangesDsl(dsl: &[]u8): !StateTable;`
- `export fn lookup(table: &StateTable, state: u8, byte: u8): u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`vte_generate_state_changes@0.2.0`)，许可证：Apache-2.0 OR MIT
