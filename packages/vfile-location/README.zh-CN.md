[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# vfile-location

> 版本：`5.0.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert between byte offsets and 1-based line/column positions in a document (npm vfile-location 1:1 port in pure CP)

## 安装与导入

```bash
cap add vfile-location
```

```cp
import { location } from "vfile-location";
```

## 核心导出 API

- `export fn location(allocator: std.mem.Allocator, doc: &[]u8): Location;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`vfile-location@5.0.4`)，许可证：MIT
