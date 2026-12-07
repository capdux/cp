[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# p-defer

> 版本：`4.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Create a deferred state container in pure CP (1:1 port of sindresorhus/p-defer)

## 安装与导入

```bash
cap add p-defer
```

```cp
import { Deferred } from "p-defer";
```

## 核心导出 API

- `export fn Deferred(comptime T: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`p-defer@4.0.1`)，许可证：MIT
