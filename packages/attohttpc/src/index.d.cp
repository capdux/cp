// Type definitions for CP

import { Method } from "./headers.cp";
import { RequestBuilder } from "./request.cp";
export fn get(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn post(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn put(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn delete(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn patch(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn head(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn options(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn connect(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
export fn trace(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;
