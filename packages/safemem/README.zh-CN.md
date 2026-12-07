[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# safemem

> 版本：`0.3.3` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe wrappers for memory-accessing functions, like std::ptr::copy().

## 安装与导入

```bash
cap add safemem
```

```cp
import { idxCheck } from "safemem";
```

## 核心导出 API

- `export fn idxCheck(slice_len: usize, idx: usize);`
- `export fn lenCheck(slice_len: usize, start: usize, count: usize);`
- `export fn copyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize);`
- `export fn tryCopyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize): !void;`
- `export fn writeBytes(slice: []u8, byte: u8);`
- `export fn prepend(alloc: std.mem.Allocator, elems: &[]T, vec: &mut std.ArrayList(T)): !void;`
