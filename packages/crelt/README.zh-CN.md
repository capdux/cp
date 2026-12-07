[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# crelt

> 版本：`1.0.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compact declarative DOM/HTML element node builder

## 安装与导入

```bash
cap add crelt
```

```cp
import { add } from "crelt";
```

## 核心导出 API

- `export fn add(alloc: std.mem.Allocator, elt: &mut Element, child: Child): !void;`
- `export fn crelt(alloc: std.mem.Allocator, tag: string, attrs: &[]Attr, children: &[]Child): !&mut Element;`
