// Type definitions for CP

export enum ValueKind {
    Function,
    Object,
    String,
    Number,
    Boolean,
    Array,
    Null,
    Undefined,
    Symbol,
    Custom
}

export class FnMeta {
    kind: ValueKind,
    displayName: (&[]u8)?,
    fnName: (&[]u8)?,
    constructorName: (&[]u8)?,
    source: (&[]u8)?,
    typeTag: (&[]u8)?,
    fn fromFunction(fn_name: (&[]u8)?, display_name: (&[]u8)?, source: (&[]u8)?): FnMeta;
    fn anonymous(source: (&[]u8)?): FnMeta;
    fn fromObject(constructor_name: (&[]u8)?, display_name: (&[]u8)?): FnMeta;
    fn fromValue(kind: ValueKind, type_tag: (&[]u8)?): FnMeta;
}

export fn defaultTypeName(kind: ValueKind): &[]u8;
export fn extractTypeTag(raw_tag: &[]u8): &[]u8;
export fn extractNameFromSource(source: &[]u8): &[]u8;
export fn name(fn_meta: FnMeta): &[]u8;
