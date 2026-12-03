[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `http-cache`

> RFC 9111 HTTP caching engine for CP with disk sharded persistence, in-memory store, Vary negotiation, Range/206 synthesis, Cache-Control directives, 304 revalidation, and LRU eviction.

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entry**: `src/index.cp` (`src/index.d.cp`)

## Installation

```bash
cap add http-cache
```

## Quick Start

```typescript
import { HttpCacheStore, CacheControl, HttpCacheEntryInfo } from "http-cache";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
