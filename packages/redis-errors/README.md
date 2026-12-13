[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# redis-errors

> Version: `1.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Redis error classes for RedisError, ParserError, ReplyError, AbortError, and InterruptError (npm redis-errors 1:1 port in pure CP)

## Install & Import

```bash
cap add redis-errors
```

```cp
import { example } from "redis-errors";
```

## Core Exported API

- `export enum RedisErrorKind`
- `export class RedisError`
- `export class ParserError`
- `export class ReplyError`
- `export class AbortError`
- `export class InterruptError`
