// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Configuration tree schema, key metadata, validation rules, typed decoders, and section descriptors.
// Ported from `src/config/tree/mod.rs`, `src/config/tree/traits.rs`, and `src/config/tree/keys.rs`.

const std = @import("std");
import { Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    ByteBuf,
    dupBytes,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";

// ---------------------------------------------------------------------------
// Subsection Requirement, Link, Note
// ---------------------------------------------------------------------------

pub enum SubSectionRequirementKind {
    /// Subsections must not be used; key lives directly below section.
    Never,
    /// Subsections may or may not be used.
    Optional,
    /// Subsections are required and parameterized by `param_name`.
    Parameter,
}

pub struct SubSectionRequirement {
    pub kind: SubSectionRequirementKind,
    pub param_name: []const u8,

    pub static fn never() -> SubSectionRequirement {
        return SubSectionRequirement{ kind: SubSectionRequirementKind.Never, param_name: "" };
    }

    pub static fn optional() -> SubSectionRequirement {
        return SubSectionRequirement{ kind: SubSectionRequirementKind.Optional, param_name: "" };
    }

    pub static fn parameter(name: []const u8) -> SubSectionRequirement {
        return SubSectionRequirement{ kind: SubSectionRequirementKind.Parameter, param_name: name };
    }

    pub fn isNever() -> bool {
        return _.kind == SubSectionRequirementKind.Never;
    }

    pub fn isParameter() -> bool {
        return _.kind == SubSectionRequirementKind.Parameter;
    }
}

pub enum LinkKind {
    None,
    /// Environment variable overrides this configuration key.
    EnvironmentOverride,
    /// Another config key serves as fallback when this key is unset.
    FallbackKey,
}

pub struct Link {
    pub kind: LinkKind,
    pub target: []const u8,

    pub static fn none() -> Link {
        return Link{ kind: LinkKind.None, target: "" };
    }

    pub static fn envOverride(var_name: []const u8) -> Link {
        return Link{ kind: LinkKind.EnvironmentOverride, target: var_name };
    }

    pub static fn fallbackKey(key_name: []const u8) -> Link {
        return Link{ kind: LinkKind.FallbackKey, target: key_name };
    }

    pub fn envVarName() -> ([]const u8)? {
        if (_.kind == LinkKind.EnvironmentOverride) return _.target;
        return null;
    }

    pub fn fallbackName() -> ([]const u8)? {
        if (_.kind == LinkKind.FallbackKey) return _.target;
        return null;
    }
}

pub enum NoteKind {
    None,
    /// Informative documentation note for users.
    Informative,
    /// Explains how gix intentionally deviates from upstream git behavior.
    Deviation,
}

pub struct Note {
    pub kind: NoteKind,
    pub text: []const u8,

    pub static fn none() -> Note {
        return Note{ kind: NoteKind.None, text: "" };
    }

    pub static fn informative(text: []const u8) -> Note {
        return Note{ kind: NoteKind.Informative, text: text };
    }

    pub static fn deviation(text: []const u8) -> Note {
        return Note{ kind: NoteKind.Deviation, text: text };
    }

    pub fn hasNote() -> bool {
        return _.kind != NoteKind.None;
    }
}

// ---------------------------------------------------------------------------
// Value Validator Kinds
// ---------------------------------------------------------------------------

pub enum ValueKind {
    Any,
    String,
    NonEmptyString,
    Boolean,
    Integer,
    UnsignedInteger,
    Path,
    Program,
    Color,
    DurationSeconds,
    DurationMillis,
    Time,
    Url,
    RefSpec,
    ObjectHash,
    Abbrev,
    Disambiguate,
    AutoCrlf,
    Eol,
    CheckStat,
    DiffAlgorithm,
    DiffRenames,
    MergeConflictStyle,
    LogAllRefUpdates,
    ProtocolVersion,
    SshVariant,
    SslVersion,
    ProxyAuthMethod,
    SharedRepository,
    FsyncMethod,
    UntrackedFiles,
    IgnoreSubmodules,
    TagOpt,
    PushDefault,
    GpgFormat,
    TrustMode,
}

// ---------------------------------------------------------------------------
// Parsed Typed Config Values
// ---------------------------------------------------------------------------

pub enum AutoCrlf {
    False,
    True,
    Input,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .False => "false",
            .True => "true",
            .Input => "input",
        };
    }
}

