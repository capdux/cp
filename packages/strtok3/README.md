[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# strtok3

> Version: `10.8.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming & random-access binary tokenizer (BufferTokenizer, FileTokenizer, BlobTokenizer, ReadStreamTokenizer, TokenizerView, TokenWriter) backed by token-types (npm strtok3 1:1 port in pure CP)

## Install & Import

```bash
cap add strtok3
```

```cp
import { fromBuffer } from "strtok3";
```

## Core Exported API

- `export fn fromBuffer(data: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromBlob(data: &[]u8, mime_type: (&[]u8)?, options: TokenizerOptions): !Tokenizer;`
- `export fn fromFile(path: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromStream(allocator: std.mem.Allocator, data: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8, options: TokenizerOptions): !Tokenizer;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`strtok3@10.8.0`) (https://github.com/Borewit/strtok3), License: MIT
