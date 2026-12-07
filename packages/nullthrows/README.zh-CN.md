[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nullthrows

> 版本：`1.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Assert that an optional value is non-null, returning the unwrapped value or an error

## 安装与导入

```bash
cap add nullthrows
```

```cp
import { nullthrows } from "nullthrows";
```

## 核心导出 API

- `export fn nullthrows(comptime T: type, value: T?): T ! NullThrowsError;`
- `export fn nullthrowsWithMessage(comptime T: type, value: T?, message: (&[]u8)?, out_err: &mut NullError): T ! NullThrowsError;`
- `export fn nullthrowsStr(value: (&[]u8)?): &[]u8 ! NullThrowsError;`
