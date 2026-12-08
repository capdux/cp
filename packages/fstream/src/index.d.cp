// Type definitions for CP

import { EntryType, FstreamProps, statEntryType } from "./types.cp";
import { StreamCollector } from "./collect.cp";
import { ProxyReader, ProxyWriter } from "./proxy_stream.cp";
export fn getType(path: &[]u8, follow: bool): !EntryType;
export fn createReader(allocator: std.mem.Allocator, props: FstreamProps): ProxyReader;
export fn createWriter(allocator: std.mem.Allocator, props: FstreamProps): ProxyWriter;
export fn collect(allocator: std.mem.Allocator, path: &[]u8, entry_type: EntryType): StreamCollector;
