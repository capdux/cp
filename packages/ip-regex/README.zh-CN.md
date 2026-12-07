[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ip-regex

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Regular expression for matching IP addresses

## 安装与导入

```bash
cap add ip-regex
```

```cp
import { bnd } from "ip-regex";
```

## 核心导出 API

- `export fn bnd(options: Options): &[]u8;`
- `export fn ipPattern(allocator: std.mem.Allocator, options: Options): ![]u8;`
- `export fn v4Pattern(allocator: std.mem.Allocator, options: Options): ![]u8;`
- `export fn v6Pattern(allocator: std.mem.Allocator, options: Options): ![]u8;`
