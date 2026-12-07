[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# urlpattern

> 版本：`0.6.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

WHATWG URLPattern parser, compiler, test & exec matching across protocol/username/password/hostname/port/pathname/search/hash — pure CP port of crates.io/urlpattern (denoland/rust-urlpattern)

## 安装与导入

```bash
cap add urlpattern
```

```cp
import { buildComponentResult } from "urlpattern";
```

## 核心导出 API

- `export fn buildComponentResult(allocator: std.mem.Allocator, comp: Component, input: &[]u8): !UrlPatternComponentResult?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`urlpattern@0.6.0`)，许可证：MIT