pub enum Eol {
    Native,
    Lf,
    CrLf,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Native => "native",
            .Lf => "lf",
            .CrLf => "crlf",
        };
    }
}

pub enum CheckStat {
    Default,
    Minimal,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Default => "default",
            .Minimal => "minimal",
        };
    }
}

pub enum DisambiguateKind {
    None,
    Commit,
    Committish,
    Tree,
    Treeish,
    Blob,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .None => "none",
            .Commit => "commit",
            .Committish => "committish",
            .Tree => "tree",
            .Treeish => "treeish",
            .Blob => "blob",
        };
    }
}

pub enum DiffAlgorithm {
    Myers,
    Minimal,
    Patience,
    Histogram,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Myers => "myers",
            .Minimal => "minimal",
            .Patience => "patience",
            .Histogram => "histogram",
        };
    }
}

pub enum DiffRenames {
    False,
    True,
    Copies,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .False => "false",
            .True => "true",
            .Copies => "copies",
        };
    }
}

pub enum MergeConflictStyle {
    Merge,
    Diff3,
    ZDiff3,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Merge => "merge",
            .Diff3 => "diff3",
            .ZDiff3 => "zdiff3",
        };
    }
}

pub enum LogAllRefUpdates {
    False,
    True,
    Always,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .False => "false",
            .True => "true",
            .Always => "always",
        };
    }
}

pub enum ProtocolVersion {
    V0,
    V1,
    V2,

    pub fn asU8() -> u8 {
        return switch (_) {
            .V0 => 0,
            .V1 => 1,
            .V2 => 2,
        };
    }
}

pub enum SshVariant {
    Auto,
    Ssh,
    Plink,
    Putty,
    TortoisePlink,
    Simple,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Auto => "auto",
            .Ssh => "ssh",
            .Plink => "plink",
            .Putty => "putty",
            .TortoisePlink => "tortoiseplink",
            .Simple => "simple",
        };
    }
}

pub enum SslVersion {
    Default,
    SslV2,
    SslV3,
    TlsV1,
    TlsV1_0,
    TlsV1_1,
    TlsV1_2,
    TlsV1_3,
}

pub enum ProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm,
}

pub enum PushDefault {
    Nothing,
    Current,
    Upstream,
    Tracking,
    Simple,
    Matching,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Nothing => "nothing",
            .Current => "current",
            .Upstream => "upstream",
            .Tracking => "tracking",
            .Simple => "simple",
            .Matching => "matching",
        };
    }
}

pub enum GpgFormat {
    OpenPgp,
    X509,
    Ssh,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .OpenPgp => "openpgp",
            .X509 => "x509",
            .Ssh => "ssh",
        };
    }
}

pub enum UntrackedFilesMode {
    No,
    Normal,
    All,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .No => "no",
            .Normal => "normal",
            .All => "all",
        };
    }
}

pub enum IgnoreSubmodulesMode {
    None,
    Untracked,
    Dirty,
    All,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .None => "none",
            .Untracked => "untracked",
            .Dirty => "dirty",
            .All => "all",
        };
    }
}

pub enum TagOpt {
    Auto,
    Tags,
    NoTags,
}

pub struct AbbrevValue {
    pub is_auto: bool,
    pub is_no: bool,
    pub len: usize?,

    pub static fn auto() -> AbbrevValue {
        return AbbrevValue{ is_auto: true, is_no: false, len: null };
    }

    pub static fn none() -> AbbrevValue {
        return AbbrevValue{ is_auto: false, is_no: true, len: null };
    }

    pub static fn fixed(len: usize) -> AbbrevValue {
        return AbbrevValue{ is_auto: false, is_no: false, len: len };
    }
}

// ---------------------------------------------------------------------------
// Core Value Parsers (Git config semantics including k/m/g suffixes)
// ---------------------------------------------------------------------------

