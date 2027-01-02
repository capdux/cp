// packages/gix-config/src/lookup.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/lookup.rs`, `src/file/meta.rs`, and core file index types.

const std = @import("std");
import { strEq } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { Trust } from "gix-sec";
import { Source } from "./source.cp";

/// Classification of errors produced during lookup, mutation, parsing, or include resolution.
pub enum LookupErrorKind: u8 {
    None = 0,
    SectionMissing = 1,
    SubsectionMissing = 2,
    KeyMissing = 3,
    FailedConversion = 4,
    InvalidKey = 5,
    InvalidSectionName = 6,
    InvalidSubsectionName = 7,
    InvalidValueName = 8,
    SpanOverflow = 9,
    ParseError = 10,
    IoError = 11,
    IncludeMaxDepthExceeded = 12,
    InterpolationFailed = 13,
    MissingConfigPath = 14,
    MissingGitDir = 15,
    OutOfMemory = 16,
}

/// Structured error returned by `File` lookup, parsing, mutation, and include resolution APIs.
pub struct LookupError {
    pub kind: LookupErrorKind = LookupErrorKind.None,
    pub message: []const u8 = "",
    pub line_number: usize = 0,

    pub static fn none(): LookupError {
        return LookupError {
            kind: LookupErrorKind.None,
            message: "",
            line_number: 0,
        };
    }

    pub static fn sectionMissing(): LookupError {
        return LookupError {
            kind: LookupErrorKind.SectionMissing,
            message: "The requested section does not exist",
        };
    }

    pub static fn subsectionMissing(): LookupError {
        return LookupError {
            kind: LookupErrorKind.SubsectionMissing,
            message: "The requested subsection does not exist",
        };
    }

    pub static fn keyMissing(): LookupError {
        return LookupError {
            kind: LookupErrorKind.KeyMissing,
            message: "The key does not exist in the requested section",
        };
    }

    pub static fn failedConversion(msg: []const u8): LookupError {
        return LookupError {
            kind: LookupErrorKind.FailedConversion,
            message: msg,
        };
    }

    pub static fn invalidKey(msg: []const u8): LookupError {
        return LookupError {
            kind: LookupErrorKind.InvalidKey,
            message: msg,
        };
    }

    pub static fn invalidSectionName(): LookupError {
        return LookupError {
            kind: LookupErrorKind.InvalidSectionName,
            message: "section names can only be ascii, '-'",
        };
    }

    pub static fn invalidSubsectionName(): LookupError {
        return LookupError {
            kind: LookupErrorKind.InvalidSubsectionName,
            message: "sub-section names must not contain newlines or null bytes",
        };
    }

    pub static fn invalidValueName(): LookupError {
        return LookupError {
            kind: LookupErrorKind.InvalidValueName,
            message: "Valid value names consist of alphanumeric characters or dashes, starting with an alphabetic character.",
        };
    }

    pub static fn spanOverflow(): LookupError {
        return LookupError {
            kind: LookupErrorKind.SpanOverflow,
            message: "configuration data exceeds the supported span size of 4294967295 bytes",
        };
    }

    pub static fn parseError(msg: []const u8, line: usize): LookupError {
        return LookupError {
            kind: LookupErrorKind.ParseError,
            message: msg,
            line_number: line,
        };
    }

    pub static fn ioError(msg: []const u8): LookupError {
        return LookupError {
            kind: LookupErrorKind.IoError,
            message: msg,
        };
    }

    pub static fn includeMaxDepthExceeded(): LookupError {
        return LookupError {
            kind: LookupErrorKind.IncludeMaxDepthExceeded,
            message: "The maximum allowed length of the file include chain built by following nested resolve_includes is exceeded",
        };
    }

    pub static fn interpolationFailed(msg: []const u8): LookupError {
        return LookupError {
            kind: LookupErrorKind.InterpolationFailed,
            message: msg,
        };
    }

    pub static fn missingConfigPath(): LookupError {
        return LookupError {
            kind: LookupErrorKind.MissingConfigPath,
            message: "Include paths from environment variables must not be relative as no config file path exists as root",
        };
    }

