[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# as-raw-xcb-connection

> Version: `1.0.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Opaque xcb_connection_t pointer wrapper and ValidConnection interoperability in pure CP (1:1 port of crates.io/as-raw-xcb-connection)

## Install & Import

```bash
cap add as-raw-xcb-connection
```

```cp
import { asRawXcbConnection } from "as-raw-xcb-connection";
```

## Core Exported API

- `export class ValidConnection`
- `export class BorrowedConnection`
- `export fn asRawXcbConnection(conn: auto): &mut xcb_connection_t;`
- `export fn supportsAsRawXcbConnection(comptime T: type): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`as-raw-xcb-connection@1.0.1`) (https://github.com/psychon/as-raw-xcb-connection), License: MIT OR Apache-2.0
