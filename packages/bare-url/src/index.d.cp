// Type definitions for CP

import { BareURL } from "./url";
import { BareURLSearchParams } from "./searchParams";
import { UrlFormatParts, formatUrl } from "./fileUrl";
export fn parse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): BareURL?;
export fn canParse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): bool;
export fn format(allocator: std.mem.Allocator, parts: UrlFormatParts): ![]u8;
