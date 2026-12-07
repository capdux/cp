[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# path-is-inside

> 版本：`1.0.2` | 许可证：`WTFPL OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tests whether one path is inside another path

## 安装与导入

```bash
cap add path-is-inside
```

```cp
import { pathIsInside } from "path-is-inside";
```

## 核心导出 API

- `export fn pathIsInside(the_path: &[]u8, potential_parent: &[]u8): bool;`
- `export fn pathIsInsideWithPlatform(the_path: &[]u8, potential_parent: &[]u8, sep: u8, case_insensitive: bool): bool;`
- `export fn stripTrailingSep(the_path: &[]u8, sep: u8): &[]u8;`
