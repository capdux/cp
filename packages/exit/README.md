[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# exit

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A replacement for process.exit that ensures stdio are fully drained before exiting (npm exit 1:1 port in pure CP)

## Install & Import

```bash
cap add exit
```

```cp
import { exitWithStreams } from "exit";
```

## Core Exported API

- `export class ExitStream`
- `export class ExitState`
- `export fn exitWithStreams(exit_code: u8, streams: &mut []ExitStream, state: &mut ExitState): bool;`
- `export fn exit(exit_code: u8): noreturn;`
