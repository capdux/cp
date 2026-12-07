[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prr

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A better Object.defineProperty() descriptor configuration builder

## 安装与导入

```bash
cap add prr
```

```cp
import { parseFlags } from "prr";
```

## 核心导出 API

- `export fn parseFlags(spec: &[]u8): DescriptorOptions;`
- `export fn makeOptions(value: JsonValue, opts: DescriptorOptions): PropertyDescriptor;`
- `export fn makeOptionsStr(value: JsonValue, spec: &[]u8): PropertyDescriptor;`
- `export fn prr(store: &mut PropertyStore, key: &[]u8, value: JsonValue, spec: &[]u8): !&mut PropertyStore;`
- `export fn prrOpts(store: &mut PropertyStore, key: &[]u8, value: JsonValue, opts: DescriptorOptions): !&mut PropertyStore;`
- `export fn prrMany(store: &mut PropertyStore, obj: JsonValue, spec: &[]u8): !&mut PropertyStore;`
