[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# postgres

> Version: `4.2.0` | License: `Unlicense` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fastest full-featured PostgreSQL client (wire v3, SCRAM-SHA-256, SQL template builder, type codecs, pipelined connection pool, LISTEN/NOTIFY & logical replication) in pure CP

## Install & Import

```bash
cap add postgres
```

```cp
import { example } from "postgres";
```

## Core Exported API

- `export class TraceEvent`
- `export class TransactionScope`
- `export class SqlClient`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`postgres@4.2.0`) (https://github.com/porsager/postgres), License: Unlicense
