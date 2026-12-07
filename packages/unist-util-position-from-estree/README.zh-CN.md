[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unist-util-position-from-estree

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

unist utility to get a unist position from an estree node

## 安装与导入

```bash
cap add unist-util-position-from-estree
```

```cp
import { numberOrUndefined } from "unist-util-position-from-estree";
```

## 核心导出 API

- `export fn numberOrUndefined(value: i64?): usize?;`
- `export fn truthyOrFallback(primary: i64?, fallback: i64?): i64?;`
- `export fn pointOrUndefined(estree_point: PointLike?, estree_offset: i64?): UnistPoint?;`
- `export fn positionFromEstree(node: NodeLike?): UnistPosition?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`unist-util-position-from-estree@2.0.0`)，许可证：MIT
