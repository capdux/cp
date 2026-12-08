[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# assert-cmd

> 版本：`2.2.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Test CLI Applications — pure CP port of crates.io/assert_cmd

## 安装与导入

```bash
cap add assert-cmd
```

```cp
import { commandWithArgs } from "assert-cmd";
```

## 核心导出 API

- `export fn commandWithArgs(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Command;`
- `export fn runAndAssert(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Assert;`
