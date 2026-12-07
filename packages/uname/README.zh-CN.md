[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uname

> 版本：`0.1.1` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

POSIX uname(2) system information wrapper (sysname, nodename, release, version, machine) — 1:1 port of crates.io/uname reusing cap:sys

## 安装与导入

```bash
cap add uname
```

```cp
import { uname } from "uname";
```

## 核心导出 API

- `export fn uname(allocator: std.mem.Allocator): !Info;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`uname@0.1.1`)，许可证：MIT/Apache-2.0
