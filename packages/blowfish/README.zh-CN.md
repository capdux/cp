[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# blowfish

> 版本：`0.10.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Blowfish block cipher (big-endian, little-endian, and bcrypt salted key expansion)

## 安装与导入

```bash
cap add blowfish
```

```cp
import { nextU32Wrap } from "blowfish";
```

## 核心导出 API

- `export enum ByteOrder`
- `export fn nextU32Wrap(buf: &[]u8, offset: &mut usize): u32;`
- `export fn readU32Pair(block: [8]u8, order: ByteOrder): [2]u32;`
- `export fn writeU32Pair(words: [2]u32, order: ByteOrder): [8]u8;`