pub fn parseConfigBool(raw: []const u8) -> bool? {
    const s = trimAsciiWhitespace(raw);
    if (s.len == 0) return false;
    if (eqIgnoreAsciiCase(s, "true") or
        eqIgnoreAsciiCase(s, "yes") or
        eqIgnoreAsciiCase(s, "on") or
        eqIgnoreAsciiCase(s, "1"))
    {
        return true;
    }
    if (eqIgnoreAsciiCase(s, "false") or
        eqIgnoreAsciiCase(s, "no") or
        eqIgnoreAsciiCase(s, "off") or
        eqIgnoreAsciiCase(s, "0"))
    {
        return false;
    }
    // Non-zero integers are also truthy in git-config
    if (v := std.fmt.parseInt(i64, s, 10) catch null) {
        return v != 0;
    }
    return null;
}

pub fn parseConfigInt(raw: []const u8) -> i64? {
    const s = trimAsciiWhitespace(raw);
    if (s.len == 0) return null;
    let multiplier: i64 = 1;
    let digits = s;
    const last = s[s.len - 1];
    if (last == 'k' or last == 'K') {
        multiplier = 1024;
        digits = s[0 .. s.len - 1];
    } else if (last == 'm' or last == 'M') {
        multiplier = 1024 * 1024;
        digits = s[0 .. s.len - 1];
    } else if (last == 'g' or last == 'G') {
        multiplier = 1024 * 1024 * 1024;
        digits = s[0 .. s.len - 1];
    }
    if (digits.len == 0) return null;
    let base: u8 = 10;
    let num_str = digits;
    let negative = false;
    if (num_str[0] == '-') {
        negative = true;
        num_str = num_str[1..];
    } else if (num_str[0] == '+') {
        num_str = num_str[1..];
    }
    if (num_str.len >= 2 and num_str[0] == '0' and (num_str[1] == 'x' or num_str[1] == 'X')) {
        base = 16;
        num_str = num_str[2..];
    }
    const unsigned_val = std.fmt.parseInt(i64, num_str, base) catch return null;
    const signed_val = if (negative) -unsigned_val else unsigned_val;
    return std.math.mul(i64, signed_val, multiplier) catch null;
}

pub fn parseConfigUint(raw: []const u8) -> u64? {
    const v = parseConfigInt(raw) orelse return null;
    if (v < 0) return null;
    return @intCast(v);
}

pub fn parseObjectHash(raw: []const u8) -> HashKind? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "sha1")) return HashKind.Sha1;
    if (eqIgnoreAsciiCase(s, "sha256")) return HashKind.Sha256;
    return null;
}

pub fn parseAbbrev(raw: []const u8, hash_kind: HashKind) -> AbbrevValue? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "auto") or eqIgnoreAsciiCase(s, "default")) {
        return AbbrevValue.auto();
    }
    if (eqIgnoreAsciiCase(s, "no") or eqIgnoreAsciiCase(s, "false")) {
        return AbbrevValue.none();
    }
    const max_len: usize = if (hash_kind == HashKind.Sha256) 64 else 40;
    if (n := parseConfigUint(s)) {
        const len: usize = @intCast(n);
        if (len >= 4 and len <= max_len) {
            return AbbrevValue.fixed(len);
        }
    }
    return null;
}

pub fn parseDisambiguate(raw: []const u8) -> DisambiguateKind? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "none")) return DisambiguateKind.None;
    if (eqIgnoreAsciiCase(s, "commit")) return DisambiguateKind.Commit;
    if (eqIgnoreAsciiCase(s, "committish")) return DisambiguateKind.Committish;
    if (eqIgnoreAsciiCase(s, "tree")) return DisambiguateKind.Tree;
    if (eqIgnoreAsciiCase(s, "treeish")) return DisambiguateKind.Treeish;
    if (eqIgnoreAsciiCase(s, "blob")) return DisambiguateKind.Blob;
    return null;
}

pub fn parseAutoCrlf(raw: []const u8) -> AutoCrlf? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "input")) return AutoCrlf.Input;
    if (b := parseConfigBool(s)) {
        return if (b) AutoCrlf.True else AutoCrlf.False;
    }
    return null;
}

