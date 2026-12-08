[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# youch-core

> 版本：`0.3.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Headless error parser that parses stack traces and reads source file chunks around error frames

## 安装与导入

```bash
cap add youch-core
```

```cp
import { fsSourceLoader } from "youch-core";
```

## 核心导出 API

- `export enum FrameType`
- `export enum FileType`
- `export fn fsSourceLoader(allocator: std.mem.Allocator, frame: StackFrame): SourceContent?;`
- `export fn toUnixSlash(allocator: std.mem.Allocator, file_name: &[]u8): ![]u8;`
- `export fn fileUrlToPath(allocator: std.mem.Allocator, raw_url: &[]u8): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn getFrameType(file_name: &[]u8): FrameType;`
- `export fn getFrameSourceType(file_name: &[]u8): FileType;`
