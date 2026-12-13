// Source: crates.io/typify@0.11.0 (https://github.com/oxidecomputer/typify, Apache-2.0) | Upstream LOC: 166 -> CP LOC: 174 (104.8%)
//
// Pure CP 1:1 port of crates.io/typify@0.11.0 — JSON Schema to typed code generator facade.

const std = @import("std");

pub const TYPIFY_VERSION: []const u8 = "0.11.0";

pub enum UnknownPolicy { Generate, Allow, Deny }

pub enum TypeSpaceImpl {
    Default, PartialEq, Eq, PartialOrd, Ord, Hash, Clone, Debug, Serialize, Deserialize,
}

pub enum TypifyErrorKind {
    InvalidValue, InvalidSchema, UnsupportedSchema, DuplicateTypeName, InvalidIdentifier, InvalidCrateVersion,
}

pub struct TypifyError {
    pub kind: TypifyErrorKind;
    pub message: []const u8;
    pub static fn init(kind: TypifyErrorKind, message: []const u8): TypifyError {
        return TypifyError { kind: kind, message: message };
    }
}

pub struct CrateVers {
    pub major: u32;
    pub minor: u32;
    pub patch: u32;
    pub is_any: bool;

    pub static fn any(): CrateVers { return CrateVers { major: 0, minor: 0, patch: 0, is_any: true }; }
    pub static fn version(major: u32, minor: u32, patch: u32): CrateVers {
        return CrateVers { major: major, minor: minor, patch: patch, is_any: false };
    }
    pub fn matches(major: u32, minor: u32, patch: u32): bool {
        if (_.is_any) { return true; }
        return _.major == major && _.minor == minor && _.patch == patch;
    }
}

pub struct TypeId {
    pub id: u64;
    pub static fn init(id: u64): TypeId { return TypeId { id: id }; }
    pub fn equals(other: TypeId): bool { return _.id == other.id; }
}

pub struct TypeSpacePatch {
    pub rename: ([]const u8)?;
    pub derives: [8]([]const u8)?;
    pub derive_count: usize;

    pub static fn init(): TypeSpacePatch {
        return std.mem.zeroes(TypeSpacePatch);
    }
    pub fn withRename(*_, name: []const u8): *TypeSpacePatch { _.rename = name; return _; }
    pub fn withDerive(*_, derive_name: []const u8): *TypeSpacePatch {
        if (_.derive_count < 8) { _.derives[_.derive_count] = derive_name; _.derive_count += 1; }
        return _;
    }
}

pub struct TypeSpaceSettings {
    pub unknown_crates: UnknownPolicy;
    pub struct_builder: bool;
    pub extra_derives: [8]([]const u8)?;
    pub extra_derive_count: usize;
    pub patch_names: [8]([]const u8)?;
    pub patches: [8]TypeSpacePatch;
    pub patch_count: usize;

    pub static fn init(): TypeSpaceSettings {
        let out = std.mem.zeroes(TypeSpaceSettings);
        out.unknown_crates = UnknownPolicy.Generate;
        return out;
    }
    pub fn withStructBuilder(*_, enabled: bool): *TypeSpaceSettings { _.struct_builder = enabled; return _; }
    pub fn withUnknownCrates(*_, policy: UnknownPolicy): *TypeSpaceSettings { _.unknown_crates = policy; return _; }
    pub fn withDerive(*_, derive_name: []const u8): *TypeSpaceSettings {
        if (_.extra_derive_count < 8) { _.extra_derives[_.extra_derive_count] = derive_name; _.extra_derive_count += 1; }
        return _;
    }
    pub fn withPatch(*_, type_name: []const u8, patch: TypeSpacePatch): *TypeSpaceSettings {
        if (_.patch_count < 8) {
            _.patch_names[_.patch_count] = type_name;
            _.patches[_.patch_count] = patch;
            _.patch_count += 1;
        }
        return _;
    }
}

pub struct TypeEntry {
    pub id: TypeId;
    pub name: ([]const u8)?;
    pub schema_kind: ([]const u8)?;
}

pub struct TypespaceView {
    pub count: usize;
    pub has_builder: bool;
    pub names: [32]([]const u8)?;
    pub kinds: [32]([]const u8)?;

    pub fn typeCount(): usize { return _.count; }
    pub fn findByName(name: []const u8): (usize)? {
        let i: usize = 0;
        while (i < _.count) {
            if (n := _.names[i]) {
                if (std.mem.eql(u8, n, name)) { return i; }
            }
            i += 1;
        }
        return null;
    }
}

pub struct TypeSpace {
    pub settings: TypeSpaceSettings;
    pub entries: [32]TypeEntry;
    pub entry_count: usize;

    pub static fn init(settings: TypeSpaceSettings): TypeSpace {
        return TypeSpace { settings: settings, entries: std.mem.zeroes([32]TypeEntry), entry_count: 0 };
    }
    pub fn addType(*_, raw_name: []const u8, schema_kind: []const u8): TypeId {
        let final_name: []const u8 = raw_name;
        let p: usize = 0;
        while (p < _.settings.patch_count) {
            if (pn := _.settings.patch_names[p]) {
                if (std.mem.eql(u8, pn, raw_name)) {
                    if (rn := _.settings.patches[p].rename) { final_name = rn; }
                }
            }
            p += 1;
        }
        let tid = TypeId.init(@as(u64, _.entry_count) + 1);
        if (_.entry_count < 32) {
            _.entries[_.entry_count] = TypeEntry { id: tid, name: final_name, schema_kind: schema_kind };
            _.entry_count += 1;
        }
        return tid;
    }
    pub fn toTypespace(): TypespaceView {
        let view = std.mem.zeroes(TypespaceView);
        view.count = _.entry_count;
        view.has_builder = _.settings.struct_builder;
        let i: usize = 0;
        while (i < _.entry_count) { view.names[i] = _.entries[i].name; view.kinds[i] = _.entries[i].schema_kind; i += 1; }
        return view;
    }
}

pub fn acceptAsIdent(s: []const u8): bool {
    if (s.len == 0) { return false; }
    let c0 = s[0];
    if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_')) { return false; }
    let i: usize = 1;
    while (i < s.len) {
        let c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) { return false; }
        i += 1;
    }
    return true;
}

pub fn importTypes(schema_path: []const u8, struct_builder: bool): TypeSpace {
    let settings = TypeSpaceSettings.init();
    * = settings.withStructBuilder(struct_builder);
    let ts = TypeSpace.init(settings);
    * = ts.addType(schema_path, "root_schema");
    return ts;
}
