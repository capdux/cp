[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# invariant

> 版本：`2.2.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A way to provide descriptive errors in development but generic errors in production with sprintf-style %s formatting (npm invariant 1:1 port in pure CP)

## 安装与导入

```bash
cap add invariant
```

```cp
import { setProduction } from "invariant";
```

## 核心导出 API

- `export fn setProduction(prod: bool);`
- `export fn isProduction(): bool;`
- `export fn formatMessage(allocator: std.mem.Allocator, format: string, args: &[]string): ![]u8;`
- `export fn formatMessageBuf(buf: []u8, format: string, args: &[]string): usize;`
- `export fn checkWithEnv(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string, is_prod: bool): !Violation?;`
- `export fn check(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string): !Violation?;`
- `export fn invariant(condition: bool, format: string?, args: &[]string): !void;`
- `export fn check6(allocator: std.mem.Allocator, condition: bool, format: string?, a: string?, b: string?, c: string?, d: string?, e: string?, f: string?): !Violation?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`invariant@2.2.4`)，许可证：MIT
