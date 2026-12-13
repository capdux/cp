[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# vtparse

> Version: `0.7.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

DEC ANSI / ECMA-48 virtual terminal escape sequence parser state machine with UTF-8 support

## Install & Import

```bash
cap add vtparse
```

```cp
import { lookup } from "vtparse";
```

## Core Exported API

- `export class LookupResult`
- `export class DcsHookData`
- `export class EscDispatchData`
- `export class CsiDispatchData`
- `export class CollectingVTActor`
- `export class OscState`
- `export class Utf8Decoder`
- `export class VTParser`
- `export fn lookup(state: VTParseState, b: u8): LookupResult;`
- `export fn lookupEntry(state: VTParseState): VTParseAction;`
- `export fn lookupExit(state: VTParseState): VTParseAction;`
