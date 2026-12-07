[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# eventemitter2

> 版本：`6.4.9` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Wildcard and delimiter-namespaced EventEmitter with TTL listeners, waitFor, emitAsync, and TargetObserver in pure CP (1:1 port of hij1nx/EventEmitter2)

## 安装与导入

```bash
cap add eventemitter2
```

```cp
import { createEmitter } from "eventemitter2";
```

## 核心导出 API

- `export fn createEmitter(alloc: std.mem.Allocator): !EventEmitter2;`
- `export fn onceEvent(emitter: &mut EventEmitter2, event: &[]u8, opts: WaitForOptions, now_ms: u64): !u64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`eventemitter2@6.4.9`)，许可证：MIT