    pub static fn missingGitDir(): LookupError {
        return LookupError {
            kind: LookupErrorKind.MissingGitDir,
            message: "The git directory must be provided to support `gitdir:` conditional includes",
        };
    }

    pub static fn outOfMemory(): LookupError {
        return LookupError {
            kind: LookupErrorKind.OutOfMemory,
            message: "out of memory",
        };
    }

    pub fn isOk(): bool {
        return _.kind == LookupErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != LookupErrorKind.None;
    }

    pub fn isNotFound(): bool {
        return _.kind == LookupErrorKind.SectionMissing ||
            _.kind == LookupErrorKind.SubsectionMissing ||
            _.kind == LookupErrorKind.KeyMissing;
    }

    pub fn isValidation(): bool {
        return _.kind == LookupErrorKind.InvalidKey ||
            _.kind == LookupErrorKind.InvalidSectionName ||
            _.kind == LookupErrorKind.InvalidSubsectionName ||
            _.kind == LookupErrorKind.InvalidValueName ||
            _.kind == LookupErrorKind.SpanOverflow ||
            _.kind == LookupErrorKind.ParseError ||
            _.kind == LookupErrorKind.IncludeMaxDepthExceeded;
    }
}

/// Additional metadata about the origin of a configuration section or `File`.
pub struct Metadata {
    /// The file path of the source, if known (owned if `path_owned` is true).
    pub path: ([]const u8)? = null;
    /// Whether `path` was heap-allocated and should be freed on `deinit()`.
    pub path_owned: bool = false;
    /// Where the section is coming from.
    pub source: Source = Source.Api;
    /// Levels of indirection of the file: 0 = directly loaded, 1 = `include.path` of level 0, etc.
    pub level: u8 = 0;
    /// The trust level associated with this section.
    pub trust: Trust = Trust.Full;

    /// Return metadata indicating the source of a `File` is from an API user.
    pub static fn api(): Metadata {
        return Metadata {
            path: null,
            path_owned: false,
            source: Source.Api,
            level: 0,
            trust: Trust.Full,
        };
    }

    /// Return default metadata (identical to `Metadata.api()`).
    pub static fn defaultMeta(): Metadata {
        return Metadata.api();
    }

    /// Return metadata for a given `source` with `Trust.Full` and `level = 0`.
    pub static fn fromSource(source: Source): Metadata {
        return Metadata {
            path: null,
            path_owned: false,
            source: source,
            level: 0,
            trust: Trust.Full,
        };
    }

    /// Return metadata derived from `path` at `source`, inspecting file ownership to derive trust.
    pub static fn tryFromPath(alloc: std.mem.Allocator, path: []const u8, source: Source): MetadataResult {
        const trust_res = Trust.fromPathOwnership(path);
        if (!trust_res.ok) {
            return MetadataResult {
                err: LookupError.ioError("The configuration file could not be inspected"),
            };
        }
        const owned = unsafe { alloc.dupe(u8, path) } catch {
            return MetadataResult { err: LookupError.outOfMemory() };
        };
        return MetadataResult {
            value: Metadata {
                path: owned,
                path_owned: true,
                source: source,
                level: 0,
                trust: trust_res.value,
            },
        };
    }

    /// Return a copy of this metadata with its `trust` updated.
    pub fn withTrust(trust: Trust): Metadata {
        return Metadata {
            path: _.path,
            path_owned: false,
            source: _.source,
            level: _.level,
            trust: trust,
        };
    }

    /// Return a copy of this metadata with `path` set to a borrowed slice.
    pub fn atBorrowed(path: []const u8): Metadata {
        return Metadata {
            path: path,
            path_owned: false,
            source: _.source,
            level: _.level,
            trust: _.trust,
        };
    }

    /// Return a copy of this metadata with `path` cloned using `alloc`.
    pub fn atOwned(alloc: std.mem.Allocator, path: []const u8): Metadata? {
        const owned = unsafe { alloc.dupe(u8, path) } catch return null;
        return Metadata {
            path: owned,
            path_owned: true,
            source: _.source,
            level: _.level,
            trust: _.trust,
        };
    }

