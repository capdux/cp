[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# limiter

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A generic rate limiter for the web and node.js. Useful for API clients, web crawling, or other tasks that need to be throttled

## Install & Import

```bash
cap add limiter
```

```cp
import { getMilliseconds } from "limiter";
```

## Core Exported API

- `export class RequestQueue`
- `export class TokenBucketOpts`
- `export class TokenBucket`
- `export class RateLimiterOpts`
- `export class RateLimiter`
- `export fn getMilliseconds(): f64;`
- `export fn clampWaitMs(ms: f64): u64;`
- `export fn wait(ms: f64);`
- `export fn validateTokens(value: f64, name: &[]u8): void ! LimiterError;`
