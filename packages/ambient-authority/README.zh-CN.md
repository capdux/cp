[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ambient-authority

> 版本：`0.0.2` | 许可证：`Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Capability-oriented AmbientAuthority token and ambient_authority() constructor (1:1 port of crates.io/ambient-authority)

## 安装与导入

```bash
cap add ambient-authority
```

```cp
import { ambient_authority } from "ambient-authority";
```

## 核心导出 API

- `export fn ambient_authority(): AmbientAuthority;`
- `export fn ambientAuthority(): AmbientAuthority;`
- `export fn ambient_authority_known_at_compile_time(): AmbientAuthority;`
- `export fn ambientAuthorityKnownAtCompileTime(): AmbientAuthority;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`ambient-authority@0.0.2`)，许可证：Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT
