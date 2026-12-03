[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `opfs`

> Pure-CP WHATWG Origin Private File System (OPFS) with origin sandboxing, path traversal defense, atomic writable streams, exclusive sync access handles, and quota tracking.

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entry**: `src/index.cp` (`src/index.d.cp`)

## Installation

```bash
cap add opfs
```

## Quick Start

```typescript
import { OpfsStorage, FileSystemDirectoryHandle, FileSystemFileHandle, FileSystemSyncAccessHandle } from "opfs";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
