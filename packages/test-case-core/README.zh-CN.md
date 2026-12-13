[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# test-case-core

> 版本：`3.4.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Core parser, complex expectation DSL, test-matrix Cartesian product, and Rust test renderer for test-case (CP port of crates.io/test-case-core)

## 安装与导入

```bash
cap add test-case-core
```

```cp
import { renderSingleTestCase } from "test-case-core";
```

## 核心导出 API

- `export fn renderSingleTestCase(allocator: std.mem.Allocator, raw_attr_args: &[]u8, fn_info: TestFnInfo, test_number: usize): ![]u8;`
- `export fn renderTestMatrix(allocator: std.mem.Allocator, raw_matrix_args: &[]u8, fn_info: TestFnInfo): ![]u8;`
