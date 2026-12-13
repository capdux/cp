// Type definitions for CP

import { cp_xml5ever_version, cp_xml5ever_tokenize, cp_xml5ever_extract_text, cp_xml5ever_free } from "./_xml5ever.cp";
export error Xml5everError { ParseFailed, OutOfMemory }

export fn version(): &[]u8;
export fn tokenize(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;
export fn extractText(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;
