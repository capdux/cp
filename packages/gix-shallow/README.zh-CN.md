[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-shallow

> 版本：`0.16.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Handle Git shallow boundary files (read, write, Update) — 1:1 port of crates.io/gix-shallow

## 安装与导入

```bash
cap add gix-shallow
```

```cp
import { sortObjectIds } from "gix-shallow";
```

## 核心导出 API

- `export enum ShallowErrorKind`
- `export enum UpdateKind`
- `export fn sortObjectIds(list: &mut []ObjectId);`
- `export fn readFromBytes(buf: &[]u8): ReadResult;`
- `export fn read(shallow_file: string): ReadResult;`
- `export fn applyUpdates(shallow_commits: &[]ObjectId, updates: &[]Update): []ObjectId;`
- `export fn write(shallow_file: string, shallow_commits: &[]ObjectId, updates: &[]Update): ShallowErrorKind;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-shallow@0.16.0`)，许可证：MIT OR Apache-2.0
