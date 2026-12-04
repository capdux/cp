// Type definitions for CP

export trait Display {
    fn fmt_display(out: []u8): usize;
}

export trait Error {
    fn error_description(): string;
    fn error_code(): i32;
}

export trait Default {
    fn default_value(): Self;
}

export trait UnicodeWidthStr {
    fn display_width(): usize;
}

export enum HasArg {
    No,
    Yes,
    Maybe
}

export enum Occur {
    Optional,
    Req,
    Multi
}

export enum ParsingStyle {
    FloatingFrees,
    StopAtFirstFree
}

export enum NameKind {
    Short,
    Long
}

export enum OptvalKind {
    Val,
    Given
}

export enum FailKind {
    ArgumentMissing,
    UnrecognizedOption,
    OptionMissing,
    OptionDuplicated,
    UnexpectedArgument
}

export fn goptStrEq(a: string, b: string): bool;
export fn goptFindEq(s: string): usize?;
export fn goptIsWhitespace(c: u8): bool;
export fn strDisplayWidth(s: string): usize;
export fn goptBufPushByte(out: []u8, pos: &mut usize, b: u8);
export fn goptBufPushStr(out: []u8, pos: &mut usize, s: string);
export fn goptBufPushSpaces(out: []u8, pos: &mut usize, count: usize);
export fn goptParseI64(s: string): i64?;
export fn goptParseU64(s: string): u64?;
export fn goptParseBool(s: string): bool?;
export class Name {
    kind: NameKind,
    text: string,
    fn from_str(nm: string): Name;
    fn short(ch: string): Name;
    fn long(s: string): Name;
    fn is_short(): bool;
    fn is_long(): bool;
    fn as_str(): string;
    fn eq(other: Name): bool;
}

export class Optval {
    kind: OptvalKind,
    value: string,
    fn val(s: string): Optval;
    fn given(): Optval;
    fn is_val(): bool;
    fn is_given(): bool;
}

export class Opt {
    name: Name,
    hasarg: HasArg,
    occur: Occur,
    alias_count: usize,
    aliases: [2]Name,
    fn empty(): Opt;
    fn matches_name(nm: Name): bool;
}

export class OptGroup {
    short_name: string,
    long_name: string,
    hint: string,
    desc: string,
    hasarg: HasArg,
    occur: Occur,
    fn empty(): OptGroup;
    fn long_to_short(): Opt;
}

export class Fail {
    kind: FailKind,
    name: string,
    fn argument_missing(name: string): Fail;
    fn unrecognized_option(name: string): Fail;
    fn option_missing(name: string): Fail;
    fn option_duplicated(name: string): Fail;
    fn unexpected_argument(name: string): Fail;
    fn from_code(code: i32, name: string): Fail?;
}

export class OptDef {
    short_name: string,
    long_name: string,
    desc: string,
    hint: string,
    has_arg: HasArg,
    occur: Occur,
    fn empty(): OptDef;
    fn toOptGroup(): OptGroup;
}

export class OptVal {
    opt_idx: usize,
    arg_pos: usize,
    has_val: bool,
    val: string,
    fn empty(): OptVal;
    fn toOptval(): Optval;
}

export fn validate_names(short_name: string, long_name: string): bool;
export fn is_arg(arg: string): bool;
export fn find_opt(opts: &[]Opt, nm: Name): usize?;
export fn goptFindByName(defs: &[]OptDef, count: usize, name: string): usize?;
export fn goptFindShort(defs: &[]OptDef, count: usize, ch: string): usize?;
export fn goptFindLong(defs: &[]OptDef, count: usize, name: string): usize?;
export fn goptCountForIdx(vals: &[]OptVal, val_count: usize, idx: usize): usize;
export fn format_option(opt: OptGroup, out: []u8): usize;
export fn each_split_within(desc: string, lim: usize, out_lines: []string): usize;
export class Matches {
    ok: bool,
    err_kind: i32,
    err_opt: string,
    defs: [32]OptDef,
    def_count: usize,
    vals: [64]OptVal,
    val_count: usize,
    free: [64]string,
    free_count: usize,
    args_end: usize?,
    fn fail(): Fail?;
    fn opt_defined(name: string): bool;
    fn optPresent(name: string): bool;
    fn opt_present(name: string): bool;
    fn optCount(name: string): usize;
    fn opt_count(name: string): usize;
    fn opt_positions(name: string, out: []usize): usize;
    fn opts_present(names: &[]string): bool;
    fn opts_present_any(names: &[]string): bool;
    fn opts_str(names: &[]string): string?;
    fn opts_str_first(names: &[]string): string?;
    fn optStr(name: string): string?;
    fn opt_str(name: string): string?;
    fn optStrs(name: string, out: []string): usize;
    fn opt_strs(name: string, out: []string): usize;
    fn opt_strs_pos(name: string, out_pos: []usize, out_vals: []string): usize;
    fn opt_default(name: string, def: string): string?;
    fn opt_get_i64(name: string): i64?;
    fn opt_get_u64(name: string): u64?;
    fn opt_get_bool(name: string): bool?;
    fn opt_get_default_i64(name: string, def: i64): i64;
    fn opt_get_default_u64(name: string, def: u64): u64;
    fn opt_get_default_bool(name: string, def: bool): bool;
    fn freeCount(): usize;
    fn freeAt(idx: usize): string?;
    fn free_trailing_start(): usize?;
}

export class Options {
    defs: [32]OptDef,
    def_count: usize,
    style: ParsingStyle,
    is_long_only: bool,
    fn new(): Options;
    fn parsing_style(_: auto, style: ParsingStyle);
    fn long_only(_: auto, enabled: bool);
    fn opt_with_hint(_: auto, short: string, long: string, desc: string, hint: string, has_arg: HasArg, occur: Occur);
    fn opt(_: auto, short: string, long: string, desc: string, has_arg: HasArg, occur: Occur);
    fn optflag(_: auto, short: string, long: string, desc: string);
    fn optflagmulti(_: auto, short: string, long: string, desc: string);
    fn optflagopt(_: auto, short: string, long: string, desc: string, hint: string);
    fn optopt(_: auto, short: string, long: string, desc: string);
    fn optopt_with_hint(_: auto, short: string, long: string, desc: string, hint: string);
    fn optmulti(_: auto, short: string, long: string, desc: string);
    fn optmulti_with_hint(_: auto, short: string, long: string, desc: string, hint: string);
    fn reqopt(_: auto, short: string, long: string, desc: string);
    fn reqopt_with_hint(_: auto, short: string, long: string, desc: string, hint: string);
    fn opt_group(idx: usize): OptGroup?;
    fn parse(args: &[]string): Matches;
    fn short_usage(program_name: string, out: []u8): usize;
    fn usage_item(idx: usize, any_short: bool, out: []u8): usize;
    fn usage_with_format(brief: string, header: string, footer: string, out: []u8): usize;
    fn usage(brief: string, out: []u8): usize;
}

