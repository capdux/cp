// Type definitions for CP

import { AstNodeError, DeriveInput } from "./types.cp";
export class AstNodeArgs {
    ty: &[]u8,
    no_partial_eq: bool,
    fn parse(raw: &[]u8): !AstNodeArgs;
}

export class EnumAstNodeOptions {
    no_clone: bool,
    no_unknown: bool,
    fn parse(raw: &[]u8): !EnumAstNodeOptions;
}

export fn expandAstNodeStructImpl(allocator: std.mem.Allocator, args: AstNodeArgs, input: DeriveInput): ![]u8;
export fn expandAstSerde(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;
export fn expandAstNode(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;
