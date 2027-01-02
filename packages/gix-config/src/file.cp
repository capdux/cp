// packages/gix-config/src/file.cp
// High-level `File` wrapper combining parsing, reading, typed access, mutation, formatting,
// serialization, and conditional include resolution.
// 1:1 port of crates.io/gix-config@0.63.0 `File` public API.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Source, OptBytes, EnvVarFn } from "./source.cp";
import { LookupError, Metadata, SectionId, OwnedList } from "./lookup.cp";
import { EventRef } from "./parse_event.cp";
import { Events } from "./parse_bytes.cp";
import { ImplicitValueResult, SectionRef, Section } from "./file_section.cp";
import {
    OptionalBytesResult,
    BytesResult,
    BytesListResult,
    SectionMut,
} from "./file_mutable.cp";
import { FileStorage, SectionFilterFn } from "./file_storage.cp";
import {
    ValueWithSectionResult,
    ValuesWithSectionsResult,
    SectionRefResult,
    OptionalBoolResult,
    OptionalI64Result,
    OptionalI64ListResult,
    OptionalColorResult,
    OwnedConfigPath,
    rawValue as fa_rawValue,
    rawValueBy as fa_rawValueBy,
    rawValueFilter as fa_rawValueFilter,
    rawValueFilterBy as fa_rawValueFilterBy,
    rawValueWithSection as fa_rawValueWithSection,
    rawValueWithSectionBy as fa_rawValueWithSectionBy,
    rawValueWithSectionFilter as fa_rawValueWithSectionFilter,
    rawValueWithSectionFilterBy as fa_rawValueWithSectionFilterBy,
    rawValues as fa_rawValues,
    rawValuesBy as fa_rawValuesBy,
    rawValuesFilter as fa_rawValuesFilter,
    rawValuesFilterBy as fa_rawValuesFilterBy,
    rawValuesWithSections as fa_rawValuesWithSections,
    rawValuesWithSectionsBy as fa_rawValuesWithSectionsBy,
    rawValuesWithSectionsFilter as fa_rawValuesWithSectionsFilter,
    rawValuesWithSectionsFilterBy as fa_rawValuesWithSectionsFilterBy,
    stringVal as fa_stringVal,
    stringBy as fa_stringBy,
    stringFilter as fa_stringFilter,
    stringFilterBy as fa_stringFilterBy,
    stringImplicit as fa_stringImplicit,
    stringImplicitBy as fa_stringImplicitBy,
    stringImplicitFilter as fa_stringImplicitFilter,
    stringImplicitFilterBy as fa_stringImplicitFilterBy,
    stringsVal as fa_stringsVal,
    stringsBy as fa_stringsBy,
    stringsFilter as fa_stringsFilter,
    stringsFilterBy as fa_stringsFilterBy,
    booleanVal as fa_booleanVal,
    booleanBy as fa_booleanBy,
    booleanFilter as fa_booleanFilter,
    booleanFilterBy as fa_booleanFilterBy,
    integerVal as fa_integerVal,
    integerBy as fa_integerBy,
    integerFilter as fa_integerFilter,
    integerFilterBy as fa_integerFilterBy,
    integersVal as fa_integersVal,
    integersBy as fa_integersBy,
    integersFilter as fa_integersFilter,
    integersFilterBy as fa_integersFilterBy,
    pathVal as fa_pathVal,
    pathBy as fa_pathBy,
    pathFilter as fa_pathFilter,
    pathFilterBy as fa_pathFilterBy,
    colorVal as fa_colorVal,
    colorBy as fa_colorBy,
    colorFilter as fa_colorFilter,
    colorFilterBy as fa_colorFilterBy,
    sectionLookup as fa_sectionLookup,
    sectionByKey as fa_sectionByKey,
    sectionFilter as fa_sectionFilter,
    sectionFilterByKey as fa_sectionFilterByKey,
    sectionsByName as fa_sectionsByName,
    sectionsByNameAndFilter as fa_sectionsByNameAndFilter,
    allSections as fa_allSections,
    numValues as fa_numValues,
    isVoid as fa_isVoid,
    frontmatterEvents as fa_frontmatterEvents,
} from "./file_access.cp";
import {
    SectionMutResult,
    ValueMutResult,
    MultiValueMutResult,
    sectionMut as fm_sectionMut,
    sectionMutByKey as fm_sectionMutByKey,
    sectionMutById as fm_sectionMutById,
    sectionMutFilter as fm_sectionMutFilter,
    sectionMutFilterByKey as fm_sectionMutFilterByKey,
    sectionMutOrCreateNew as fm_sectionMutOrCreateNew,
    sectionMutOrCreateNewFilter as fm_sectionMutOrCreateNewFilter,
    newSection as fm_newSection,
    newSectionWithMeta as fm_newSectionWithMeta,
    removeSection as fm_removeSection,
    removeSectionById as fm_removeSectionById,
    removeSectionFilter as fm_removeSectionFilter,
    pushSection as fm_pushSection,
    renameSection as fm_renameSection,
    renameSectionFilter as fm_renameSectionFilter,
    rawValueMut as fm_rawValueMut,
    rawValueMutBy as fm_rawValueMutBy,
    rawValueMutFilter as fm_rawValueMutFilter,
    rawValueMutFilterBy as fm_rawValueMutFilterBy,
    rawValuesMut as fm_rawValuesMut,
    rawValuesMutBy as fm_rawValuesMutBy,
    rawValuesMutFilter as fm_rawValuesMutFilter,
    rawValuesMutFilterBy as fm_rawValuesMutFilterBy,
    setExistingRawValue as fm_setExistingRawValue,
    setExistingRawValueBy as fm_setExistingRawValueBy,
    setRawValue as fm_setRawValue,
    setRawValueBy as fm_setRawValueBy,
    setRawValueFilter as fm_setRawValueFilter,
    setRawValueFilterBy as fm_setRawValueFilterBy,
    setExistingRawMultiValue as fm_setExistingRawMultiValue,
    setExistingRawMultiValueBy as fm_setExistingRawMultiValueBy,
} from "./file_mutate.cp";
import {
    InitOptions,
    IncludeObserverFn,
    storageFromParseEventsNoIncludes,
    resolveIncludes as fi_resolveIncludes,
    resolveIncludesWithObserver as fi_resolveIncludesWithObserver,
} from "./file_includes.cp";
import {
    storageFromBytesNoIncludes,
    storageFromBytesOwned,
    storageFromPathNoIncludes,
    storageFromPathsMetadata,
    storageFromEnv,
    storageFromEnvWithLookup,
    storageFromGlobals,
    storageFromEnvironmentOverrides,
    storageFromGitDir,
} from "./file_init.cp";

