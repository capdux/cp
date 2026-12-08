[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# formdata-node

> 版本：`6.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Spec-compliant FormData, Blob, File, and fileFromPath implementation for CP

## 安装与导入

```bash
cap add formdata-node
```

```cp
import { appendEscapedHeaderValue } from "formdata-node";
```

## 核心导出 API

- `export enum FormDataValueKind`
- `export fn appendEscapedHeaderValue(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: string): !void;`
- `export fn contentTypeHeader(alloc: std.mem.Allocator, boundary: string): ![]u8;`
- `export fn parseBoundary(content_type: string): string?;`
- `export fn computeMultipartLength(fd: FormData, boundary: string): usize;`
- `export fn escapedHeaderLen(s: string): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`formdata-node@6.0.3`)，许可证：MIT
