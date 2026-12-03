[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `webdriver-classic`

> W3C WebDriver Classic protocol engine (REST router, Capabilities negotiation, Actions multi-source tick state machine, Session registry & Error codec) for CP.

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entry**: `src/index.cp` (`src/index.d.cp`)

## Installation

```bash
cap add webdriver-classic
```

## Quick Start

```typescript
import { matchClassicRouteStr, negotiateCapabilities, ClassicActionsState, ClassicError } from "webdriver-classic";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
