[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# common-ancestor-path

> 版本：`2.0.0` | 许可证：`BlueOak-1.0.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Find the common ancestor of 2 or more paths on Windows or Unix (pure CP 1:1 port of npm common-ancestor-path).

## 安装与导入

```bash
cap add common-ancestor-path
```

```cp
import { commonAncestorPairWithStyle } from "common-ancestor-path";
```

## 核心导出 API

- `export fn commonAncestorPairWithStyle(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, style: PathStyle): !([]u8)?;`
- `export fn commonAncestorPathWithStyle(alloc: std.mem.Allocator, paths: &[]&[]u8, style: PathStyle): !([]u8)?;`
- `export fn commonAncestorPath(alloc: std.mem.Allocator, paths: &[]&[]u8): !([]u8)?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`common-ancestor-path@2.0.0`)，许可证：BlueOak-1.0.0
