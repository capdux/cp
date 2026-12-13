[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# qified

> Version: `0.13.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lightweight message and task queue abstraction with hooks and in-memory providers (npm/qified@0.13.3)

## Install & Import

```bash
cap add qified
```

```cp
import { nowMs } from "qified";
```

## Core Exported API

- `export class QMessage`
- `export class TopicHandler`
- `export class MemoryMessageProviderOptions`
- `export class MemoryMessageProvider`
- `export class EnqueueTask`
- `export class QTask`
- `export class TaskMetadata`
- `export class TaskContext`
- `export class TaskHandler`
- `export class QueuedTask`
- `export class QueueStats`
- `export class MemoryTaskProviderOptions`
- `export class MemoryTaskProvider`
- `export class HookEntry`
- `export class Qified`
- `export fn nowMs(): i64;`
