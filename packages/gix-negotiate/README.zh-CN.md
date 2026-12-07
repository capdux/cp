[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-negotiate

> 版本：`0.39.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Git fetch pack negotiation algorithms: Consecutive, Skipping, Noop, Algorithm, Action, Negotiator (1:1 port of crates.io/gix-negotiate)

## 安装与导入

```bash
cap add gix-negotiate
```

```cp
import { getOrInsertCommit } from "gix-negotiate";
```

## 核心导出 API

- `export enum Algorithm`
- `export enum Action`
- `export fn getOrInsertCommit(graph: &mut Graph, alloc: std.mem.Allocator, id: ObjectId): !(&mut NegotiateCommit)?;`
- `export fn window_size(transport_is_stateless: bool, current_window: usize?): usize;`
- `export fn windowSize(transport_is_stateless: bool, current_window: usize?): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-negotiate@0.39.0`)，许可证：MIT OR Apache-2.0
