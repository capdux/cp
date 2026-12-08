[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# wat

> 版本：`1.264.0` | 许可证：`Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

WebAssembly Text Format (WAT) detector, lexer, parser, and binary encoder in pure CP (1:1 port of crates.io/wat)

## 安装与导入

```bash
cap add wat
```

```cp
import { writeUleb128 } from "wat";
```

## 核心导出 API

- `export fn writeUleb128(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: u32): !void;`
- `export fn appendSection(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), sec_id: u8, payload: &[]u8): !void;`
- `export fn parseStr(allocator: std.mem.Allocator, wat: &[]u8): ![]u8;`
- `export fn parseBytes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parseFile(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`wat@1.264.0`)，许可证：Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT
