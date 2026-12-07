[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# uluru

> 版本：`3.1.0` | 许可证：`MPL-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Servo's fixed-capacity zero-allocation inline LRU cache

## 安装与导入

```bash
cap add uluru
```

```cp
import { LRUCache } from "uluru";
```

## 核心导出 API

- `export fn LRUCache(comptime T: type, comptime N: usize): type;`