/// Result wrapper for `File` construction methods.
pub struct FileResult {
    pub file: File? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_) {
        if (_.file != null) {
            _.file.?.deinit();
            _.file = null;
        }
    }
}

/// High-level `git-config` reader and writer supporting lossless parsing, editing,
/// multivar lookups, metadata filtering, formatting, and conditional includes.
pub struct File {
    pub storage: FileStorage,

    // ==================== Constructors ====================

    /// Create an empty `File` with the given `meta_in` attached to new sections.
    pub static fn new(alloc: std.mem.Allocator, meta_in: Metadata): File {
        return File { storage: FileStorage.new(alloc, meta_in) };
    }

    /// Create an empty `File` with `Metadata.api()`.
    pub static fn defaultFile(alloc: std.mem.Allocator): File {
        return File { storage: FileStorage.defaultStorage(alloc) };
    }

    /// Parse `input` string/bytes into a `File` with `Metadata.api()` and no include resolution.
    pub static fn fromStr(alloc: std.mem.Allocator, input: []const u8): FileResult {
        return File.fromBytesNoIncludes(alloc, input, Metadata.api(), InitOptions.defaultOptions());
    }

    /// Parse `input` bytes into a `File` without following includes.
    pub static fn fromBytesNoIncludes(
        alloc: std.mem.Allocator,
        input: []const u8,
        meta_in: Metadata,
        options: InitOptions,
    ): FileResult {
        const res = storageFromBytesNoIncludes(alloc, input, meta_in, options);
        if (!res.isOk()) return FileResult { err: res.err };
        return FileResult { file: File { storage: res.storage.? } };
    }

