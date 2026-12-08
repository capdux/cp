[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# adm-zip

> 版本：`0.6.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pure CP implementation of ZIP archive creation, manipulation, encryption, and extraction

## 安装与导入

```bash
cap add adm-zip
```

```cp
import { isZipBuffer } from "adm-zip";
```

## 核心导出 API

- `export fn isZipBuffer(buf: &[]u8): bool;`
- `export fn isZipFile(allocator: std.mem.Allocator, path: &[]u8): bool;`
