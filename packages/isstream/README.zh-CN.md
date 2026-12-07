[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# isstream

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Determine if an object is a Stream, Readable, Writable, or Duplex

## 安装与导入

```bash
cap add isstream
```

```cp
import { isStream } from "isstream";
```

## 核心导出 API

- `export fn isStream(obj: StreamObject): bool;`
- `export fn isReadable(obj: StreamObject): bool;`
- `export fn isWritable(obj: StreamObject): bool;`
- `export fn isDuplex(obj: StreamObject): bool;`
