# vte-generate-state-changes@0.2.0 (Agent Quickref)

> VT500 state transition table generator and DSL parser in pure CP (1:1 port of crates.io/vte_generate_state_changes) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "vte-generate-state-changes";` | Full types: `src/index.d.cp`

## Functions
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
