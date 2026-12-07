[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# load-json-file

> 版本：`7.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Read and parse a JSON file with UTF-8 BOM stripping

## 安装与导入

```bash
cap add load-json-file
```

```cp
import { parseJsonBuffer } from "load-json-file";
```

## 核心导出 API

- `export fn parseJsonBuffer(allocator: std.mem.Allocator, raw: &[]u8, options: LoadJsonOptions): !JsonValue;`
- `export fn loadJsonFileSync(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;`
- `export fn loadJsonFile(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;`
