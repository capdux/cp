[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-generator-fn

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check if something is a generator function

## 安装与导入

```bash
cap add is-generator-fn
```

```cp
import { isGeneratorSource } from "is-generator-fn";
```

## 核心导出 API

- `export fn isGeneratorSource(source: string): bool;`
- `export fn isGeneratorFunction(val: FnValue): bool;`
