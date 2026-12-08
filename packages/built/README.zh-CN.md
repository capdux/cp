[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# built

> 版本：`0.9.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Provides a crate with information from the time it was built (CI, env, git, dependencies, RFC 2822 build time) — pure CP port of crates.io/built

## 安装与导入

```bash
cap add built
```

```cp
import { writeBuiltToBuffer } from "built";
```

## 核心导出 API

- `export fn writeBuiltToBuffer(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions): ![]u8;`
- `export fn writeBuiltFileWithOpts(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions, dst_path: &[]u8): !void;`