pub fn parseEol(raw: []const u8) -> Eol? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "native")) return Eol.Native;
    if (eqIgnoreAsciiCase(s, "lf")) return Eol.Lf;
    if (eqIgnoreAsciiCase(s, "crlf")) return Eol.CrLf;
    return null;
}

pub fn parseCheckStat(raw: []const u8) -> CheckStat? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "default")) return CheckStat.Default;
    if (eqIgnoreAsciiCase(s, "minimal")) return CheckStat.Minimal;
    return null;
}

pub fn parseDiffAlgorithm(raw: []const u8) -> DiffAlgorithm? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "default") or eqIgnoreAsciiCase(s, "myers")) return DiffAlgorithm.Myers;
    if (eqIgnoreAsciiCase(s, "minimal")) return DiffAlgorithm.Minimal;
    if (eqIgnoreAsciiCase(s, "patience")) return DiffAlgorithm.Patience;
    if (eqIgnoreAsciiCase(s, "histogram")) return DiffAlgorithm.Histogram;
    return null;
}

pub fn parseDiffRenames(raw: []const u8) -> DiffRenames? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "copies") or eqIgnoreAsciiCase(s, "copy")) return DiffRenames.Copies;
    if (b := parseConfigBool(s)) {
        return if (b) DiffRenames.True else DiffRenames.False;
    }
    return null;
}

pub fn parseMergeConflictStyle(raw: []const u8) -> MergeConflictStyle? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "merge")) return MergeConflictStyle.Merge;
    if (eqIgnoreAsciiCase(s, "diff3")) return MergeConflictStyle.Diff3;
    if (eqIgnoreAsciiCase(s, "zdiff3")) return MergeConflictStyle.ZDiff3;
    return null;
}

pub fn parseLogAllRefUpdates(raw: []const u8) -> LogAllRefUpdates? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "always")) return LogAllRefUpdates.Always;
    if (b := parseConfigBool(s)) {
        return if (b) LogAllRefUpdates.True else LogAllRefUpdates.False;
    }
    return null;
}

pub fn parseProtocolVersion(raw: []const u8) -> ProtocolVersion? {
    const s = trimAsciiWhitespace(raw);
    if (eqBytes(s, "0")) return ProtocolVersion.V0;
    if (eqBytes(s, "1")) return ProtocolVersion.V1;
    if (eqBytes(s, "2")) return ProtocolVersion.V2;
    return null;
}

pub fn parseSshVariant(raw: []const u8) -> SshVariant? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "auto")) return SshVariant.Auto;
    if (eqIgnoreAsciiCase(s, "ssh")) return SshVariant.Ssh;
    if (eqIgnoreAsciiCase(s, "plink")) return SshVariant.Plink;
    if (eqIgnoreAsciiCase(s, "putty")) return SshVariant.Putty;
    if (eqIgnoreAsciiCase(s, "tortoiseplink")) return SshVariant.TortoisePlink;
    if (eqIgnoreAsciiCase(s, "simple")) return SshVariant.Simple;
    return null;
}

pub fn parseSslVersion(raw: []const u8) -> SslVersion? {
    const s = trimAsciiWhitespace(raw);
    if (s.len == 0 or eqIgnoreAsciiCase(s, "default")) return SslVersion.Default;
    if (eqIgnoreAsciiCase(s, "sslv2")) return SslVersion.SslV2;
    if (eqIgnoreAsciiCase(s, "sslv3")) return SslVersion.SslV3;
    if (eqIgnoreAsciiCase(s, "tlsv1")) return SslVersion.TlsV1;
    if (eqIgnoreAsciiCase(s, "tlsv1.0")) return SslVersion.TlsV1_0;
    if (eqIgnoreAsciiCase(s, "tlsv1.1")) return SslVersion.TlsV1_1;
    if (eqIgnoreAsciiCase(s, "tlsv1.2")) return SslVersion.TlsV1_2;
    if (eqIgnoreAsciiCase(s, "tlsv1.3")) return SslVersion.TlsV1_3;
    return null;
}

