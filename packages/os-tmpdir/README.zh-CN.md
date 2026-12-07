[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# os-tmpdir

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Node.js os.tmpdir() cross-platform temporary directory resolver (POSIX & Windows)

## 安装与导入

```bash
cap add os-tmpdir
```

```cp
import { getEnvNonEmpty } from "os-tmpdir";
```

## 核心导出 API

- `export fn getEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;`
- `export fn stripTrailingSlash(path: &[]u8, is_windows: bool): &[]u8;`
- `export fn osTmpdirWithEnv(allocator: std.mem.Allocator, env: TmpdirEnv): ![]u8;`
- `export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;`
