// Type definitions for CP

export enum ValueKind {
    Null,
    Undefined,
    Boolean,
    Number,
    String,
    Array,
    Object,
    Function,
    RegExp,
    Date,
    Map,
    Set,
    Symbol,
    Error,
    Buffer
}

export class ValueTag {
    kind: ValueKind,
    to_string_tag: (&[]u8)?,
    fn regexp(): ValueTag;
    fn of(kind: ValueKind): ValueTag;
    fn fromTag(tag: &[]u8): ValueTag;
    fn objectToString(): &[]u8;
}

export fn isRegexpTag(tag: &[]u8): bool;
export fn isRegexp(value: ValueTag): bool;
export fn isRegexpLiteral(input: &[]u8): bool;
