[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# registry-url

> 版本：`7.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get the set npm registry URL for a package scope from .npmrc or environment variables (reuses cap:ini)

## 安装与导入

```bash
cap add registry-url
```

```cp
import { normalize } from "registry-url";
```

## 核心导出 API

- `export fn normalize(alloc: std.mem.Allocator, url: &[]u8): ![]u8;`
- `export fn registryUrl(alloc: std.mem.Allocator, scope: (&[]u8)?, npmrc_content: (&[]u8)?, npm_config_registry: (&[]u8)?, npm_config_registry_upper: (&[]u8)?): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`registry-url@7.2.0`)，许可证：MIT
