// Type definitions for CP

import { strEq } from "cap:ascii";
export class ParsedUri {
    scheme_and_authority: &[]u8,
    path: &[]u8,
    has_query_part: bool,
    query_without_question_mark: &[]u8,
    fragment_with_hash: &[]u8,
}

export fn rfc3986Parse(url: &[]u8): ParsedUri;
export fn isJscSafeUrl(url: &[]u8): bool;
export fn toNormalUrl(alloc: std.mem.Allocator, url_to_normalize: &[]u8): ![]u8;
export fn toJscSafeUrl(alloc: std.mem.Allocator, url_to_convert: &[]u8): ![]u8;
