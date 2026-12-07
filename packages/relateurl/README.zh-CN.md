[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# relateurl

> 版本：`0.2.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minify URLs by converting them from absolute to relative (pure CP 1:1 port of npm relateurl).

## 安装与导入

```bash
cap add relateurl
```

```cp
import { relate } from "relateurl";
```

## 核心导出 API

- `export fn relate(alloc: std.mem.Allocator, from_url: &[]u8, to_url: &[]u8, options_patch: OptionsPatch?): []u8 ! RelateError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`relateurl@0.2.7`)，许可证：MIT
