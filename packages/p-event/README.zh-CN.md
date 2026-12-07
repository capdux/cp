[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# p-event

> 版本：`8.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Promisify an event by waiting for it to be emitted with filter, rejection events, multiArgs, timeout, abort signal, and iterator limit (npm p-event 1:1 port in pure CP)

## 安装与导入

```bash
cap add p-event
```

```cp
import { buildListenerHandlers } from "p-event";
```

## 核心导出 API

- `export enum PEventError`
- `export enum HandlerRole`
- `export enum EmitterFamily`
- `export fn buildListenerHandlers(main_events: &[]&[]u8, rejection_events: &[]&[]u8, resolution_events: &[]&[]u8): HandlerMap;`
- `export fn isValidTimeout(timeout_ms: i64?): bool;`
- `export fn shapePayload(payload: EventPayload, multi_args: bool): EventPayload;`
- `export fn dispatchMultiple(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);`
- `export fn dispatchIterator(ctx: &mut anyopaque, role: HandlerRole, payload: EventPayload);`
