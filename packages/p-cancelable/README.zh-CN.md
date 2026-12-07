[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# p-cancelable

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Create a promise that can be canceled — pure CP port of sindresorhus/p-cancelable

## 安装与导入

```bash
cap add p-cancelable
```

```cp
import { PCancelable } from "p-cancelable";
```

## 核心导出 API

- `export enum PromiseState`
- `export fn PCancelable(comptime T: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`p-cancelable@5.0.0`)，许可证：MIT
