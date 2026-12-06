[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# websocket-extensions

> 版本：`0.3.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generic extension manager for WebSocket connections (npm websocket-extensions@0.3.0 1:1 port in pure CP)

## 安装与导入

```bash
cap add websocket-extensions
```

```cp
import { pledgeAllTick } from "websocket-extensions";
```

## 核心导出 API

- `export enum ParamScalarTag`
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
