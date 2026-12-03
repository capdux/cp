[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `webdriver`

> Unified pure-CP W3C WebDriver BiDi (client connection + 7-domain protocol/codec/subscription) and W3C WebDriver Classic (60+ REST router, Capabilities negotiation, multi-source Tick Actions state machine) package.

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entrypoints**:
  - `webdriver` (`src/index.cp`) — unified BiDi + Classic exports
  - `webdriver/bidi` (`bidi.cp`) — W3C WebDriver BiDi client & 7-domain protocol
  - `webdriver/classic` (`classic.cp`) — W3C WebDriver Classic REST, Capabilities & Actions

## Installation

```bash
cap add webdriver
```

## Quick Start

```typescript
import { BidiProtocolRegistry, BidiConnection } from "webdriver/bidi";
import { matchClassicRouteStr, negotiateCapabilities } from "webdriver/classic";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
