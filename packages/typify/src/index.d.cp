// Type definitions for CP

export enum UnknownPolicy {
    Generate,
    Allow,
    Deny
}

export enum TypeSpaceImpl {
    Default,
    PartialEq,
    Eq,
    PartialOrd,
    Ord,
    Hash,
    Clone,
    Debug,
    Serialize,
    Deserialize
}

export enum TypifyErrorKind {
    InvalidValue,
    InvalidSchema,
    UnsupportedSchema,
    DuplicateTypeName,
    InvalidIdentifier,
    InvalidCrateVersion
}

export class TypifyError {
    kind: TypifyErrorKind,
    message: &[]u8,
    fn init(kind: TypifyErrorKind, message: &[]u8): TypifyError;
}

export class CrateVers {
    major: u32,
    minor: u32,
    patch: u32,
    is_any: bool,
    fn any(): CrateVers;
    fn version(major: u32, minor: u32, patch: u32): CrateVers;
    fn matches(major: u32, minor: u32, patch: u32): bool;
}

export class TypeId {
    id: u64,
    fn init(id: u64): TypeId;
    fn equals(other: TypeId): bool;
}

export class TypeSpacePatch {
    rename: (&[]u8)?,
    derives: [8](&[]u8)?,
    derive_count: usize,
    fn init(): TypeSpacePatch;
    fn withRename(_: auto, name: &[]u8): &mut TypeSpacePatch;
    fn withDerive(_: auto, derive_name: &[]u8): &mut TypeSpacePatch;
}

export class TypeSpaceSettings {
    unknown_crates: UnknownPolicy,
    struct_builder: bool,
    extra_derives: [8](&[]u8)?,
    extra_derive_count: usize,
    patch_names: [8](&[]u8)?,
    patches: [8]TypeSpacePatch,
    patch_count: usize,
    fn init(): TypeSpaceSettings;
    fn withStructBuilder(_: auto, enabled: bool): &mut TypeSpaceSettings;
    fn withUnknownCrates(_: auto, policy: UnknownPolicy): &mut TypeSpaceSettings;
    fn withDerive(_: auto, derive_name: &[]u8): &mut TypeSpaceSettings;
    fn withPatch(_: auto, type_name: &[]u8, patch: TypeSpacePatch): &mut TypeSpaceSettings;
}

export class TypeEntry {
    id: TypeId,
    name: (&[]u8)?,
    schema_kind: (&[]u8)?,
}

export class TypespaceView {
    count: usize,
    has_builder: bool,
    names: [32](&[]u8)?,
    kinds: [32](&[]u8)?,
    fn typeCount(): usize;
    fn findByName(name: &[]u8): usize?;
}

export class TypeSpace {
    settings: TypeSpaceSettings,
    entries: [32]TypeEntry,
    entry_count: usize,
    fn init(settings: TypeSpaceSettings): TypeSpace;
    fn addType(_: auto, raw_name: &[]u8, schema_kind: &[]u8): TypeId;
    fn toTypespace(): TypespaceView;
}

export fn acceptAsIdent(s: &[]u8): bool;
export fn importTypes(schema_path: &[]u8, struct_builder: bool): TypeSpace;
