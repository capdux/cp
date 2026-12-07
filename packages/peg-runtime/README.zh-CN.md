[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# peg-runtime

> 版本：`0.8.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Support types for rust-peg parsers

## 安装与导入

```bash
cap add peg-runtime
```

```cp
import { Matched } from "peg-runtime";
```

## 核心导出 API

- `export fn Matched(comptime T: type): type;`
- `export fn RuleResult(comptime T: type): type;`
- `export fn ParseError(comptime L: type): type;`
- `export fn SliceInput(comptime T: type): type;`
- `export fn callCustomClosure(comptime I: type, comptime T: type, f: (I, usize) => RuleResult(T), input: I, pos: usize): RuleResult(T);`
