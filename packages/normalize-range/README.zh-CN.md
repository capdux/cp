[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# normalize-range

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Wrap, limit, test, validate, and format numbers against bounded numeric ranges

## 安装与导入

```bash
cap add normalize-range
```

```cp
import { wrapRange } from "normalize-range";
```

## 核心导出 API

- `export fn wrapRange(min: f64, max: f64, value: f64): f64;`
- `export fn limitRange(min: f64, max: f64, value: f64): f64;`
- `export fn testRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): bool;`
- `export fn validateRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;`
- `export fn formatRange(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;`
- `export fn wrap(min: f64, max: f64, value: f64): f64;`
- `export fn limit(min: f64, max: f64, value: f64): f64;`
- `export fn validate(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;`
- `export fn name(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;`
- `export fn curry(min: f64, max: f64, minExcl: bool, maxExcl: bool): Range;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`normalize-range@0.1.2`)，许可证：MIT
