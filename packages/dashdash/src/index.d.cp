// Type definitions for CP

import { DashdashError, OptionTypeKind, OptionTypeInfo, OptValKind, OptVal, OptionSpec, EnvEntry, ValueSource, OrderItem, ParsedOptEntry, ParsedOpts, ParserConfig, ParseInputs, HelpConfig, BashCompletionArgs, getOptionTypeInfo, optionKeyFromName, parseBool, parseString, parseNumber, parseInteger, parsePositiveInteger, parseDate } from "./types.cp";
export fn textwrap(allocator: std.mem.Allocator, input: &[]u8, width: usize): ![][]u8;
export fn appendSpaces(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), count: usize): !void;
export fn sortStringsLex(_ctx: void, a: []u8, b: []u8): bool;
export fn sortNamesByLen(_ctx: void, a: &[]u8, b: &[]u8): bool;
export fn renderTemplate(allocator: std.mem.Allocator, tmpl: &[]u8, vars: &[]EnvEntry): ![]u8;
export class NameBinding {
    name: &[]u8,
    opt_idx: usize,
}

export class OptionParser {
    options: &[]OptionSpec,
    allow_unknown: bool,
    interspersed: bool,
    name_bindings: std.ArrayListUnmanaged(NameBinding),
    env_bindings: std.ArrayListUnmanaged(NameBinding),
    fn init(allocator: std.mem.Allocator, config: ParserConfig): !OptionParser;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn optionTakesArg(opt: OptionSpec): bool;
    fn findOptionByName(name: &[]u8): usize?;
    fn findEntryIndex(opts: &mut ParsedOpts, key: &[]u8): usize?;
    fn addOpt(allocator: std.mem.Allocator, opts: &mut ParsedOpts, spec: OptionSpec, raw_str: (&[]u8)?, bool_v: bool, src: ValueSource): !void;
    fn parse(allocator: std.mem.Allocator, inputs: ParseInputs): !ParsedOpts;
    fn help(allocator: std.mem.Allocator, cfg: HelpConfig): ![]u8;
    fn bashCompletion(allocator: std.mem.Allocator, args: BashCompletionArgs): ![]u8;
}

export fn createParser(allocator: std.mem.Allocator, config: ParserConfig): !OptionParser;
export fn parse(allocator: std.mem.Allocator, config: ParserConfig, inputs: ParseInputs): !ParsedOpts;
export fn synopsisFromOpt(allocator: std.mem.Allocator, o: OptionSpec): !([]u8)?;
export fn bashCompletionSpecFromOptions(allocator: std.mem.Allocator, options: &[]OptionSpec, args: BashCompletionArgs): ![]u8;
export fn bashCompletionFromOptions(allocator: std.mem.Allocator, options: &[]OptionSpec, args: BashCompletionArgs): ![]u8;
