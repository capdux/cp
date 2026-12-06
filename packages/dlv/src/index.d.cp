// Type definitions for CP

export enum ValueKind {
    Undef,
    Null,
    Bool,
    Int,
    Float,
    Str,
    Array,
    Object
}

export class Entry {
    key: string,
    value: Value,
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: string,
    array_val: &[]Value,
    object_val: &[]Entry,
    fn fromUndef(): Value;
    fn fromNull(): Value;
    fn fromBool(v: bool): Value;
    fn fromInt(v: i64): Value;
    fn fromFloat(v: f64): Value;
    fn fromStr(v: string): Value;
    fn fromArray(items: &[]Value): Value;
    fn fromObject(entries: &[]Entry): Value;
    fn isUndef(): bool;
    fn isNull(): bool;
}

export fn dlvStrEq(a: string, b: string): bool;
export fn parseIndex(seg: string): usize?;
export fn stepProperty(cur: Value, segment: string): Value;
export fn dlv(obj: Value?, key: string, def: Value?): Value?;
export fn dlvPath(obj: Value?, path: &[]string, def: Value?): Value?;
export fn dlvString(obj: Value?, key: string, def: string): string;
export fn dlvInt(obj: Value?, key: string, def: i64): i64;
export fn dlvFloat(obj: Value?, key: string, def: f64): f64;
export fn dlvBool(obj: Value?, key: string, def: bool): bool;
