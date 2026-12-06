[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# string-argv

> 版本：`0.4.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parses a string into an argument array to mimic process.argv (bash-compatible quoting)

## 安装与导入

```bash
cap add string-argv
```

```cp
import { isWhitespaceByte } from "string-argv";
```

## 核心导出 API

- `export fn isWhitespaceByte(ch: u8): bool;`
- `export fn parseArgsStringToArgv(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;`
- `export fn stringArgv(alloc: std.mem.Allocator, value: &[]u8): !ArgvResult;`
- `export fn parseArgsStringToArgvWithEscapes(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`string-argv@0.4.0`)（https://github.com/mccormicka/string-argv），许可证：MIT
