// Type definitions for CP

import { RelateError, UrlObj } from "./types.cp";
import { Options, OptionsPatch, mergeOptions } from "./options.cp";
import { parseFromUrl, parseToUrl } from "./parse_parts.cp";
import { relateUrlObj } from "./relate.cp";
import { formatUrl } from "./format.cp";
export class RelateUrl {
    arena: std.heap.ArenaAllocator,
    options: Options,
    from: UrlObj?,
    fn init(alloc: std.mem.Allocator, from_url: (&[]u8)?, options_patch: OptionsPatch?): !RelateUrl;
    fn deinit(_: auto);
    fn relate(alloc: std.mem.Allocator, to_url: &[]u8, options_patch: OptionsPatch?): []u8 ! RelateError;
    fn relateFrom(alloc: std.mem.Allocator, from_url: (&[]u8)?, to_url: &[]u8, options_patch: OptionsPatch?): []u8 ! RelateError;
    fn relateOnce(alloc: std.mem.Allocator, from_url: &[]u8, to_url: &[]u8, options_patch: OptionsPatch?): []u8 ! RelateError;
}

export fn relate(alloc: std.mem.Allocator, from_url: &[]u8, to_url: &[]u8, options_patch: OptionsPatch?): []u8 ! RelateError;
