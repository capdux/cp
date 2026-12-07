# type-map@0.5.1 (Agent Quickref)

> A typesafe store which can store one value of each type — 1:1 port of crates.io/type-map | License: MIT/Apache-2.0
> Import: `import { ... } from "type-map";` | Full types: `src/index.d.cp`

## Functions
- `export fn typeIdOf(comptime T: type): TypeId;`
- `export fn OccupiedEntry(comptime T: type): type;`
- `export fn VacantEntry(comptime T: type): type;`
- `export fn Entry(comptime T: type): type;`
