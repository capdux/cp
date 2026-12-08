[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cxxbridge-flags

> 版本：`1.0.205` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compiler configuration of the cxx crate (1:1 port of crates.io/cxxbridge-flags)

## 安装与导入

```bash
cap add cxxbridge-flags
```

```cp
import { selectStd } from "cxxbridge-flags";
```

## 核心导出 API

- `export fn selectStd(cpp14: bool, cpp17: bool, cpp20: bool): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`cxxbridge-flags@1.0.205`)，许可证：MIT OR Apache-2.0
