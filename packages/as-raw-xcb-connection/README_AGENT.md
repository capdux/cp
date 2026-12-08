# as-raw-xcb-connection@1.0.1 (Agent Quickref)

> Opaque xcb_connection_t pointer wrapper and ValidConnection interoperability in pure CP (1:1 port of crates.io/as-raw-xcb-connection) | License: MIT OR Apache-2.0
> Import: `import { ... } from "as-raw-xcb-connection";` | Full types: `src/index.d.cp`

## Functions
- `export fn asRawXcbConnection(conn: auto): &mut xcb_connection_t;`
- `export fn supportsAsRawXcbConnection(comptime T: type): bool;`
