[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# vte-generate-state-changes

> Version: `0.2.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

VT500 state transition table generator and DSL parser in pure CP (1:1 port of crates.io/vte_generate_state_changes)

## Install & Import

```bash
cap add vte-generate-state-changes
```

```cp
import { pack } from "vte-generate-state-changes";
```

## Core Exported API

- `export class StateChangeRule`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`vte_generate_state_changes@0.2.0`) (https://github.com/alacritty/vte), License: Apache-2.0 OR MIT
