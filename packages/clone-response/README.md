[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# clone-response

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Clone an HTTP response object/stream preserving status, headers, url, and body (migrated from npm/clone-response@2.0.0)

## Install & Import

```bash
cap add clone-response
```

```cp
import { cloneResponse } from "clone-response";
```

## Core Exported API

- `export fn cloneResponse(allocator: std.mem.Allocator, response: &Response): !Response;`
