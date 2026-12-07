[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# os-info

> 版本：`3.15.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect operating system type, version, edition, codename, bitness, and architecture in pure CP — 1:1 port of crates.io/os_info

## 安装与导入

```bash
cap add os-info
```

```cp
import { get } from "os-info";
```

## 核心导出 API

- `export fn get(alloc: std.mem.Allocator): !Info;`
