[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unist-util-remove-position

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

unist utility to remove positional info from a syntax tree

## 安装与导入

```bash
cap add unist-util-remove-position
```

```cp
import { removeNodePosition } from "unist-util-remove-position";
```

## 核心导出 API

- `export fn removeNodePosition(node: &mut UnistNode, options: Options?);`
- `export fn removePositionAt(tree: &mut UnistTree, root_idx: u32, options: Options?): !void;`
- `export fn removePosition(tree: &mut UnistTree, options: Options?): !void;`
