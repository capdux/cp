[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# websocket-extensions

> Version: `0.3.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generic extension manager for WebSocket connections (npm websocket-extensions@0.3.0 1:1 port in pure CP)

## Install & Import

```bash
cap add websocket-extensions
```

```cp
import { pledgeAllTick } from "websocket-extensions";
```

## Core Exported API

- `export class RingBuffer`
- `export class PledgeEntry`
- `export class Pledge`
- `export class PledgeAll`
- `export enum ParamScalarTag`
- `export class ParamScalar`
- `export class ParamEntry`
- `export class ParamMap`
- `export class OfferEntry`
- `export class Offers`
- `export class Parser`
- `export class WebSocketFrame`
- `export class WebSocketMessage`
- `export class ExtensionOptions`
- `export class ExtensionSession`
- `export class ExtensionDef`
- `export class FunctorRecord`
- `export class Functor`
- `export class Cell`
- `export class SessionRecord`
- `export class StepCapture`
- `export class Pipeline`
- `export class Extensions`
- `export fn pledgeAllTick(ctx: (&mut anyopaque)?);`
- `export fn pledgeAllAttach(pa: &mut PledgeAll, list: []&mut Pledge): !void;`
- `export fn isTokenChar(ch: u8): bool;`
- `export fn isValidToken(s: &[]u8): bool;`
- `export fn isNumberString(s: &[]u8): bool;`
- `export fn skipLws(s: &[]u8, start: usize): usize;`
- `export fn readToken(s: &[]u8, start: usize): usize;`
- `export fn isQdText(ch: u8): bool;`
- `export fn captureStepCb(ctx: (&mut anyopaque)?, err_msg: (&[]u8)?, msg: (&mut WebSocketMessage)?);`
- `export fn validateOptionKeys(keys: &[]&[]u8, valid_keys: &[]&[]u8): !void;`
