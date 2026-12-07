[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# annotate-snippets

> 版本：`0.12.18` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Format diagnostic reports, including highlighting snippets of text — 1:1 port of crates.io/annotate-snippets@0.12.18 in pure CP

## 安装与导入

```bash
cap add annotate-snippets
```

```cp
import { normalizeUntrustedStr } from "annotate-snippets";
```

## 核心导出 API

- `export fn normalizeUntrustedStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`annotate-snippets@0.12.18`)，许可证：MIT OR Apache-2.0
