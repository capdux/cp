[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# `parley`

> Pure-CP rich-text inline layout engine with lightweight `fontique` font collection/fallback, UAX #9 BiDi visual reordering, incremental `LineBreaker`, `InlineBox` vertical alignment, and `ContentWidths` (absorbed from Linebender `parley` 0.11.0).

- **Version**: `0.1.0`
- **License**: `MIT`
- **Entry**: `src/index.cp` (`src/index.d.cp`)

## Installation

```bash
cap add parley
```

## Quick Start

```typescript
import { FontContext, LayoutContext, Layout, TextStyle, Alignment, AlignmentOptions } from "parley";
```

See [src/index.d.cp](./src/index.d.cp) for full typed API declarations, [README.zh-CN.md](./README.zh-CN.md) for Chinese guide, or [README_AGENT.md](./README_AGENT.md) for compact AI-agent reference.