    /// Parse `input` bytes into a `File` and resolve includes according to `options`.
    pub static fn fromBytesOwned(
        alloc: std.mem.Allocator,
        input: []const u8,
        meta_in: Metadata,
        options: InitOptions,
    ): FileResult {
        const res = storageFromBytesOwned(alloc, input, meta_in, options);
        if (!res.isOk()) return FileResult { err: res.err };
        return FileResult { file: File { storage: res.storage.? } };
    }

    /// Build a `File` from already-parsed `Events` without resolving includes.
    pub static fn fromParseEventsNoIncludes(
        alloc: std.mem.Allocator,
        events: *Events,
        meta_in: Metadata,
    ): File {
        return File { storage: storageFromParseEventsNoIncludes(alloc, events, meta_in) };
    }

    /// Load a single file at `file_path` with `source` without following includes.
    pub static fn fromPathNoIncludes(
        alloc: std.mem.Allocator,
        file_path: []const u8,
        source: Source,
    ): FileResult {
        const res = storageFromPathNoIncludes(alloc, file_path, source);
        if (!res.isOk()) return FileResult { err: res.err };
        return FileResult { file: File { storage: res.storage.? } };
    }

    /// Load and merge multiple configuration files from `metas`.
    pub static fn fromPathsMetadata(
        alloc: std.mem.Allocator,
        metas: []const Metadata,
        err_on_non_existing_paths: bool,
        options: InitOptions,
    ): FileResult {
        const res = storageFromPathsMetadata(alloc, metas, err_on_non_existing_paths, options);
        if (!res.isOk()) return FileResult { err: res.err };
        if (s := res.storage) {
            return FileResult { file: File { storage: s } };
        }
        return FileResult { file: null };
    }

    /// Load configuration from `GIT_CONFIG_*` environment variables.
    pub static fn fromEnv(alloc: std.mem.Allocator, options: InitOptions): FileResult {
        const res = storageFromEnv(alloc, options);
        if (!res.isOk()) return FileResult { err: res.err };
        if (s := res.storage) {
            return FileResult { file: File { storage: s } };
        }
        return FileResult { file: null };
    }

    /// Load configuration from `GIT_CONFIG_*` using a custom `env_lookup` callback.
    pub static fn fromEnvWithLookup(
        alloc: std.mem.Allocator,
        options: InitOptions,
        env_lookup: *const fn (std.mem.Allocator, []const u8) OptBytes,
    ): FileResult {
        const res = storageFromEnvWithLookup(alloc, options, env_lookup);
        if (!res.isOk()) return FileResult { err: res.err };
        if (s := res.storage) {
            return FileResult { file: File { storage: s } };
        }
        return FileResult { file: null };
    }

    /// Load all global configuration files (`GitInstallation`, `System`, `Git`, `User`).
    pub static fn fromGlobals(alloc: std.mem.Allocator): FileResult {
        const res = storageFromGlobals(alloc);
        if (!res.isOk()) return FileResult { err: res.err };
        return FileResult { file: File { storage: res.storage.? } };
    }

    /// Load environment overrides (`GIT_CONFIG_*`), returning an empty `File` if unset.
    pub static fn fromEnvironmentOverrides(alloc: std.mem.Allocator): FileResult {
        const res = storageFromEnvironmentOverrides(alloc);
        if (!res.isOk()) return FileResult { err: res.err };
        return FileResult { file: File { storage: res.storage.? } };
    }

