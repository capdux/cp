[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# naga

> 版本：`31.0.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Shader translation and validation infrastructure (WGSL, GLSL, SPIR-V, HLSL, MSL) — 1:1 port of crates.io/naga@31.0.1

## 安装与导入

```bash
cap add naga
```

```cp
import { version } from "naga";
```

## 核心导出 API

- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`naga@31.0.1`)（https://github.com/gfx-rs/wgpu），许可证：MIT OR Apache-2.0
