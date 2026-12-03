[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `web-streams`

> WHATWG Streams Standard implementation in pure CP (ReadableStream, WritableStream, TransformStream, BYOB, QueuingStrategy, pipeTo, pipeThrough, tee)

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entry**: `src/index.cp` (`src/index.d.cp`)

## Installation

```bash
cap add web-streams
```

## Quick Start

```typescript
import { ReadableStream, WritableStream, TransformStream, QueuingStrategy, pipeTo, tee } from "web-streams";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
