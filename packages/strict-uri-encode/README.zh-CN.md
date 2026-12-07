[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# strict-uri-encode

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A stricter URI encode adhering to RFC 3986 (pure CP 1:1 port of npm strict-uri-encode).

## 安装与导入

```bash
cap add strict-uri-encode
```

```cp
import { strictUriEncodeToBuf } from "strict-uri-encode";
```

## 核心导出 API

- `export fn strictUriEncodeToBuf(str: &[]u8, out: []u8): usize;`
- `export fn strictUriEncode(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`strict-uri-encode@2.0.0`)，许可证：MIT
