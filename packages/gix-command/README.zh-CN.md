[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-command

> 版本：`0.12.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project dealing with launching commands with git-specific capabilities (1:1 port of crates.io/gix-command)

## 安装与导入

```bash
cap add gix-command
```

```cp
import { prepare } from "gix-command";
```

## 核心导出 API

- `export fn prepare(cmd: &[]u8): Prepare;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-command@0.12.2`)，许可证：MIT OR Apache-2.0
