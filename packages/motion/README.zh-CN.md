[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# motion

> 版本：`15.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A simple and powerful animation library for DOM, React, Three.js, and WebGPU (1:1 port of npm/motion)

## 安装与导入

```bash
cap add motion
```

```cp
import { mix } from "motion";
```

## 核心导出 API

- `export enum MotionEntry`
- `export fn mix(start_val: f64, end_val: f64, progress: f64): f64;`
- `export fn progressOf(start_val: f64, end_val: f64, value: f64): f64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`motion@15.0.2`)，许可证：MIT