pub fn parseProxyAuthMethod(raw: []const u8) -> ProxyAuthMethod? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "anyauth")) return ProxyAuthMethod.AnyAuth;
    if (eqIgnoreAsciiCase(s, "basic")) return ProxyAuthMethod.Basic;
    if (eqIgnoreAsciiCase(s, "digest")) return ProxyAuthMethod.Digest;
    if (eqIgnoreAsciiCase(s, "negotiate")) return ProxyAuthMethod.Negotiate;
    if (eqIgnoreAsciiCase(s, "ntlm")) return ProxyAuthMethod.Ntlm;
    return null;
}

pub fn parsePushDefault(raw: []const u8) -> PushDefault? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "nothing")) return PushDefault.Nothing;
    if (eqIgnoreAsciiCase(s, "current")) return PushDefault.Current;
    if (eqIgnoreAsciiCase(s, "upstream")) return PushDefault.Upstream;
    if (eqIgnoreAsciiCase(s, "tracking")) return PushDefault.Tracking;
    if (eqIgnoreAsciiCase(s, "simple")) return PushDefault.Simple;
    if (eqIgnoreAsciiCase(s, "matching")) return PushDefault.Matching;
    return null;
}

pub fn parseGpgFormat(raw: []const u8) -> GpgFormat? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "openpgp")) return GpgFormat.OpenPgp;
    if (eqIgnoreAsciiCase(s, "x509")) return GpgFormat.X509;
    if (eqIgnoreAsciiCase(s, "ssh")) return GpgFormat.Ssh;
    return null;
}

pub fn parseUntrackedFilesMode(raw: []const u8) -> UntrackedFilesMode? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "no")) return UntrackedFilesMode.No;
    if (eqIgnoreAsciiCase(s, "normal")) return UntrackedFilesMode.Normal;
    if (eqIgnoreAsciiCase(s, "all")) return UntrackedFilesMode.All;
    return null;
}

pub fn parseIgnoreSubmodulesMode(raw: []const u8) -> IgnoreSubmodulesMode? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "none")) return IgnoreSubmodulesMode.None;
    if (eqIgnoreAsciiCase(s, "untracked")) return IgnoreSubmodulesMode.Untracked;
    if (eqIgnoreAsciiCase(s, "dirty")) return IgnoreSubmodulesMode.Dirty;
    if (eqIgnoreAsciiCase(s, "all")) return IgnoreSubmodulesMode.All;
    return null;
}

pub fn parseTagOpt(raw: []const u8) -> TagOpt? {
    const s = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(s, "--tags")) return TagOpt.Tags;
    if (eqIgnoreAsciiCase(s, "--no-tags")) return TagOpt.NoTags;
    if (s.len == 0 or eqIgnoreAsciiCase(s, "auto")) return TagOpt.Auto;
    return null;
}

// ---------------------------------------------------------------------------
// Key Descriptor (mirrors `gix::config::tree::Key` trait + typed keys)
// ---------------------------------------------------------------------------

pub struct KeySpec {
    pub section_name: []const u8,
    pub parent_section: ([]const u8)?,
    pub name: []const u8,
    pub value_kind: ValueKind,
    pub subsection: SubSectionRequirement,
    pub link: Link,
    pub default_val: ([]const u8)?,
    pub note: Note,

    pub static fn make(
        section_name: []const u8,
        name: []const u8,
        value_kind: ValueKind,
    ) -> KeySpec {
        return KeySpec{
            section_name: section_name,
            parent_section: null,
            name: name,
            value_kind: value_kind,
            subsection: SubSectionRequirement.never(),
            link: Link.none(),
            default_val: null,
            note: Note.none(),
        };
    }

    pub static fn withParent(
        parent_section: []const u8,
        section_name: []const u8,
        name: []const u8,
        value_kind: ValueKind,
    ) -> KeySpec {
        return KeySpec{
            section_name: section_name,
            parent_section: parent_section,
            name: name,
            value_kind: value_kind,
            subsection: SubSectionRequirement.never(),
            link: Link.none(),
            default_val: null,
            note: Note.none(),
        };
    }

    pub fn withSubsection(req: SubSectionRequirement) -> KeySpec {
        let out = _.*;
        out.subsection = req;
        return out;
    }

