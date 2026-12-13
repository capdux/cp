[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# khronos-api

> 版本：`3.1.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Khronos OpenGL/EGL/WGL/GLX/ANGLE/WebGL specification registry descriptors (CP port of crates.io/khronos_api)

## 安装与导入

```bash
cap add khronos-api
```

```cp
import { findSpec } from "khronos-api";
```

## 核心导出 API

- `export class SpecDescriptor`
- `export fn findSpec(id: &[]u8): SpecDescriptor?;`
- `export fn isWebGlSpec(id: &[]u8): bool;`
