[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# clone-response

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Clone an HTTP response object/stream preserving status, headers, url, and body (migrated from npm/clone-response@2.0.0)

## 安装与导入

```bash
cap add clone-response
```

```cp
import { cloneResponse } from "clone-response";
```

## 核心导出 API

- `export fn cloneResponse(allocator: std.mem.Allocator, response: &Response): !Response;`
