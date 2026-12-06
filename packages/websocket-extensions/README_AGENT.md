# websocket-extensions@0.3.0 (Agent Quickref)

> Generic extension manager for WebSocket connections (npm websocket-extensions@0.3.0 1:1 port in pure CP) | License: Apache-2.0
> Import: `import { ... } from "websocket-extensions";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ParamScalarTag`

## Functions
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
