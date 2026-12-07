[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# d

> 版本：`1.0.2` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Property descriptor factory

## 安装与导入

```bash
cap add d
```

```cp
import { containsChar } from "d";
```

## 核心导出 API

- `export fn containsChar(s: &[]u8, ch: u8): bool;`
- `export fn parseDataFlags(flags: (&[]u8)?): DescriptorFlags;`
- `export fn parseAccessorFlags(flags: (&[]u8)?): DescriptorFlags;`
- `export fn d(flags: (&[]u8)?, value: JsonValue): DataDescriptor;`
- `export fn dDefault(value: JsonValue): DataDescriptor;`
- `export fn gs(flags: (&[]u8)?, getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;`
- `export fn gsDefault(getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;`
