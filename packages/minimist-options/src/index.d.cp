// Type definitions for CP

import { strEq } from "cap:ascii";
export enum DefaultKind {
    str,
    boolean,
    num,
    str_array,
    bool_array,
    num_array,
    empty_array
}

export class DefaultValue {
    kind: DefaultKind,
    str_val: string,
    bool_val: bool,
    num_val: f64,
    str_list: &[]string,
    bool_list: &[]bool,
    num_list: &[]f64,
    fn fromStr(v: string): DefaultValue;
    fn fromBool(v: bool): DefaultValue;
    fn fromNum(v: f64): DefaultValue;
    fn fromStrArray(v: &[]string): DefaultValue;
    fn fromBoolArray(v: &[]bool): DefaultValue;
    fn fromNumArray(v: &[]f64): DefaultValue;
    fn emptyArray(): DefaultValue;
}

export class OptionSpec {
    key: string,
    type_name: string?,
    default_val: DefaultValue?,
    aliases: &[]string,
}

export class BuildOptionsInput {
    options: &[]OptionSpec,
    stop_early: bool,
    double_dash: bool,
    has_unknown: bool,
}

export class ArrayOption {
    key: string,
    element_type: string?,
}

export class DefaultEntry {
    key: string,
    value: DefaultValue,
}

export class AliasEntry {
    alias: string,
    target: string,
}

export class MinimistOptions {
    strings: std.ArrayListUnmanaged(string),
    booleans: std.ArrayListUnmanaged(string),
    numbers: std.ArrayListUnmanaged(string),
    arrays: std.ArrayListUnmanaged(ArrayOption),
    defaults: std.ArrayListUnmanaged(DefaultEntry),
    aliases: std.ArrayListUnmanaged(AliasEntry),
    stop_early: bool,
    double_dash: bool,
    has_unknown: bool,
    fn empty(): MinimistOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isAvailableType(t: string): bool;
export fn isArrayType(t: string): bool;
export fn resolveDefaultType(v: DefaultValue): string;
export fn normalizeExpectedType(type_name: string, default_val: DefaultValue): string;
export fn buildOptions(alloc: std.mem.Allocator, input: BuildOptionsInput): !MinimistOptions;
