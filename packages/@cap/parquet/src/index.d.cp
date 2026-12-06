// Type definitions for CP

import { cp_parquet_version, cp_parquet_inspect, cp_parquet_read_json, cp_parquet_write_sample, cp_parquet_free } from "./_parquet.cp";
export error ParquetError { InspectFailed, ReadFailed, WriteFailed, OutOfMemory }

export fn version(): &[]u8;
export fn inspectFile(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn readRowsJson(alloc: std.mem.Allocator, path: &[]u8, max_rows: usize): ![]u8;
export fn writeSampleFile(path: &[]u8): !void;
