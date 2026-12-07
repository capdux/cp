[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# http-deceiver

> 版本：`1.2.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

HTTP/1.1 request & response header/chunk packet emitter and parser deceiver

## 安装与导入

```bash
cap add http-deceiver
```

```cp
import { methodToCode } from "http-deceiver";
```

## 核心导出 API

- `export fn methodToCode(method: &[]u8): u8?;`
- `export fn codeToMethod(code: u8): (&[]u8)?;`
- `export fn isWordChar(c: u8): bool;`
- `export fn containsUpgradeToken(val: &[]u8): bool;`
- `export fn isUpgradeRequest(method: &[]u8, headers: &[]HeaderPair): bool;`
- `export fn toHeaderList(allocator: std.mem.Allocator, headers: &[]HeaderPair): !&[]&[]u8;`
