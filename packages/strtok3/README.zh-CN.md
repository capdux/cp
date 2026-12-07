[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# strtok3

> 版本：`10.8.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Streaming & random-access binary tokenizer (BufferTokenizer, FileTokenizer, BlobTokenizer, ReadStreamTokenizer, TokenizerView, TokenWriter) backed by token-types (npm strtok3 1:1 port in pure CP)

## 安装与导入

```bash
cap add strtok3
```

```cp
import { fromBuffer } from "strtok3";
```

## 核心导出 API

- `export fn fromBuffer(data: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromBlob(data: &[]u8, mime_type: (&[]u8)?, options: TokenizerOptions): !Tokenizer;`
- `export fn fromFile(path: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromStream(allocator: std.mem.Allocator, data: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8, options: TokenizerOptions): !Tokenizer;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`strtok3@10.8.0`)，许可证：MIT
