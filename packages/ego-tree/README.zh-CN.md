[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ego-tree

> 版本：`0.11.1` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Vec-backed ID-tree

## 安装与导入

```bash
cap add ego-tree
```

```cp
import { Node } from "ego-tree";
```

## 核心导出 API

- `export fn Node(comptime T: type): type;`
- `export fn NodeRef(comptime T: type): type;`
- `export fn NodeMut(comptime T: type): type;`
- `export fn Tree(comptime T: type): type;`