    pub fn withEnvOverride(var_name: []const u8) -> KeySpec {
        let out = _.*;
        out.link = Link.envOverride(var_name);
        return out;
    }

    pub fn withFallback(key_name: []const u8) -> KeySpec {
        let out = _.*;
        out.link = Link.fallbackKey(key_name);
        return out;
    }

    pub fn withDefault(val: []const u8) -> KeySpec {
        let out = _.*;
        out.default_val = val;
        return out;
    }

    pub fn withNote(text: []const u8) -> KeySpec {
        let out = _.*;
        out.note = Note.informative(text);
        return out;
    }

    pub fn withDeviation(text: []const u8) -> KeySpec {
        let out = _.*;
        out.note = Note.deviation(text);
        return out;
    }

    pub fn environmentOverride() -> ([]const u8)? {
        return _.link.envVarName();
    }

    pub fn defaultValue() -> ([]const u8)? {
        return _.default_val;
    }

    /// Format the logical name, e.g. `core.bare` or `remote.<name>.url` or `gitoxide.author.name`.
    pub fn logicalName(allocator: std.mem.Allocator) -> ([]u8)? {
        let buf = ByteBuf.empty();
        if (p := _.parent_section) {
            if (!buf.appendSlice(allocator, p)) { buf.deinit(allocator); return null; }
            if (!buf.append(allocator, '.')) { buf.deinit(allocator); return null; }
        }
        if (!buf.appendSlice(allocator, _.section_name)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '.')) { buf.deinit(allocator); return null; }
        if (_.subsection.kind == SubSectionRequirementKind.Parameter) {
            if (!buf.append(allocator, '<')) { buf.deinit(allocator); return null; }
            if (!buf.appendSlice(allocator, _.subsection.param_name)) { buf.deinit(allocator); return null; }
            if (!buf.appendSlice(allocator, ">.")) { buf.deinit(allocator); return null; }
        }
        if (!buf.appendSlice(allocator, _.name)) { buf.deinit(allocator); return null; }
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }

    /// Format the full config key name with an optional concrete subsection parameter.
    pub fn fullName(allocator: std.mem.Allocator, subsection_val: ([]const u8)?) -> ([]u8)? {
        if (_.subsection.kind == SubSectionRequirementKind.Never and subsection_val != null) {
            return null;
        }
        if (_.subsection.kind == SubSectionRequirementKind.Parameter and subsection_val == null) {
            return null;
        }
        let buf = ByteBuf.empty();
        if (p := _.parent_section) {
            if (!buf.appendSlice(allocator, p)) { buf.deinit(allocator); return null; }
            if (!buf.append(allocator, '.')) { buf.deinit(allocator); return null; }
        }
        if (!buf.appendSlice(allocator, _.section_name)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '.')) { buf.deinit(allocator); return null; }
        if (sub := subsection_val) {
            if (!buf.appendSlice(allocator, sub)) { buf.deinit(allocator); return null; }
            if (!buf.append(allocator, '.')) { buf.deinit(allocator); return null; }
        }
        if (!buf.appendSlice(allocator, _.name)) { buf.deinit(allocator); return null; }
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }

    /// Format `key=value` assignment string suitable for `config_overrides`.
    pub fn enrichedAssignment(
        allocator: std.mem.Allocator,
        subsection_val: ([]const u8)?,
        value: []const u8,
    ) -> ([]u8)? {
        const key_name = _.fullName(allocator, subsection_val) orelse return null;
        defer { unsafe { allocator.free(key_name); } }
        let buf = ByteBuf.empty();
        if (!buf.appendSlice(allocator, key_name)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '=')) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, value)) { buf.deinit(allocator); return null; }
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }

    /// Validate a raw config value according to this key's `value_kind`.
    pub fn validate(raw: []const u8) -> GixError {
        return validateByKind(_.value_kind, raw, _.name);
    }
}

