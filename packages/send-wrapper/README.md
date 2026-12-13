[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# send-wrapper

> Version: `0.6.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Thread-ID checked SendWrapper(T) for moving non-Send types across threads safely — 1:1 port of crates.io/send_wrapper

## Install & Import

```bash
cap add send-wrapper
```

```cp
import { currentThreadId } from "send-wrapper";
```

## Core Exported API

- `export error SendWrapperError { WrongThreadDeref, WrongThreadPoll, WrongThreadDrop, AlreadyTaken }`
- `export class SendWrapper`
- `export fn currentThreadId(): ThreadId;`
- `export fn invalidDeref(): noreturn;`
- `export fn invalidPoll(): noreturn;`
- `export fn invalidDrop(): noreturn;`
- `export fn invalidTaken(): noreturn;`
- `export fn needsDrop(comptime T: type): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`send_wrapper@0.6.0`) (https://github.com/thk1/send_wrapper), License: MIT/Apache-2.0
