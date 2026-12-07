[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unreachable

> 版本：`1.0.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

An unreachable code optimization hint and unchecked unwrap helpers for optionals and results (pure CP 1:1 port of crates.io/unreachable).

## 安装与导入

```bash
cap add unreachable
```

```cp
import { unreachableHint } from "unreachable";
```

## 核心导出 API

- `export fn unreachableHint(): noreturn;`
- `export fn unreachableUnchecked(): noreturn;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unreachable@1.0.0`)，许可证：MIT / Apache-2.0