    /// Deep-clone this `Metadata` so its owned path is independent.
    pub fn clone(alloc: std.mem.Allocator): Metadata? {
        if (p := _.path) {
            const owned = unsafe { alloc.dupe(u8, p) } catch return null;
            return Metadata {
                path: owned,
                path_owned: true,
                source: _.source,
                level: _.level,
                trust: _.trust,
            };
        }
        return Metadata {
            path: null,
            path_owned: false,
            source: _.source,
            level: _.level,
            trust: _.trust,
        };
    }

    /// Release any heap-allocated path owned by this `Metadata`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path_owned) {
            if (p := _.path) {
                unsafe { alloc.free(p); }
            }
        }
        _.path = null;
        _.path_owned = false;
    }

    /// Return true if two `Metadata` values are equal.
    pub fn eql(other: Metadata): bool {
        if (_.source != other.source || _.level != other.level || _.trust != other.trust) {
            return false;
        }
        if (a := _.path) {
            if (b := other.path) {
                return strEq(a, b);
            }
            return false;
        }
        return other.path == null;
    }
}

/// Result wrapper for `Metadata.tryFromPath`.
pub struct MetadataResult {
    pub value: Metadata = Metadata.api(),
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Filter callback signature for filtering sections by their `Metadata`.
pub type MetadataFilterFn = *const fn (*const Metadata) bool;

/// Default filter that accepts all sections regardless of metadata.
pub fn acceptAllMeta(meta: *const Metadata): bool {
    * = meta;
    return true;
}

/// Filter that accepts only sections with `Trust.Full`.
pub fn acceptFullTrustMeta(meta: *const Metadata): bool {
    return meta.trust == Trust.Full;
}

/// Strongly typed index into a section event buffer.
pub struct Index {
    pub value: usize = 0;

    pub static fn init(v: usize): Index {
        return Index { value: v };
    }

    pub fn add(size: Size): Index {
        return Index { value: _.value + size.value };
    }
}

/// Strongly typed event-slice size.
pub struct Size {
    pub value: usize = 0;

    pub static fn init(v: usize): Size {
        return Size { value: v };
    }

    pub fn addAssign(*_, rhs: usize) {
        _.value += rhs;
    }
}

/// Monotonically increasing unique identifier for a section within a `File`.
///
/// IDs are guaranteed unique within a `File` and stable across deletions/insertions,
/// though they do not imply output ordering.
pub struct SectionId {
    pub id: usize = std.math.maxInt(usize);

    pub static fn init(v: usize): SectionId {
        return SectionId { id: v };
    }

    pub static fn invalid(): SectionId {
        return SectionId { id: std.math.maxInt(usize) };
    }

    pub fn isValid(): bool {
        return _.id != std.math.maxInt(usize);
    }

    pub fn eql(other: SectionId): bool {
        return _.id == other.id;
    }

    pub fn cmp(other: SectionId): i8 {
        if (_.id < other.id) return -1;
        if (_.id > other.id) return 1;
        return 0;
    }
}

/// Allocator-backed RAII list wrapping `ManagedVec<T>` with `.items` and `.deinit(alloc)` compatibility.
pub struct OwnedList<T> {
    pub inner: ManagedVec<T> = ManagedVec<T>.init(std.heap.page_allocator),
    pub items: []T = &.{},

    pub static fn init(alloc: std.mem.Allocator): OwnedList<T> {
        return OwnedList<T>{
            inner: ManagedVec<T>.init(alloc),
            items: &.{},
        };
    }

    pub fn push(*_, item: T): bool {
        _.inner.push(item) catch return false;
        _.items = _.inner.items;
        return true;
    }

    pub fn appendSlice(*_, data: []const T): bool {
        _.inner.appendSlice(data) catch return false;
        _.items = _.inner.items;
        return true;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.inner.deinit();
        _.items = &.{};
    }
}
