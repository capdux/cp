# strtok3@10.8.0 (Agent Quickref)

> Streaming & random-access binary tokenizer (BufferTokenizer, FileTokenizer, BlobTokenizer, ReadStreamTokenizer, TokenizerView, TokenWriter) backed by token-types (npm strtok3 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "strtok3";` | Full types: `src/index.d.cp`

## Functions
- `export fn fromBuffer(data: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromBlob(data: &[]u8, mime_type: (&[]u8)?, options: TokenizerOptions): !Tokenizer;`
- `export fn fromFile(path: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromStream(allocator: std.mem.Allocator, data: &[]u8, options: TokenizerOptions): !Tokenizer;`
- `export fn fromChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8, options: TokenizerOptions): !Tokenizer;`
