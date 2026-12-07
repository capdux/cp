# index-to-position@1.2.0 (Agent Quickref)

> Convert a string index to its line and column position | License: MIT
> Import: `import { ... } from "index-to-position";` | Full types: `src/index.d.cp`

## Functions
- `export fn getOffsets(options: Options): Offsets;`
- `export fn getPosition(text: &[]u8, textIndex: usize, options: Options): Position;`
- `export fn indexToPosition(text: &[]u8, textIndex: i64, options: Options): Position ! IndexToPositionError;`
