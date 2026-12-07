[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# buffer-indexof-polyfill

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Buffer.indexOf and Buffer.lastIndexOf byte/subslice search polyfill in pure CP

## 安装与导入

```bash
cap add buffer-indexof-polyfill
```

```cp
import { normalizeForwardOffset } from "buffer-indexof-polyfill";
```

## 核心导出 API

- `export fn normalizeForwardOffset(len: usize, offset: isize): usize;`
- `export fn normalizeBackwardOffset(len: usize, needle_len: usize, offset: isize?): isize;`
- `export fn initBufferByte(value: u8): [1]u8;`
- `export fn initBuffer(value: &[]u8): &[]u8;`
- `export fn indexOf(haystack: &[]u8, value: &[]u8, offset: isize): isize;`
- `export fn indexOfByte(haystack: &[]u8, value: u8, offset: isize): isize;`
- `export fn lastIndexOf(haystack: &[]u8, value: &[]u8, offset: isize?): isize;`
- `export fn lastIndexOfByte(haystack: &[]u8, value: u8, offset: isize?): isize;`
- `export fn includes(haystack: &[]u8, value: &[]u8, offset: isize): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`buffer-indexof-polyfill@1.0.2`)，许可证：MIT
