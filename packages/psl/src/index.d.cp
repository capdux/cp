// Type definitions for CP

import { toAsciiDomain, isAsciiOnly } from "punycode";
import { eqIgnoreCase } from "cap:ascii";
export enum PslErrorCode {
    DOMAIN_TOO_SHORT,
    DOMAIN_TOO_LONG,
    LABEL_STARTS_WITH_DASH,
    LABEL_ENDS_WITH_DASH,
    LABEL_TOO_LONG,
    LABEL_TOO_SHORT,
    LABEL_INVALID_CHARS
}

export fn errorMessage(code: PslErrorCode): &[]u8;
export class PslRule {
    rule: &[]u8,
    suffix: &[]u8,
    wildcard: bool,
    exception: bool,
    fn fromRaw(raw: &[]u8): PslRule;
}

export fn toAsciiLower(input: &[]u8, buf: []u8): &[]u8;
export fn validate(input: &[]u8): PslErrorCode?;
export fn findRule(domain: &[]u8, extra_rules: &[]&[]u8): PslRule?;
export class ParsedDomain {
    allocator: std.mem.Allocator,
    input: &[]u8,
    tld: (&[]u8)?,
    sld: (&[]u8)?,
    domain: (&[]u8)?,
    subdomain: (&[]u8)?,
    listed: bool,
    err_code: PslErrorCode?,
    err_msg: (&[]u8)?,
    fn deinit(_: auto);
}

export fn joinParts(alloc: std.mem.Allocator, parts: &[]&[]u8): !&[]u8;
export fn parseWithRules(allocator: std.mem.Allocator, input: &[]u8, extra_rules: &[]&[]u8): !ParsedDomain;
export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedDomain;
export fn get(allocator: std.mem.Allocator, input: &[]u8): !(&[]u8)?;
export fn isValid(allocator: std.mem.Allocator, input: &[]u8): !bool;
