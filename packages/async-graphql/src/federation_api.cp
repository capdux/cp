// Apollo Federation v2 Directives, Entities (_entities / _service), and Subgraph SDL Metadata
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct FederationServiceMeta {
    pub version: string = "2.3";
    pub subgraph_name: string = "";
    pub sdl_bytes: usize = 0;
    pub entity_count: usize = 0;

    pub static fn init(): FederationServiceMeta { return FederationServiceMeta{}; }

    pub fn withVersion(*_, val: string): *FederationServiceMeta {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn withSubgraphName(*_, val: string): *FederationServiceMeta {
        _.subgraph_name = val;
        return _;
    }

    pub fn getSubgraphName(): string {
        return _.subgraph_name;
    }

    pub fn withSdlBytes(*_, val: usize): *FederationServiceMeta {
        _.sdl_bytes = val;
        return _;
    }

    pub fn getSdlBytes(): usize {
        return _.sdl_bytes;
    }

    pub fn withEntityCount(*_, val: usize): *FederationServiceMeta {
        _.entity_count = val;
        return _;
    }

    pub fn getEntityCount(): usize {
        return _.entity_count;
    }

    pub fn reset(*_) {
        _.version = "2.3";
        _.subgraph_name = "";
        _.sdl_bytes = 0;
        _.entity_count = 0;
    }

    pub fn eql(other: FederationServiceMeta): bool {
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (!std.mem.eql(u8, _.subgraph_name, other.subgraph_name)) { return false; }
        if (_.sdl_bytes != other.sdl_bytes) { return false; }
        if (_.entity_count != other.entity_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"version\":")?;
        appendEscapedJsonString(alloc, &out, _.version)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subgraph_name\":")?;
        appendEscapedJsonString(alloc, &out, _.subgraph_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sdl_bytes\":")?;
        pushGqlU64(alloc, &out, _.sdl_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"entity_count\":")?;
        pushGqlU64(alloc, &out, _.entity_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct EntityKeySpec {
    pub type_name: string = "";
    pub fields: string = "id";
    pub resolvable: bool = true;

    pub static fn init(): EntityKeySpec { return EntityKeySpec{}; }

    pub fn withTypeName(*_, val: string): *EntityKeySpec {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withFields(*_, val: string): *EntityKeySpec {
        _.fields = val;
        return _;
    }

    pub fn getFields(): string {
        return _.fields;
    }

    pub fn withResolvable(*_, val: bool): *EntityKeySpec {
        _.resolvable = val;
        return _;
    }

    pub fn getResolvable(): bool {
        return _.resolvable;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.fields = "id";
        _.resolvable = true;
    }

    pub fn eql(other: EntityKeySpec): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.fields, other.fields)) { return false; }
        if (_.resolvable != other.resolvable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"fields\":")?;
        appendEscapedJsonString(alloc, &out, _.fields)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolvable\":")?;
        out.appendSlice(alloc, if (_.resolvable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct EntityRepresentationDto {
    pub typename: string = "";
    pub key_field: string = "id";
    pub key_value: string = "";
    pub resolved: bool = false;

    pub static fn init(): EntityRepresentationDto { return EntityRepresentationDto{}; }

    pub fn withTypename(*_, val: string): *EntityRepresentationDto {
        _.typename = val;
        return _;
    }

    pub fn getTypename(): string {
        return _.typename;
    }

    pub fn withKeyField(*_, val: string): *EntityRepresentationDto {
        _.key_field = val;
        return _;
    }

    pub fn getKeyField(): string {
        return _.key_field;
    }

    pub fn withKeyValue(*_, val: string): *EntityRepresentationDto {
        _.key_value = val;
        return _;
    }

    pub fn getKeyValue(): string {
        return _.key_value;
    }

    pub fn withResolved(*_, val: bool): *EntityRepresentationDto {
        _.resolved = val;
        return _;
    }

    pub fn getResolved(): bool {
        return _.resolved;
    }

    pub fn reset(*_) {
        _.typename = "";
        _.key_field = "id";
        _.key_value = "";
        _.resolved = false;
    }

    pub fn eql(other: EntityRepresentationDto): bool {
        if (!std.mem.eql(u8, _.typename, other.typename)) { return false; }
        if (!std.mem.eql(u8, _.key_field, other.key_field)) { return false; }
        if (!std.mem.eql(u8, _.key_value, other.key_value)) { return false; }
        if (_.resolved != other.resolved) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"typename\":")?;
        appendEscapedJsonString(alloc, &out, _.typename)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_field\":")?;
        appendEscapedJsonString(alloc, &out, _.key_field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_value\":")?;
        appendEscapedJsonString(alloc, &out, _.key_value)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolved\":")?;
        out.appendSlice(alloc, if (_.resolved) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FederationFieldDirectives {
    pub external: bool = false;
    pub shareable: bool = false;
    pub inaccessible: bool = false;
    pub requires: string = "";
    pub provides: string = "";
    pub override_from: string = "";
    pub tag: string = "";

    pub static fn init(): FederationFieldDirectives { return FederationFieldDirectives{}; }

    pub fn withExternal(*_, val: bool): *FederationFieldDirectives {
        _.external = val;
        return _;
    }

    pub fn getExternal(): bool {
        return _.external;
    }

    pub fn withShareable(*_, val: bool): *FederationFieldDirectives {
        _.shareable = val;
        return _;
    }

    pub fn getShareable(): bool {
        return _.shareable;
    }

    pub fn withInaccessible(*_, val: bool): *FederationFieldDirectives {
        _.inaccessible = val;
        return _;
    }

    pub fn getInaccessible(): bool {
        return _.inaccessible;
    }

    pub fn withRequires(*_, val: string): *FederationFieldDirectives {
        _.requires = val;
        return _;
    }

    pub fn getRequires(): string {
        return _.requires;
    }

    pub fn withProvides(*_, val: string): *FederationFieldDirectives {
        _.provides = val;
        return _;
    }

    pub fn getProvides(): string {
        return _.provides;
    }

    pub fn withOverrideFrom(*_, val: string): *FederationFieldDirectives {
        _.override_from = val;
        return _;
    }

    pub fn getOverrideFrom(): string {
        return _.override_from;
    }

    pub fn withTag(*_, val: string): *FederationFieldDirectives {
        _.tag = val;
        return _;
    }

    pub fn getTag(): string {
        return _.tag;
    }

    pub fn reset(*_) {
        _.external = false;
        _.shareable = false;
        _.inaccessible = false;
        _.requires = "";
        _.provides = "";
        _.override_from = "";
        _.tag = "";
    }

    pub fn eql(other: FederationFieldDirectives): bool {
        if (_.external != other.external) { return false; }
        if (_.shareable != other.shareable) { return false; }
        if (_.inaccessible != other.inaccessible) { return false; }
        if (!std.mem.eql(u8, _.requires, other.requires)) { return false; }
        if (!std.mem.eql(u8, _.provides, other.provides)) { return false; }
        if (!std.mem.eql(u8, _.override_from, other.override_from)) { return false; }
        if (!std.mem.eql(u8, _.tag, other.tag)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"external\":")?;
        out.appendSlice(alloc, if (_.external) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"shareable\":")?;
        out.appendSlice(alloc, if (_.shareable) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"inaccessible\":")?;
        out.appendSlice(alloc, if (_.inaccessible) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"requires\":")?;
        appendEscapedJsonString(alloc, &out, _.requires)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"provides\":")?;
        appendEscapedJsonString(alloc, &out, _.provides)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"override_from\":")?;
        appendEscapedJsonString(alloc, &out, _.override_from)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tag\":")?;
        appendEscapedJsonString(alloc, &out, _.tag)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FederationLinkDirective {
    pub url: string = "https://specs.apollo.dev/federation/v2.3";
    pub import_as: string = "";
    pub import_count: usize = 0;

    pub static fn init(): FederationLinkDirective { return FederationLinkDirective{}; }

    pub fn withUrl(*_, val: string): *FederationLinkDirective {
        _.url = val;
        return _;
    }

    pub fn getUrl(): string {
        return _.url;
    }

    pub fn withImportAs(*_, val: string): *FederationLinkDirective {
        _.import_as = val;
        return _;
    }

    pub fn getImportAs(): string {
        return _.import_as;
    }

    pub fn withImportCount(*_, val: usize): *FederationLinkDirective {
        _.import_count = val;
        return _;
    }

    pub fn getImportCount(): usize {
        return _.import_count;
    }

    pub fn reset(*_) {
        _.url = "https://specs.apollo.dev/federation/v2.3";
        _.import_as = "";
        _.import_count = 0;
    }

    pub fn eql(other: FederationLinkDirective): bool {
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (!std.mem.eql(u8, _.import_as, other.import_as)) { return false; }
        if (_.import_count != other.import_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"url\":")?;
        appendEscapedJsonString(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"import_as\":")?;
        appendEscapedJsonString(alloc, &out, _.import_as)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"import_count\":")?;
        pushGqlU64(alloc, &out, _.import_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FederationComposeDirective {
    pub directive_name: string = "";
    pub spec_url: string = "";
    pub repeatable: bool = false;

    pub static fn init(): FederationComposeDirective { return FederationComposeDirective{}; }

    pub fn withDirectiveName(*_, val: string): *FederationComposeDirective {
        _.directive_name = val;
        return _;
    }

    pub fn getDirectiveName(): string {
        return _.directive_name;
    }

    pub fn withSpecUrl(*_, val: string): *FederationComposeDirective {
        _.spec_url = val;
        return _;
    }

    pub fn getSpecUrl(): string {
        return _.spec_url;
    }

    pub fn withRepeatable(*_, val: bool): *FederationComposeDirective {
        _.repeatable = val;
        return _;
    }

    pub fn getRepeatable(): bool {
        return _.repeatable;
    }

    pub fn reset(*_) {
        _.directive_name = "";
        _.spec_url = "";
        _.repeatable = false;
    }

    pub fn eql(other: FederationComposeDirective): bool {
        if (!std.mem.eql(u8, _.directive_name, other.directive_name)) { return false; }
        if (!std.mem.eql(u8, _.spec_url, other.spec_url)) { return false; }
        if (_.repeatable != other.repeatable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"directive_name\":")?;
        appendEscapedJsonString(alloc, &out, _.directive_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"spec_url\":")?;
        appendEscapedJsonString(alloc, &out, _.spec_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"repeatable\":")?;
        out.appendSlice(alloc, if (_.repeatable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FederationInterfaceObject {
    pub type_name: string = "";
    pub key_fields: string = "id";
    pub field_count: usize = 0;

    pub static fn init(): FederationInterfaceObject { return FederationInterfaceObject{}; }

    pub fn withTypeName(*_, val: string): *FederationInterfaceObject {
        _.type_name = val;
        return _;
    }

    pub fn getTypeName(): string {
        return _.type_name;
    }

    pub fn withKeyFields(*_, val: string): *FederationInterfaceObject {
        _.key_fields = val;
        return _;
    }

    pub fn getKeyFields(): string {
        return _.key_fields;
    }

    pub fn withFieldCount(*_, val: usize): *FederationInterfaceObject {
        _.field_count = val;
        return _;
    }

    pub fn getFieldCount(): usize {
        return _.field_count;
    }

    pub fn reset(*_) {
        _.type_name = "";
        _.key_fields = "id";
        _.field_count = 0;
    }

    pub fn eql(other: FederationInterfaceObject): bool {
        if (!std.mem.eql(u8, _.type_name, other.type_name)) { return false; }
        if (!std.mem.eql(u8, _.key_fields, other.key_fields)) { return false; }
        if (_.field_count != other.field_count) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"type_name\":")?;
        appendEscapedJsonString(alloc, &out, _.type_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"key_fields\":")?;
        appendEscapedJsonString(alloc, &out, _.key_fields)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"field_count\":")?;
        pushGqlU64(alloc, &out, _.field_count as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SubgraphHealthReport {
    pub subgraph_name: string = "";
    pub schema_valid: bool = true;
    pub entities_resolved: u64 = 0;
    pub entities_failed: u64 = 0;

    pub static fn init(): SubgraphHealthReport { return SubgraphHealthReport{}; }

    pub fn withSubgraphName(*_, val: string): *SubgraphHealthReport {
        _.subgraph_name = val;
        return _;
    }

    pub fn getSubgraphName(): string {
        return _.subgraph_name;
    }

    pub fn withSchemaValid(*_, val: bool): *SubgraphHealthReport {
        _.schema_valid = val;
        return _;
    }

    pub fn getSchemaValid(): bool {
        return _.schema_valid;
    }

    pub fn withEntitiesResolved(*_, val: u64): *SubgraphHealthReport {
        _.entities_resolved = val;
        return _;
    }

    pub fn getEntitiesResolved(): u64 {
        return _.entities_resolved;
    }

    pub fn withEntitiesFailed(*_, val: u64): *SubgraphHealthReport {
        _.entities_failed = val;
        return _;
    }

    pub fn getEntitiesFailed(): u64 {
        return _.entities_failed;
    }

    pub fn reset(*_) {
        _.subgraph_name = "";
        _.schema_valid = true;
        _.entities_resolved = 0;
        _.entities_failed = 0;
    }

    pub fn eql(other: SubgraphHealthReport): bool {
        if (!std.mem.eql(u8, _.subgraph_name, other.subgraph_name)) { return false; }
        if (_.schema_valid != other.schema_valid) { return false; }
        if (_.entities_resolved != other.entities_resolved) { return false; }
        if (_.entities_failed != other.entities_failed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"subgraph_name\":")?;
        appendEscapedJsonString(alloc, &out, _.subgraph_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"schema_valid\":")?;
        out.appendSlice(alloc, if (_.schema_valid) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"entities_resolved\":")?;
        pushGqlU64(alloc, &out, _.entities_resolved as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"entities_failed\":")?;
        pushGqlU64(alloc, &out, _.entities_failed as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct EntityBatchResolution {
    pub requested: usize = 0;
    pub resolved: usize = 0;
    pub null_entries: usize = 0;
    pub duration_us: u64 = 0;

    pub static fn init(): EntityBatchResolution { return EntityBatchResolution{}; }

    pub fn withRequested(*_, val: usize): *EntityBatchResolution {
        _.requested = val;
        return _;
    }

    pub fn getRequested(): usize {
        return _.requested;
    }

    pub fn withResolved(*_, val: usize): *EntityBatchResolution {
        _.resolved = val;
        return _;
    }

    pub fn getResolved(): usize {
        return _.resolved;
    }

    pub fn withNullEntries(*_, val: usize): *EntityBatchResolution {
        _.null_entries = val;
        return _;
    }

    pub fn getNullEntries(): usize {
        return _.null_entries;
    }

    pub fn withDurationUs(*_, val: u64): *EntityBatchResolution {
        _.duration_us = val;
        return _;
    }

    pub fn getDurationUs(): u64 {
        return _.duration_us;
    }

    pub fn reset(*_) {
        _.requested = 0;
        _.resolved = 0;
        _.null_entries = 0;
        _.duration_us = 0;
    }

    pub fn eql(other: EntityBatchResolution): bool {
        if (_.requested != other.requested) { return false; }
        if (_.resolved != other.resolved) { return false; }
        if (_.null_entries != other.null_entries) { return false; }
        if (_.duration_us != other.duration_us) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"requested\":")?;
        pushGqlU64(alloc, &out, _.requested as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resolved\":")?;
        pushGqlU64(alloc, &out, _.resolved as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"null_entries\":")?;
        pushGqlU64(alloc, &out, _.null_entries as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"duration_us\":")?;
        pushGqlU64(alloc, &out, _.duration_us as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct FederationTagMeta {
    pub target_type: string = "";
    pub target_field: string = "";
    pub tag_name: string = "";

    pub static fn init(): FederationTagMeta { return FederationTagMeta{}; }

    pub fn withTargetType(*_, val: string): *FederationTagMeta {
        _.target_type = val;
        return _;
    }

    pub fn getTargetType(): string {
        return _.target_type;
    }

    pub fn withTargetField(*_, val: string): *FederationTagMeta {
        _.target_field = val;
        return _;
    }

    pub fn getTargetField(): string {
        return _.target_field;
    }

    pub fn withTagName(*_, val: string): *FederationTagMeta {
        _.tag_name = val;
        return _;
    }

    pub fn getTagName(): string {
        return _.tag_name;
    }

    pub fn reset(*_) {
        _.target_type = "";
        _.target_field = "";
        _.tag_name = "";
    }

    pub fn eql(other: FederationTagMeta): bool {
        if (!std.mem.eql(u8, _.target_type, other.target_type)) { return false; }
        if (!std.mem.eql(u8, _.target_field, other.target_field)) { return false; }
        if (!std.mem.eql(u8, _.tag_name, other.tag_name)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"target_type\":")?;
        appendEscapedJsonString(alloc, &out, _.target_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"target_field\":")?;
        appendEscapedJsonString(alloc, &out, _.target_field)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"tag_name\":")?;
        appendEscapedJsonString(alloc, &out, _.tag_name)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