    /// Load complete repository configuration from `git_dir` (`.git` directory).
    pub static fn fromGitDir(alloc: std.mem.Allocator, git_dir: []const u8): FileResult {
        const res = storageFromGitDir(alloc, git_dir);
        if (!res.isOk()) return FileResult { err: res.err };
        return FileResult { file: File { storage: res.storage.? } };
    }

    /// Free all memory owned by this `File`.
    pub fn deinit(*_) {
        _.storage.deinit();
    }

    // ==================== Raw Value Accessors ====================

    pub fn rawValue(*_, key: []const u8): BytesResult {
        return fa_rawValue(&_.storage, key);
    }

    pub fn rawValueBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): BytesResult {
        return fa_rawValueBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn rawValueFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): BytesResult {
        return fa_rawValueFilter(&_.storage, key, filter);
    }

    pub fn rawValueFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): BytesResult {
        return fa_rawValueFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn rawValueWithSection(*_, key: []const u8): ValueWithSectionResult {
        return fa_rawValueWithSection(&_.storage, key);
    }

    pub fn rawValueWithSectionBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
    ): ValueWithSectionResult {
        return fa_rawValueWithSectionBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn rawValueWithSectionFilter(
        *_,
        key: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ValueWithSectionResult {
        return fa_rawValueWithSectionFilter(&_.storage, key, filter);
    }

    pub fn rawValueWithSectionFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ValueWithSectionResult {
        return fa_rawValueWithSectionFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn rawValues(*_, key: []const u8): BytesListResult {
        return fa_rawValues(&_.storage, key);
    }

    pub fn rawValuesBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): BytesListResult {
        return fa_rawValuesBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn rawValuesFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): BytesListResult {
        return fa_rawValuesFilter(&_.storage, key, filter);
    }

    pub fn rawValuesFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): BytesListResult {
        return fa_rawValuesFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn rawValuesWithSections(*_, key: []const u8): ValuesWithSectionsResult {
        return fa_rawValuesWithSections(&_.storage, key);
    }

    pub fn rawValuesWithSectionsBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
    ): ValuesWithSectionsResult {
        return fa_rawValuesWithSectionsBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn rawValuesWithSectionsFilter(
        *_,
        key: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ValuesWithSectionsResult {
        return fa_rawValuesWithSectionsFilter(&_.storage, key, filter);
    }

    pub fn rawValuesWithSectionsFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ValuesWithSectionsResult {
        return fa_rawValuesWithSectionsFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    // ==================== Comfort Accessors ====================

    pub fn string(*_, key: []const u8): ([]u8)? {
        return fa_stringVal(&_.storage, key);
    }

    pub fn stringBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): ([]u8)? {
        return fa_stringBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn stringFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): ([]u8)? {
        return fa_stringFilter(&_.storage, key, filter);
    }

    pub fn stringFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ([]u8)? {
        return fa_stringFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn stringImplicit(*_, key: []const u8): ImplicitValueResult {
        return fa_stringImplicit(&_.storage, key);
    }

    pub fn stringImplicitBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): ImplicitValueResult {
        return fa_stringImplicitBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn stringImplicitFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): ImplicitValueResult {
        return fa_stringImplicitFilter(&_.storage, key, filter);
    }

    pub fn stringImplicitFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ImplicitValueResult {
        return fa_stringImplicitFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn strings(*_, key: []const u8): OwnedList<[]u8>? {
        return fa_stringsVal(&_.storage, key);
    }

    pub fn stringsBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): OwnedList<[]u8>? {
        return fa_stringsBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn stringsFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): OwnedList<[]u8>? {
        return fa_stringsFilter(&_.storage, key, filter);
    }

    pub fn stringsFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OwnedList<[]u8>? {
        return fa_stringsFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn boolean(*_, key: []const u8): OptionalBoolResult {
        return fa_booleanVal(&_.storage, key);
    }

    pub fn booleanBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): OptionalBoolResult {
        return fa_booleanBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn booleanFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): OptionalBoolResult {
        return fa_booleanFilter(&_.storage, key, filter);
    }

    pub fn booleanFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OptionalBoolResult {
        return fa_booleanFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn integer(*_, key: []const u8): OptionalI64Result {
        return fa_integerVal(&_.storage, key);
    }

    pub fn integerBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): OptionalI64Result {
        return fa_integerBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn integerFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): OptionalI64Result {
        return fa_integerFilter(&_.storage, key, filter);
    }

    pub fn integerFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OptionalI64Result {
        return fa_integerFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn integers(*_, key: []const u8): OptionalI64ListResult {
        return fa_integersVal(&_.storage, key);
    }

    pub fn integersBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): OptionalI64ListResult {
        return fa_integersBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn integersFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): OptionalI64ListResult {
        return fa_integersFilter(&_.storage, key, filter);
    }

    pub fn integersFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OptionalI64ListResult {
        return fa_integersFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn path(*_, key: []const u8): OwnedConfigPath? {
        return fa_pathVal(&_.storage, key);
    }

    pub fn pathBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): OwnedConfigPath? {
        return fa_pathBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn pathFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): OwnedConfigPath? {
        return fa_pathFilter(&_.storage, key, filter);
    }

    pub fn pathFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OwnedConfigPath? {
        return fa_pathFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn color(*_, key: []const u8): OptionalColorResult {
        return fa_colorVal(&_.storage, key);
    }

    pub fn colorBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): OptionalColorResult {
        return fa_colorBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn colorFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): OptionalColorResult {
        return fa_colorFilter(&_.storage, key, filter);
    }

    pub fn colorFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OptionalColorResult {
        return fa_colorFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    // ==================== Section & Metadata Accessors ====================

    pub fn section(*_, name: []const u8, subsection_name: ([]const u8)?): SectionRefResult {
        return fa_sectionLookup(&_.storage, name, subsection_name);
    }

    pub fn sectionByKey(*_, section_key: []const u8): SectionRefResult {
        return fa_sectionByKey(&_.storage, section_key);
    }

    pub fn sectionFilter(*_, name: []const u8, subsection_name: ([]const u8)?, filter: *const fn (*const Metadata) bool): SectionRefResult {
        return fa_sectionFilter(&_.storage, name, subsection_name, filter);
    }

    pub fn sectionFilterByKey(*_, section_key: []const u8, filter: *const fn (*const Metadata) bool): SectionRefResult {
        return fa_sectionFilterByKey(&_.storage, section_key, filter);
    }

    pub fn sectionsByName(*_, name: []const u8): OwnedList<SectionRef>? {
        return fa_sectionsByName(&_.storage, name);
    }

    pub fn sectionsByNameAndFilter(*_, name: []const u8, filter: *const fn (*const Metadata) bool): OwnedList<SectionRef>? {
        return fa_sectionsByNameAndFilter(&_.storage, name, filter);
    }

    pub fn sections(*_): OwnedList<SectionRef>? {
        return fa_allSections(&_.storage);
    }

    pub fn numValues(*_): usize {
        return fa_numValues(&_.storage);
    }

    pub fn isVoid(*_): bool {
        return fa_isVoid(&_.storage);
    }

    pub fn meta(*_): *const Metadata {
        return &_.storage.meta;
    }

    pub fn setMeta(*_, new_meta: Metadata): bool {
        const cloned = new_meta.clone(_.storage.alloc) ?? return false;
        _.storage.meta.deinit(_.storage.alloc);
        _.storage.meta = cloned;
        return true;
    }

    pub fn frontmatter(*_): OwnedList<EventRef>? {
        return fa_frontmatterEvents(&_.storage);
    }

    pub fn detectNewlineStyle(*_): []const u8 {
        return _.storage.detectNewlineStyle();
    }

    // ==================== Mutation ====================

    pub fn sectionMut(*_, name: []const u8, subsection_name: ([]const u8)?): SectionMutResult {
        return fm_sectionMut(&_.storage, name, subsection_name);
    }

    pub fn sectionMutByKey(*_, key: []const u8): SectionMutResult {
        return fm_sectionMutByKey(&_.storage, key);
    }

    pub fn sectionMutById(*_, id: SectionId): SectionMut? {
        return fm_sectionMutById(&_.storage, id);
    }

    pub fn sectionMutFilter(*_, name: []const u8, subsection_name: ([]const u8)?, filter: *const fn (*const Metadata) bool): SectionMutResult {
        return fm_sectionMutFilter(&_.storage, name, subsection_name, filter);
    }

    pub fn sectionMutFilterByKey(*_, key: []const u8, filter: *const fn (*const Metadata) bool): SectionMutResult {
        return fm_sectionMutFilterByKey(&_.storage, key, filter);
    }

    pub fn sectionMutOrCreateNew(*_, name: []const u8, subsection_name: ([]const u8)?): SectionMutResult {
        return fm_sectionMutOrCreateNew(&_.storage, name, subsection_name);
    }

    pub fn sectionMutOrCreateNewFilter(*_, name: []const u8, subsection_name: ([]const u8)?, filter: *const fn (*const Metadata) bool): SectionMutResult {
        return fm_sectionMutOrCreateNewFilter(&_.storage, name, subsection_name, filter);
    }

    pub fn newSection(*_, name: []const u8, subsection: ([]const u8)?): SectionMutResult {
        return fm_newSection(&_.storage, name, subsection);
    }

    pub fn newSectionWithMeta(*_, name: []const u8, subsection: ([]const u8)?, meta_in: Metadata): SectionMutResult {
        return fm_newSectionWithMeta(&_.storage, name, subsection, meta_in);
    }

    pub fn removeSection(*_, name: []const u8, subsection_name: ([]const u8)?): Section? {
        return fm_removeSection(&_.storage, name, subsection_name);
    }

    pub fn removeSectionById(*_, id: SectionId): Section? {
        return fm_removeSectionById(&_.storage, id);
    }

    pub fn removeSectionFilter(*_, name: []const u8, subsection_name: ([]const u8)?, filter: *const fn (*const Metadata) bool): Section? {
        return fm_removeSectionFilter(&_.storage, name, subsection_name, filter);
    }

    pub fn pushSection(*_, sec: *Section): SectionMutResult {
        return fm_pushSection(&_.storage, sec);
    }

    pub fn renameSection(*_, name: []const u8, subsection_name: ([]const u8)?, new_name: []const u8, new_subsection_name: ([]const u8)?): LookupError {
        return fm_renameSection(&_.storage, name, subsection_name, new_name, new_subsection_name);
    }

    pub fn renameSectionFilter(
        *_,
        name: []const u8,
        subsection_name: ([]const u8)?,
        new_name: []const u8,
        new_subsection_name: ([]const u8)?,
        filter: *const fn (*const Metadata) bool,
    ): LookupError {
        return fm_renameSectionFilter(&_.storage, name, subsection_name, new_name, new_subsection_name, filter);
    }

    pub fn rawValueMut(*_, key: []const u8): ValueMutResult {
        return fm_rawValueMut(&_.storage, key);
    }

    pub fn rawValueMutBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): ValueMutResult {
        return fm_rawValueMutBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn rawValueMutFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): ValueMutResult {
        return fm_rawValueMutFilter(&_.storage, key, filter);
    }

    pub fn rawValueMutFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): ValueMutResult {
        return fm_rawValueMutFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn rawValuesMut(*_, key: []const u8): MultiValueMutResult {
        return fm_rawValuesMut(&_.storage, key);
    }

    pub fn rawValuesMutBy(*_, section_name: []const u8, subsection_name: ([]const u8)?, value_name: []const u8): MultiValueMutResult {
        return fm_rawValuesMutBy(&_.storage, section_name, subsection_name, value_name);
    }

    pub fn rawValuesMutFilter(*_, key: []const u8, filter: *const fn (*const Metadata) bool): MultiValueMutResult {
        return fm_rawValuesMutFilter(&_.storage, key, filter);
    }

    pub fn rawValuesMutFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): MultiValueMutResult {
        return fm_rawValuesMutFilterBy(&_.storage, section_name, subsection_name, value_name, filter);
    }

    pub fn setExistingRawValue(*_, key: []const u8, new_value: []const u8): LookupError {
        return fm_setExistingRawValue(&_.storage, key, new_value);
    }

    pub fn setExistingRawValueBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        new_value: []const u8,
    ): LookupError {
        return fm_setExistingRawValueBy(&_.storage, section_name, subsection_name, value_name, new_value);
    }

    pub fn setRawValue(*_, key: []const u8, new_value: []const u8): OptionalBytesResult {
        return fm_setRawValue(&_.storage, key, new_value);
    }

    pub fn setRawValueBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        new_value: []const u8,
    ): OptionalBytesResult {
        return fm_setRawValueBy(&_.storage, section_name, subsection_name, value_name, new_value);
    }

    pub fn setRawValueFilter(*_, key: []const u8, new_value: []const u8, filter: *const fn (*const Metadata) bool): OptionalBytesResult {
        return fm_setRawValueFilter(&_.storage, key, new_value, filter);
    }

    pub fn setRawValueFilterBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        new_value: []const u8,
        filter: *const fn (*const Metadata) bool,
    ): OptionalBytesResult {
        return fm_setRawValueFilterBy(&_.storage, section_name, subsection_name, value_name, new_value, filter);
    }

    pub fn setExistingRawMultiValue(*_, key: []const u8, new_values: []const []const u8): LookupError {
        return fm_setExistingRawMultiValue(&_.storage, key, new_values);
    }

    pub fn setExistingRawMultiValueBy(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
        value_name: []const u8,
        new_values: []const []const u8,
    ): LookupError {
        return fm_setExistingRawMultiValueBy(&_.storage, section_name, subsection_name, value_name, new_values);
    }

    // ==================== Serialization, Appending, Includes & Equality ====================

    /// Append another `File` to the end of `self`, consuming `other`.
    pub fn append(*_, other: *File): LookupError {
        return _.storage.appendOrInsert(&other.storage, null);
    }

    /// Resolve `include` and `includeIf` directives in this file.
    pub fn resolveIncludes(*_, options: InitOptions): LookupError {
        return fi_resolveIncludes(&_.storage, options);
    }

    /// Resolve `include` and `includeIf` directives, calling `observe` on each resolved path.
    pub fn resolveIncludesWithObserver(*_, options: InitOptions, observe: IncludeObserverFn?): LookupError {
        return fi_resolveIncludesWithObserver(&_.storage, options, observe);
    }

    /// Serialize this file to `out` (losslessly preserving comments and whitespace).
    pub fn writeTo(*_, alloc: std.mem.Allocator, out: *OwnedBytes): bool {
        return _.storage.writeTo(alloc, out);
    }

    /// Serialize sections passing `filter` into `out`.
    pub fn writeToFilter(*_, alloc: std.mem.Allocator, out: *OwnedBytes, filter: SectionFilterFn): bool {
        return _.storage.writeToFilter(alloc, out, filter);
    }

    /// Serialize this file into an owned byte string.
    pub fn toBstring(*_, alloc: std.mem.Allocator): ([]u8)? {
        return _.storage.toBstring(alloc);
    }

    /// Semantic equality (compares sections, case-insensitive keys, and normalized values; ignores whitespace/comments).
    pub fn eql(*_, other: *File): bool {
        return _.storage.eql(&other.storage);
    }
}
