// Type definitions for CP

import { TokenizerOptions } from "./errors.cp";
import { StreamReader } from "./stream.cp";
import { BufferTokenizer, BlobTokenizer, FileTokenizer, ReadStreamTokenizer, Tokenizer } from "./tokenizers.cp";
export fn fromBuffer(data: &[]u8, options: TokenizerOptions): !Tokenizer;
export fn fromBlob(data: &[]u8, mime_type: (&[]u8)?, options: TokenizerOptions): !Tokenizer;
export fn fromFile(path: &[]u8, options: TokenizerOptions): !Tokenizer;
export fn fromStream(allocator: std.mem.Allocator, data: &[]u8, options: TokenizerOptions): !Tokenizer;
export fn fromChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8, options: TokenizerOptions): !Tokenizer;
