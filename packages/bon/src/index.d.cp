// Type definitions for CP

export enum MemberState {
    Unset,
    Set
}

export class SetMarker {
    name: string,
    fn of(name: string): SetMarker;
    fn isSet(): bool;
    fn isUnset(): bool;
}

export class UnsetMarker {
    name: string,
    fn of(name: string): UnsetMarker;
    fn isSet(): bool;
    fn isUnset(): bool;
}

export trait IsSet {
    fn isSet(): bool;
}

export trait IsUnset {
    fn isUnset(): bool;
}

export class BuilderMember {
    name: string,
    required: bool,
    overwritable: bool,
    state: MemberState,
    set_count: usize,
    default_value: string,
    value: string,
    fn requiredMember(name: string): BuilderMember;
    fn optionalMember(name: string, default_value: string): BuilderMember;
    fn isSet(): bool;
    fn isUnset(): bool;
    fn resolvedValue(): string;
}

export class BuilderState {
    builder_name: string,
    members: []BuilderMember,
    fn new(builder_name: string): BuilderState;
    fn deinit(_: auto);
    fn addRequired(_: auto, name: string);
    fn addOptional(_: auto, name: string, default_value: string);
    fn setOverwritable(_: auto, name: string, allow: bool): bool;
    fn findIndex(name: string): usize?;
    fn isMemberSet(name: string): bool;
    fn isMemberUnset(name: string): bool;
    fn setMember(_: auto, name: string, value: string): i32;
    fn getValue(name: string): string?;
    fn missingRequiredCount(): usize;
    fn isComplete(): bool;
}

export enum BuilderErrorKind {
    MemberNotSet,
    MemberAlreadySet,
    UnknownMember,
    InvalidVisibility,
    InvalidIdentifier
}

export class BuilderDiagnostic {
    kind: BuilderErrorKind,
    builder_name: string,
    member_name: string,
    message: string,
    fn memberNotSet(builder_name: string, member_name: string): BuilderDiagnostic;
    fn memberAlreadySet(builder_name: string, member_name: string): BuilderDiagnostic;
    fn unknownMember(builder_name: string, member_name: string): BuilderDiagnostic;
    fn isStateError(): bool;
}

export fn diagnosticMessageForKind(kind: BuilderErrorKind): string;
export class MapEntry {
    key: string,
    value: string,
}

export class MapBuilder {
    entries: []MapEntry,
    fn new(): MapBuilder;
    fn deinit(_: auto);
    fn insert(_: auto, key: string, value: string): bool;
    fn get(key: string): string?;
    fn containsKey(key: string): bool;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class SetBuilder {
    items: []string,
    fn new(): SetBuilder;
    fn deinit(_: auto);
    fn insert(_: auto, item: string): bool;
    fn contains(item: string): bool;
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn bonVec(items: &[]string): []string;
export fn bonSet(items: &[]string): SetBuilder;
export class CfgPair {
    key: string,
    value: string,
}

export class CfgContext {
    flags: []string,
    pairs: []CfgPair,
    fn new(): CfgContext;
    fn deinit(_: auto);
    fn enableFlag(_: auto, flag: string);
    fn setPair(_: auto, key: string, value: string);
    fn enableFeature(_: auto, feature: string);
    fn hasFlag(flag: string): bool;
    fn hasPair(key: string, value: string): bool;
    fn hasFeature(feature: string): bool;
}

export fn cfgEvalAll(predicates: &[]bool): bool;
export fn cfgEvalAny(predicates: &[]bool): bool;
export fn cfgEvalNot(predicate: bool): bool;
export class VisibilityString {
    raw: string,
    fn privateVis(): VisibilityString;
    fn publicVis(): VisibilityString;
    fn crateVis(): VisibilityString;
    fn isValid(): bool;
}

export class GeneratedItemConfig {
    name: string,
    vis: VisibilityString,
    doc: string,
    fn defaults(name: string): GeneratedItemConfig;
}

export class OnRuleConfig {
    into_enabled: bool,
    required_enabled: bool,
    overwritable_enabled: bool,
    fn defaults(): OnRuleConfig;
}

export class DeriveFlags {
    debug: bool,
    clone: bool,
    into: bool,
    into_future: bool,
    fn none(): DeriveFlags;
}

export class BuilderAttrConfig {
    builder_type: GeneratedItemConfig,
    finish_fn: GeneratedItemConfig,
    start_fn: GeneratedItemConfig,
    state_mod: GeneratedItemConfig,
    on_rules: OnRuleConfig,
    derives: DeriveFlags,
    crate_path: string,
    fn forStruct(struct_name: string): BuilderAttrConfig;
}

