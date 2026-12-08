// Type definitions for CP

import { AstNode, ParseResult, ParserOptions, normalizeParserOptions } from "./types.cp";
import { parseSource } from "./parser.cp";
import { runStripFlowTypes, runStripFlowTypesForBabel, runTransformEnumSyntax, runTransformRecordSyntax } from "./transforms.cp";
import { runTransformComponentSyntax, runTransformMatchSyntax } from "./transformsAdvanced.cp";
export fn parse(alloc: std.mem.Allocator, code: &[]u8, opts: ParserOptions?): !ParseResult;
export class Transforms {
    fn transformEnumSyntax(alloc: std.mem.Allocator, program: &mut AstNode, options: ParserOptions): !&mut AstNode;
    fn transformMatchSyntax(alloc: std.mem.Allocator, program: &mut AstNode, options: ParserOptions): !&mut AstNode;
    fn transformComponentSyntax(alloc: std.mem.Allocator, program: &mut AstNode, options: ParserOptions): !&mut AstNode;
    fn transformRecordSyntax(alloc: std.mem.Allocator, program: &mut AstNode, options: ParserOptions): !&mut AstNode;
    fn stripFlowTypesForBabel(alloc: std.mem.Allocator, program: &mut AstNode, options: ParserOptions): !&mut AstNode;
    fn stripFlowTypes(alloc: std.mem.Allocator, program: &mut AstNode, options: ParserOptions): !&mut AstNode;
}

