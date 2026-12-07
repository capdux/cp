[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# typedarray-to-buffer

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert a typed array to a Buffer without a copy (npm typedarray-to-buffer 1:1 port in pure CP)

## 安装与导入

```bash
cap add typedarray-to-buffer
```

```cp
import { typedarrayToBuffer } from "typedarray-to-buffer";
```

## 核心导出 API

- `export fn typedarrayToBuffer(view: TypedArrayView): []u8;`
- `export fn sliceToBuffer(comptime T: type, arr: []T): []u8;`
- `export fn constSliceToBuffer(comptime T: type, arr: &[]T): &[]u8;`
