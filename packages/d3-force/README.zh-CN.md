[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d3-force

> 版本：`3.0.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Force-directed graph layout using velocity Verlet integration. (npm d3-force 1:1 port in pure CP)

## 安装与导入

```bash
cap add d3-force
```

```cp
import { jiggle } from "d3-force";
```

## 核心导出 API

- `export fn jiggle(rng: &mut Lcg): f64;`
- `export fn forceCenter(x: f64, y: f64): Force;`
- `export fn forceCollide(radius: f64): Force;`
- `export fn forceLink(): Force;`
- `export fn forceManyBody(): Force;`
- `export fn forceRadial(radius: f64, x: f64, y: f64): Force;`
- `export fn forceX(x: f64): Force;`
- `export fn forceY(y: f64): Force;`
- `export fn forceSimulation(nodes: []SimNode): ForceSimulation;`