pub fn validateByKind(kind: ValueKind, raw: []const u8, key_name: []const u8) -> GixError {
    switch (kind) {
        .Any, .String, .Path, .Program, .Color, .Time, .Url, .RefSpec, .SharedRepository, .FsyncMethod, .TrustMode => {
            return GixError.ok();
        },
        .NonEmptyString => {
            if (trimAsciiWhitespace(raw).len == 0) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "config value must not be empty", key_name);
            }
            return GixError.ok();
        },
        .Boolean => {
            if (parseConfigBool(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid boolean config value", key_name);
            }
            return GixError.ok();
        },
        .Integer => {
            if (parseConfigInt(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid integer config value", key_name);
            }
            return GixError.ok();
        },
        .UnsignedInteger, .DurationSeconds, .DurationMillis => {
            if (parseConfigUint(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid unsigned integer config value", key_name);
            }
            return GixError.ok();
        },
        .ObjectHash => {
            if (parseObjectHash(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid objectFormat (expected sha1 or sha256)", key_name);
            }
            return GixError.ok();
        },
        .Abbrev => {
            if (parseAbbrev(raw, HashKind.Sha256) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.abbrev value", key_name);
            }
            return GixError.ok();
        },
        .Disambiguate => {
            if (parseDisambiguate(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.disambiguate value", key_name);
            }
            return GixError.ok();
        },
        .AutoCrlf => {
            if (parseAutoCrlf(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.autocrlf value", key_name);
            }
            return GixError.ok();
        },
        .Eol => {
            if (parseEol(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.eol value", key_name);
            }
            return GixError.ok();
        },
        .CheckStat => {
            if (parseCheckStat(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.checkStat value", key_name);
            }
            return GixError.ok();
        },
        .DiffAlgorithm => {
            if (parseDiffAlgorithm(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid diff.algorithm value", key_name);
            }
            return GixError.ok();
        },
        .DiffRenames => {
            if (parseDiffRenames(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid diff.renames value", key_name);
            }
            return GixError.ok();
        },
        .MergeConflictStyle => {
            if (parseMergeConflictStyle(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid merge.conflictStyle value", key_name);
            }
            return GixError.ok();
        },
        .LogAllRefUpdates => {
            if (parseLogAllRefUpdates(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.logAllRefUpdates value", key_name);
            }
            return GixError.ok();
        },
        .ProtocolVersion => {
            if (parseProtocolVersion(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid protocol.version value", key_name);
            }
            return GixError.ok();
        },
        .SshVariant => {
            if (parseSshVariant(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid ssh.variant value", key_name);
            }
            return GixError.ok();
        },
        .SslVersion => {
            if (parseSslVersion(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.sslVersion value", key_name);
            }
            return GixError.ok();
        },
        .ProxyAuthMethod => {
            if (parseProxyAuthMethod(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.proxyAuthMethod value", key_name);
            }
            return GixError.ok();
        },
        .UntrackedFiles => {
            if (parseUntrackedFilesMode(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid status.showUntrackedFiles value", key_name);
            }
            return GixError.ok();
        },
        .IgnoreSubmodules => {
            if (parseIgnoreSubmodulesMode(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid ignoreSubmodules value", key_name);
            }
            return GixError.ok();
        },
        .TagOpt => {
            if (parseTagOpt(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid remote.<name>.tagOpt value", key_name);
            }
            return GixError.ok();
        },
        .PushDefault => {
            if (parsePushDefault(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid push.default value", key_name);
            }
            return GixError.ok();
        },
        .GpgFormat => {
            if (parseGpgFormat(raw) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid gpg.format value", key_name);
            }
            return GixError.ok();
        },
    }
}

// ---------------------------------------------------------------------------
// Section Descriptor
// ---------------------------------------------------------------------------

pub struct SectionInfo {
    pub name: []const u8,
    pub parent: ([]const u8)?,
    pub keys: []const KeySpec,
    pub sub_section_names: []const []const u8,

    pub fn findKey(key_name: []const u8) -> KeySpec? {
        for (k of _.keys) {
            if (eqIgnoreAsciiCase(k.name, key_name)) return k;
        }
        return null;
    }

    pub fn keyCount() -> usize {
        return _.keys.len;
    }

    pub fn hasSubSections() -> bool {
        return _.sub_section_names.len > 0;
    }
}
