[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# decode-uri-component

> 版本：`0.5.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A better decodeURIComponent

## 安装与导入

```bash
cap add decode-uri-component
```

```cp
import { hexDigit } from "decode-uri-component";
```

## 核心导出 API

- `export fn hexDigit(ch: u8): u8?;`
- `export fn parsePercentByte(input: &[]u8, position: usize): PercentByte?;`
- `export fn utf8SequenceLength(byte: u8): usize;`
- `export fn isContinuationByte(byte: u8): bool;`
- `export fn isValidUtf8Sequence(bytes: &[]u8): bool;`
- `export fn tryDecodeURIComponent(alloc: std.mem.Allocator, input: &[]u8): !([]u8)?;`
- `export fn decode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn customDecodeURIComponent(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodeUriComponent(alloc: std.mem.Allocator, encoded_uri: &[]u8): ![]u8;`
