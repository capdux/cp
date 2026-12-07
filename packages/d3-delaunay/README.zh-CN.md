[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d3-delaunay

> 版本：`6.0.6` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compute the Voronoi diagram and Delaunay triangulation of 2D points (d3-delaunay 1:1 port in pure CP)

## 安装与导入

```bash
cap add d3-delaunay
```

```cp
import { isCollinear } from "d3-delaunay";
```

## 核心导出 API

- `export fn isCollinear(d: Delaunator): bool;`
- `export fn sortCollinearIndices(indices: []i32, points: &[]f64);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`d3-delaunay@6.0.6`)，许可证：ISC
