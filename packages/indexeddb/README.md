[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `indexeddb`

> Pure-CP W3C IndexedDB 3.0 storage engine backed by cap:sqlite with versionchange upgrades, order-preserving key encoding, compound/multiEntry indexes, and 4-direction cursors.

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entry**: `src/index.cp` (`src/index.d.cp`)

## Installation

```bash
cap add indexeddb
```

## Quick Start

```typescript
import { IDBDatabase, IDBTransaction, IDBObjectStore, IDBIndex, IDBCursor, IDBKey, IDBKeyRange } from "indexeddb";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
