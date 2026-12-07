# path-is-inside@1.0.2 (Agent Quickref)

> Tests whether one path is inside another path | License: WTFPL OR MIT
> Import: `import { ... } from "path-is-inside";` | Full types: `src/index.d.cp`

## Functions
- `export fn pathIsInside(the_path: &[]u8, potential_parent: &[]u8): bool;`
- `export fn pathIsInsideWithPlatform(the_path: &[]u8, potential_parent: &[]u8, sep: u8, case_insensitive: bool): bool;`
- `export fn stripTrailingSep(the_path: &[]u8, sep: u8): &[]u8;`
