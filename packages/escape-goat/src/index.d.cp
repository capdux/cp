// Type definitions for CP

import { startsWith } from "cap:ascii";
export fn htmlEscape(allocator: std.mem.Allocator, input: string): ![]u8;
export fn htmlUnescape(allocator: std.mem.Allocator, input: string): ![]u8;
export fn renderTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string, escape: bool): ![]u8;
export fn htmlEscapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;
export fn htmlUnescapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;
