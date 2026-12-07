[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# mkdirp-classic

> 版本：`0.5.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Mirror of mkdirp 0.5.x — recursively mkdir, like mkdir -p

## 安装与导入

```bash
cap add mkdirp-classic
```

```cp
import { mapErrno } from "mkdirp-classic";
```

## 核心导出 API

- `export fn mapErrno(err_code: i32): MkdirpError;`
- `export fn resolvePath(alloc: std.mem.Allocator, p: &[]u8): []u8 ! MkdirpError;`
- `export fn syncInternal(alloc: std.mem.Allocator, p: &[]u8, mode: u32, made_in: MadePath): MadePath ! MkdirpError;`
- `export fn sync(alloc: std.mem.Allocator, p: &[]u8, opts: Options): MadePath ! MkdirpError;`
- `export fn mkdirP(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);`
- `export fn mkdirp(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);`
