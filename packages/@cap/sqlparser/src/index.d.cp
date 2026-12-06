// Type definitions for CP

import { cp_sqlparser_version, cp_sqlparser_parse, cp_sqlparser_format, cp_sqlparser_free } from "./_sqlparser.cp";
export error SqlParserError { ParseFailed, FormatFailed, OutOfMemory }

export fn version(): &[]u8;
export fn parseSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;
export fn formatSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;
export fn validateSql(sql: &[]u8, dialect: &[]u8): bool;
