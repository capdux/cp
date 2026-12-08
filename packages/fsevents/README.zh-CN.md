[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fsevents

> 版本：`2.3.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

macOS FSEvents flag decoder, event classifier, and watcher handle API in pure CP (1:1 port of npm/fsevents)

## 安装与导入

```bash
cap add fsevents
```

```cp
import { getFileType } from "fsevents";
```

## 核心导出 API

- `export fn getFileType(flags: u32): (&[]u8)?;`
- `export fn getEventType(flags: u32): &[]u8;`
- `export fn getFileChanges(flags: u32): FileChanges;`
- `export fn getInfo(path: &[]u8, flags: u32): EventInfo;`
- `export fn watch(path: &[]u8, since: u64): !WatchHandle;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`fsevents@2.3.3`)，许可证：MIT
