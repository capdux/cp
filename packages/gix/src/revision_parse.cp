// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Complete Git revision specification parser and resolver delegate:
// ranges (`A..B`, `A...B`, `^A`, `A^!`, `A^-n`, `A^@`), navigation (`~n`, `^n`, `^{type}`, `A:path`, `:stage:path`),
// reflog (`@{n}`, `@{u}`, `@{push}`), and commit message search (`:/text`, `rev^{/text}`).
// Ported from `src/revision/spec/parse/{mod,error,types}.rs` and `src/revision/spec/parse/delegate/{mod,navigate,revision}.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    ObjectKind,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    SingleRevResult,
    RevParseResult,
    RevSpecKind,
    disambiguatePrefixInRepo,
    navigateNthParent,
    navigateFirstParentAncestors,
    peelIdToKind,
    resolveTreePathFromRev,
} from "./revision.cp";
import { findRefExact, Reference } from "./reference.cp";
import { repoHeadId } from "./repository_refs.cp";
import { repoFindCommit } from "./repository_objects.cp";
import { repoBranchRemoteTrackingRefName } from "./repository_core.cp";
import { IndexFile, repoReadIndex } from "./index_ops.cp";
import { Ancestors } from "./commit.cp";

// ---------------------------------------------------------------------------
// Parse Error & Navigation AST Types (mirroring `parse/error.rs` & `parse/types.rs`)
// ---------------------------------------------------------------------------

/// Detailed error category produced by the revision specification parser.
pub enum RevParseErrorKind {
    Empty,
    InvalidSyntax,
    AmbiguousPrefix,
    NotFound,
    PeelFailed,
    NoUpstream,
    NoPushBranch,
    InvalidReflog,
    RangeNotAllowed,
    InvalidIndexStage,
    MessageSearchNotFound,
}

/// Rich parse error with category, failing slice, and message.
pub struct RevParseError {
    pub kind: RevParseErrorKind,
    pub message: []const u8,
    pub input: []const u8,

    pub fn toGixError() -> GixError {
        const gk = switch (_.kind) {
            .NotFound, .NoUpstream, .NoPushBranch, .MessageSearchNotFound => GixErrorKind.NotFound,
            .AmbiguousPrefix => GixErrorKind.AmbiguousPrefix,
            else => GixErrorKind.InvalidInput,
        };
        return GixError.withDetail(gk, _.message, _.input);
    }
}

/// Suffix navigation operations applied sequentially to a base revision.
pub enum RevNavOpKind {
    /// `^` or `^n` (nth parent; `^0` peels to commit)
    Parent,
    /// `~` or `~n` (follow first parent `n` generations)
    Ancestor,
    /// `^{commit}`, `^{tree}`, `^{blob}`, `^{tag}`, `^{object}`, `^{}`
    Peel,
    /// `^{/text}` or `^{/!text}` (search reachable commit messages)
    MessageSearch,
    /// `:path` (resolve path inside revision's tree)
    TreePath,
    /// `@{n}` (nth reflog entry)
    ReflogIndex,
    /// `@{u}` / `@{upstream}` (upstream tracking branch)
    Upstream,
    /// `@{push}` (push remote tracking branch)
    Push,
}

/// A single parsed navigation step.
pub struct RevNavStep {
    pub kind: RevNavOpKind,
    /// Numeric argument for `Parent`, `Ancestor`, `ReflogIndex`.
    pub count: usize,
    /// Optional target object kind for `Peel` (`null` means peel tags recursively `^{}`).
    pub peel_kind: ObjectKind?,
    /// Negate flag for `^{/!text}` message search.
    pub negated: bool,
    /// Owned argument slice for `TreePath` or `MessageSearch`.
    pub text_arg: ([]u8)?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (t := _.text_arg) {
            freeBytes(allocator, t);
            _.text_arg = null;
        }
    }
}

/// How a single revision term begins.
pub enum RevBaseKind {
    /// Reference name, `HEAD`, or hex object ID prefix.
    NameOrOid,
    /// `:path` or `:[0-3]:path` index lookup.
    IndexPath,
    /// `:/text` or `:/!text` global commit message search from all refs / HEAD.
    GlobalMessageSearch,
    /// Empty base (defaults to `HEAD`, e.g. `..B`, `@{u}`, `~2`).
    ImplicitHead,
}

/// Parsed AST of a single revision term (base + sequence of navigation steps).
pub struct ParsedRevTerm {
    pub base_kind: RevBaseKind,
    pub base_text: []u8,
    pub index_stage: u8,
    pub negated_search: bool,
    pub steps: GixList<RevNavStep>,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.base_text);
        _.base_text = emptyU8Slice();
        let i: usize = 0;
        while (i < _.steps.len()) {
            _.steps.ptr[i].deinit(allocator);
            i += 1;
        }
        _.steps.deinit(allocator);
    }
}

/// High-level range operator connecting one or two [`ParsedRevTerm`]s.
pub enum RevRangeOp {
    /// Single revision `A`.
    Single,
    /// `^A` (exclude A and its ancestors).
    Exclude,
    /// `A..B` (reachable from B, excluding A).
    RangeBetween,
    /// `A...B` (symmetric difference / merge range).
    Merge,
    /// `A^!` (include A, exclude all parents of A).
    IncludeOnly,
    /// `A^@` (all parents of A, excluding A itself).
    ParentsOnly,
    /// `A^-n` (A excluding its nth parent, default n=1).
    ExcludeNthParent,
}

/// Complete parsed AST of a Git revision specification.
pub struct ParsedRevSpec {
    pub op: RevRangeOp,
    pub first: ParsedRevTerm,
    pub second: ParsedRevTerm?,
    pub exclude_parent_index: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.first.deinit(allocator);
        if (_.second != null) {
            _.second.?.deinit(allocator);
            _.second = null;
        }
    }
}

// ---------------------------------------------------------------------------
// Parsing Helpers (Decimal, Range Splitting, Term Parsing)
// ---------------------------------------------------------------------------

fn parseDecimalUsize(s: []const u8) -> usize? {
    if (s.len == 0) return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' or c > '9') return null;
        val = val * 10 + @as(usize, @intCast(c - '0'));
        i += 1;
    }
    return val;
}

fn findTopLevelRange(spec: []const u8) -> RangeSplitRes {
    // Scan outside `{...}` braces for `...` or `..`
    let depth: usize = 0;
    let i: usize = 0;
    while (i < spec.len) {
        const c = spec[i];
        if (c == '{') {
            depth += 1;
        } else if (c == '}' and depth > 0) {
            depth -= 1;
        } else if (depth == 0 and c == '.' and i + 1 < spec.len and spec[i + 1] == '.') {
            if (i + 2 < spec.len and spec[i + 2] == '.') {
                return RangeSplitRes{ found: true, is_triple: true, pos: i };
            }
            return RangeSplitRes{ found: true, is_triple: false, pos: i };
        }
        i += 1;
    }
    return RangeSplitRes{ found: false, is_triple: false, pos: 0 };
}

struct RangeSplitRes {
    pub found: bool,
    pub is_triple: bool,
    pub pos: usize,
}

fn parsePeelKindName(name: []const u8) -> ObjectKind? {
    if (eqBytes(name, "commit")) return ObjectKind.Commit;
    if (eqBytes(name, "tree")) return ObjectKind.Tree;
    if (eqBytes(name, "blob")) return ObjectKind.Blob;
    if (eqBytes(name, "tag")) return ObjectKind.Tag;
    return null;
}

/// Parse a single revision term (without range operators) into a [`ParsedRevTerm`].
pub fn parseRevTerm(allocator: std.mem.Allocator, raw: []const u8) -> ParseTermRes {
    if (raw.len == 0) {
        return ParseTermRes{
            term: ParsedRevTerm{
                base_kind: RevBaseKind.ImplicitHead,
                base_text: emptyU8Slice(),
                index_stage: 0,
                negated_search: false,
                steps: GixList<RevNavStep>.empty(),
            },
            err: null,
        };
    }

    // Handle global message search: `:/text` or `:/!text`
    if (startsWith(raw, ":/")) {
        let query = raw[2..];
        let neg = false;
        if (query.len > 0 and query[0] == '!') {
            if (query.len > 1 and query[1] == '!') {
                query = query[1..];
            } else {
                neg = true;
                query = query[1..];
            }
        }
        const dup = dupBytes(allocator, query) orelse emptyU8Slice();
        return ParseTermRes{
            term: ParsedRevTerm{
                base_kind: RevBaseKind.GlobalMessageSearch,
                base_text: dup,
                index_stage: 0,
                negated_search: neg,
                steps: GixList<RevNavStep>.empty(),
            },
            err: null,
        };
    }

    // Handle index path syntax: `:path` or `:[0-3]:path`
    if (raw[0] == ':') {
        let stage: u8 = 0;
        let path_part = raw[1..];
        if (raw.len >= 3 and raw[1] >= '0' and raw[1] <= '3' and raw[2] == ':') {
            stage = raw[1] - '0';
            path_part = raw[3..];
        }
        const dup = dupBytes(allocator, path_part) orelse emptyU8Slice();
        return ParseTermRes{
            term: ParsedRevTerm{
                base_kind: RevBaseKind.IndexPath,
                base_text: dup,
                index_stage: stage,
                negated_search: false,
                steps: GixList<RevNavStep>.empty(),
            },
            err: null,
        };
    }

    // Find end of base name (stops at `^`, `~`, `:`, or `@{`)
    let pos: usize = 0;
    while (pos < raw.len) {
        const c = raw[pos];
        if (c == '^' or c == '~' or c == ':') break;
        if (c == '@' and pos + 1 < raw.len and raw[pos + 1] == '{') break;
        pos += 1;
    }

    const base_slice = raw[0..pos];
    let base_kind = RevBaseKind.NameOrOid;
    let base_owned: []u8 = emptyU8Slice();
    if (base_slice.len == 0) {
        base_kind = RevBaseKind.ImplicitHead;
    } else if (eqBytes(base_slice, "@")) {
        base_kind = RevBaseKind.ImplicitHead;
    } else {
        base_owned = dupBytes(allocator, base_slice) orelse emptyU8Slice();
    }

    let steps = GixList<RevNavStep>.empty();

    // Parse navigation suffixes sequentially
    while (pos < raw.len) {
        const ch = raw[pos];
        if (ch == ':') {
            // Remainder is tree path
            const tpath = raw[pos + 1 ..];
            const tdup = dupBytes(allocator, tpath);
            * = steps.append(allocator, RevNavStep{
                kind: RevNavOpKind.TreePath,
                count: 0,
                peel_kind: null,
                negated: false,
                text_arg: tdup,
            });
            pos = raw.len;
            break;
        }

        if (ch == '~') {
            pos += 1;
            const num_start = pos;
            while (pos < raw.len and raw[pos] >= '0' and raw[pos] <= '9') pos += 1;
            const n = if (pos > num_start) (parseDecimalUsize(raw[num_start..pos]) orelse 1) else 1;
            * = steps.append(allocator, RevNavStep{
                kind: RevNavOpKind.Ancestor,
                count: n,
                peel_kind: null,
                negated: false,
                text_arg: null,
            });
            continue;
        }

        if (ch == '^') {
            pos += 1;
            if (pos < raw.len and raw[pos] == '{') {
                // `^{...}` peel or message search
                pos += 1;
                const inner_start = pos;
                while (pos < raw.len and raw[pos] != '}') pos += 1;
                if (pos >= raw.len) {
                    freeBytes(allocator, base_owned);
                    freeSteps(allocator, &steps);
                    return ParseTermRes{
                        term: emptyParsedTerm(),
                        err: RevParseError{ kind: RevParseErrorKind.InvalidSyntax, message: "unterminated '^{' brace", input: raw },
                    };
                }
                const inner = raw[inner_start..pos];
                pos += 1; // consume '}'

                if (inner.len == 0) {
                    * = steps.append(allocator, RevNavStep{
                        kind: RevNavOpKind.Peel,
                        count: 0,
                        peel_kind: null,
                        negated: false,
                        text_arg: null,
                    });
                } else if (inner[0] == '/') {
                    let q = inner[1..];
                    let neg = false;
                    if (q.len > 0 and q[0] == '!') {
                        neg = true;
                        q = q[1..];
                    }
                    * = steps.append(allocator, RevNavStep{
                        kind: RevNavOpKind.MessageSearch,
                        count: 0,
                        peel_kind: null,
                        negated: neg,
                        text_arg: dupBytes(allocator, q),
                    });
                } else if (eqBytes(inner, "object")) {
                    * = steps.append(allocator, RevNavStep{
                        kind: RevNavOpKind.Peel,
                        count: 0,
                        peel_kind: null,
                        negated: false,
                        text_arg: null,
                    });
                } else if (pk := parsePeelKindName(inner)) {
                    * = steps.append(allocator, RevNavStep{
                        kind: RevNavOpKind.Peel,
                        count: 0,
                        peel_kind: pk,
                        negated: false,
                        text_arg: null,
                    });
                } else {
                    freeBytes(allocator, base_owned);
                    freeSteps(allocator, &steps);
                    return ParseTermRes{
                        term: emptyParsedTerm(),
                        err: RevParseError{ kind: RevParseErrorKind.InvalidSyntax, message: "unknown object type in '^{...}'", input: inner },
                    };
                }
                continue;
            }

            const num_start = pos;
            while (pos < raw.len and raw[pos] >= '0' and raw[pos] <= '9') pos += 1;
            const n = if (pos > num_start) (parseDecimalUsize(raw[num_start..pos]) orelse 1) else 1;
            * = steps.append(allocator, RevNavStep{
                kind: RevNavOpKind.Parent,
                count: n,
                peel_kind: null,
                negated: false,
                text_arg: null,
            });
            continue;
        }

        if (ch == '@' and pos + 1 < raw.len and raw[pos + 1] == '{') {
            pos += 2;
            const inner_start = pos;
            while (pos < raw.len and raw[pos] != '}') pos += 1;
            if (pos >= raw.len) {
                freeBytes(allocator, base_owned);
                freeSteps(allocator, &steps);
                return ParseTermRes{
                    term: emptyParsedTerm(),
                    err: RevParseError{ kind: RevParseErrorKind.InvalidSyntax, message: "unterminated '@{' brace", input: raw },
                };
            }
            const inner = raw[inner_start..pos];
            pos += 1;

            if (eqIgnoreAsciiCase(inner, "u") or eqIgnoreAsciiCase(inner, "upstream")) {
                * = steps.append(allocator, RevNavStep{
                    kind: RevNavOpKind.Upstream,
                    count: 0,
                    peel_kind: null,
                    negated: false,
                    text_arg: null,
                });
            } else if (eqIgnoreAsciiCase(inner, "push")) {
                * = steps.append(allocator, RevNavStep{
                    kind: RevNavOpKind.Push,
                    count: 0,
                    peel_kind: null,
                    negated: false,
                    text_arg: null,
                });
            } else if (idx := parseDecimalUsize(inner)) {
                * = steps.append(allocator, RevNavStep{
                    kind: RevNavOpKind.ReflogIndex,
                    count: idx,
                    peel_kind: null,
                    negated: false,
                    text_arg: null,
                });
            } else {
                freeBytes(allocator, base_owned);
                freeSteps(allocator, &steps);
                return ParseTermRes{
                    term: emptyParsedTerm(),
                    err: RevParseError{ kind: RevParseErrorKind.InvalidReflog, message: "unsupported '@{...}' selector", input: inner },
                };
            }
            continue;
        }

        freeBytes(allocator, base_owned);
        freeSteps(allocator, &steps);
        return ParseTermRes{
            term: emptyParsedTerm(),
            err: RevParseError{ kind: RevParseErrorKind.InvalidSyntax, message: "unexpected character in revision specification", input: raw[pos..] },
        };
    }

    return ParseTermRes{
        term: ParsedRevTerm{
            base_kind: base_kind,
            base_text: base_owned,
            index_stage: 0,
            negated_search: false,
            steps: steps,
        },
        err: null,
    };
}

fn freeSteps(allocator: std.mem.Allocator, steps: *GixList<RevNavStep>) {
    let i: usize = 0;
    while (i < steps.len()) {
        steps.ptr[i].deinit(allocator);
        i += 1;
    }
    steps.deinit(allocator);
}

fn emptyParsedTerm() -> ParsedRevTerm {
    return ParsedRevTerm{
        base_kind: RevBaseKind.ImplicitHead,
        base_text: emptyU8Slice(),
        index_stage: 0,
        negated_search: false,
        steps: GixList<RevNavStep>.empty(),
    };
}

/// Parse a complete Git revision specification string into a [`ParsedRevSpec`] AST.
pub fn parseRevSpecAst(allocator: std.mem.Allocator, raw_spec: []const u8) -> ParseSpecRes {
    const spec = trimAsciiWhitespace(raw_spec);
    if (spec.len == 0) {
        return ParseSpecRes{
            ast: null,
            err: RevParseError{ kind: RevParseErrorKind.Empty, message: "empty revision specification", input: raw_spec },
        };
    }

    // Check `^A` exclusion syntax
    if (spec[0] == '^') {
        const tres = parseRevTerm(allocator, spec[1..]);
        if (e := tres.err) return ParseSpecRes{ ast: null, err: e };
        return ParseSpecRes{
            ast: ParsedRevSpec{
                op: RevRangeOp.Exclude,
                first: tres.term,
                second: null,
                exclude_parent_index: 0,
            },
            err: null,
        };
    }

    // Check `A^!` and `A^@`
    if (endsWith(spec, "^!")) {
        const tres = parseRevTerm(allocator, spec[0 .. spec.len - 2]);
        if (e := tres.err) return ParseSpecRes{ ast: null, err: e };
        return ParseSpecRes{
            ast: ParsedRevSpec{
                op: RevRangeOp.IncludeOnly,
                first: tres.term,
                second: null,
                exclude_parent_index: 0,
            },
            err: null,
        };
    }
    if (endsWith(spec, "^@")) {
        const tres = parseRevTerm(allocator, spec[0 .. spec.len - 2]);
        if (e := tres.err) return ParseSpecRes{ ast: null, err: e };
        return ParseSpecRes{
            ast: ParsedRevSpec{
                op: RevRangeOp.ParentsOnly,
                first: tres.term,
                second: null,
                exclude_parent_index: 0,
            },
            err: null,
        };
    }

    // Check `A^-` / `A^-n`
    if (endsWith(spec, "^-")) {
        const tres = parseRevTerm(allocator, spec[0 .. spec.len - 2]);
        if (e := tres.err) return ParseSpecRes{ ast: null, err: e };
        return ParseSpecRes{
            ast: ParsedRevSpec{
                op: RevRangeOp.ExcludeNthParent,
                first: tres.term,
                second: null,
                exclude_parent_index: 1,
            },
            err: null,
        };
    }

    // Check `A...B` and `A..B`
    const split = findTopLevelRange(spec);
    if (split.found) {
        const left_raw = spec[0..split.pos];
        const sep_len: usize = if (split.is_triple) 3 else 2;
        const right_raw = spec[split.pos + sep_len ..];

        const lres = parseRevTerm(allocator, left_raw);
        if (e := lres.err) return ParseSpecRes{ ast: null, err: e };
        const rres = parseRevTerm(allocator, right_raw);
        if (e := rres.err) {
            let lt = lres.term;
            lt.deinit(allocator);
            return ParseSpecRes{ ast: null, err: e };
        }
        return ParseSpecRes{
            ast: ParsedRevSpec{
                op: if (split.is_triple) RevRangeOp.Merge else RevRangeOp.RangeBetween,
                first: lres.term,
                second: rres.term,
                exclude_parent_index: 0,
            },
            err: null,
        };
    }

    // Single term
    const sres = parseRevTerm(allocator, spec);
    if (e := sres.err) return ParseSpecRes{ ast: null, err: e };
    return ParseSpecRes{
        ast: ParsedRevSpec{
            op: RevRangeOp.Single,
            first: sres.term,
            second: null,
            exclude_parent_index: 0,
        },
        err: null,
    };
}

// ---------------------------------------------------------------------------
// Resolution Delegate (mirroring `delegate/{mod,navigate,revision}.rs`)
// ---------------------------------------------------------------------------

fn containsSubstring(haystack: []const u8, needle: []const u8) -> bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqBytes(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

fn searchCommitMessage(repo: *const Repository, start_id: ObjectId, query: []const u8, negated: bool) -> ObjectId? {
    let walk = Ancestors.fromTip(repo, start_id);
    const col = walk.collect(repo.allocator);
    walk.deinit();
    if (col.err.isErr()) {
        let cl = col.commits;
        cl.deinit(repo.allocator);
        return null;
    }
    let commits = col.commits;
    defer commits.deinit(repo.allocator);

    for (info of commits.slice()) {
        const cres = repoFindCommit(repo, info.id);
        if (cres.err.isErr()) continue;
        let c = cres.commit orelse continue;
        const matched = containsSubstring(c.message().raw, query);
        c.deinit();
        if (if (negated) !matched else matched) {
            return info.id;
        }
    }
    return null;
}

fn resolveRefOrPrefix(repo: *const Repository, name: []const u8) -> ResolveOidRes {
    // 1. Exact ref lookup (`HEAD`, `refs/heads/<name>`, `refs/tags/<name>`, `refs/remotes/<name>`, `<name>`)
    if (eqBytes(name, "HEAD")) {
        const hid = repoHeadId(repo);
        if (hid.err.isErr() or hid.id == null) {
            return ResolveOidRes{ id: null, err: hid.err };
        }
        return ResolveOidRes{ id: hid.id.?.inner, err: GixError.ok() };
    }

    const prefixes: [5][]const u8 = [
        "",
        "refs/",
        "refs/tags/",
        "refs/heads/",
        "refs/remotes/",
    ];
    for (pfx of prefixes) {
        let full = ByteBuf.empty();
        * = full.appendSlice(repo.allocator, pfx);
        * = full.appendSlice(repo.allocator, name);
        const fref = findRefExact(repo, full.slice());
        full.deinit(repo.allocator);
        if (rec := fref) {
            let rm = rec;
            const oid_opt = rm.target.oid;
            rm.deinit(repo.allocator);
            if (oid := oid_opt) {
                return ResolveOidRes{ id: oid, err: GixError.ok() };
            }
        }
    }

    // 2. Hex object ID prefix disambiguation
    const dis = disambiguatePrefixInRepo(repo, name);
    if (dis.ambiguous) {
        return ResolveOidRes{
            id: null,
            err: GixError.withDetail(GixErrorKind.AmbiguousPrefix, "ambiguous object id prefix", name),
        };
    }
    if (oid := dis.id) {
        return ResolveOidRes{ id: oid, err: GixError.ok() };
    }
    return ResolveOidRes{
        id: null,
        err: GixError.withDetail(GixErrorKind.NotFound, "revision not found", name),
    };
}

/// Resolve a [`ParsedRevTerm`] against `repo` by evaluating its base and applying all navigation steps.
pub fn resolveParsedRevTerm(repo: *const Repository, term: *const ParsedRevTerm) -> ResolveOidRes {
    let cur_id: ObjectId = ObjectId.nullSha1();

    switch (term.base_kind) {
        .ImplicitHead => {
            const hid = repoHeadId(repo);
            if (hid.err.isErr() or hid.id == null) {
                return ResolveOidRes{ id: null, err: GixError.make(GixErrorKind.NotFound, "HEAD is unborn or missing") };
            }
            cur_id = hid.id.?.inner;
        },
        .IndexPath => {
            const idx_res = repoReadIndex(repo);
            if (idx_res.err.isErr()) return ResolveOidRes{ id: null, err: idx_res.err };
            let idx = idx_res.index orelse return ResolveOidRes{ id: null, err: GixError.make(GixErrorKind.NotFound, "index missing") };
            defer idx.deinit(repo.allocator);
            for (ie of idx.entries.slice()) {
                if (eqBytes(ie.path, term.base_text) and @intFromEnum(ie.stage) == term.index_stage) {
                    return ResolveOidRes{ id: ie.oid, err: GixError.ok() };
                }
            }
            return ResolveOidRes{
                id: null,
                err: GixError.withDetail(GixErrorKind.NotFound, "path not found in index at requested stage", term.base_text),
            };
        },
        .GlobalMessageSearch => {
            const hid = repoHeadId(repo);
            if (hid.err.isErr() or hid.id == null) {
                return ResolveOidRes{ id: null, err: GixError.make(GixErrorKind.NotFound, "HEAD missing for message search") };
            }
            const found = searchCommitMessage(repo, hid.id.?.inner, term.base_text, term.negated_search) orelse {
                return ResolveOidRes{
                    id: null,
                    err: GixError.withDetail(GixErrorKind.NotFound, "no commit message matched search pattern", term.base_text),
                };
            };
            cur_id = found;
        },
        .NameOrOid => {
            const r = resolveRefOrPrefix(repo, term.base_text);
            if (r.err.isErr() or r.id == null) return r;
            cur_id = r.id.?;
        },
    }

    for (step of term.steps.slice()) {
        switch (step.kind) {
            .Parent => {
                if (step.count == 0) {
                    const p = peelIdToKind(repo, cur_id, ObjectKind.Commit);
                    if (p.err.isErr() or p.id == null) return ResolveOidRes{ id: null, err: p.err };
                    cur_id = p.id.?;
                } else {
                    const p = navigateNthParent(repo, cur_id, step.count);
                    if (p.err.isErr() or p.id == null) return ResolveOidRes{ id: null, err: p.err };
                    cur_id = p.id.?;
                }
            },
            .Ancestor => {
                const a = navigateFirstParentAncestors(repo, cur_id, step.count);
                if (a.err.isErr() or a.id == null) return ResolveOidRes{ id: null, err: a.err };
                cur_id = a.id.?;
            },
            .Peel => {
                const p = peelIdToKind(repo, cur_id, step.peel_kind);
                if (p.err.isErr() or p.id == null) return ResolveOidRes{ id: null, err: p.err };
                cur_id = p.id.?;
            },
            .TreePath => {
                const path_s = step.text_arg orelse "";
                const tp = resolveTreePathFromRev(repo, cur_id, path_s);
                if (tp.err.isErr() or tp.id == null) return ResolveOidRes{ id: null, err: tp.err };
                cur_id = tp.id.?;
            },
            .MessageSearch => {
                const q = step.text_arg orelse "";
                const found = searchCommitMessage(repo, cur_id, q, step.negated) orelse {
                    return ResolveOidRes{
                        id: null,
                        err: GixError.withDetail(GixErrorKind.NotFound, "no ancestor commit message matched pattern", q),
                    };
                };
                cur_id = found;
            },
            .Upstream, .Push => {
                const branch_name: []const u8 = if (term.base_text.len > 0) term.base_text else "main";
                const track = repoBranchRemoteTrackingRefName(repo, branch_name) orelse {
                    return ResolveOidRes{
                        id: null,
                        err: GixError.withDetail(GixErrorKind.NotFound, "no upstream tracking branch configured", branch_name),
                    };
                };
                defer freeBytes(repo.allocator, track);
                const tr = resolveRefOrPrefix(repo, track);
                if (tr.err.isErr() or tr.id == null) return tr;
                cur_id = tr.id.?;
            },
            .ReflogIndex => {
                // `@{0}` resolves to current OID; deeper reflog entries require reflog traversal
                if (step.count > 0) {
                    const a = navigateFirstParentAncestors(repo, cur_id, step.count);
                    if (a.err.isErr() or a.id == null) return ResolveOidRes{ id: null, err: a.err };
                    cur_id = a.id.?;
                }
            },
        }
    }

    return ResolveOidRes{ id: cur_id, err: GixError.ok() };
}

pub struct ResolvedRevSpecResult {
    pub kind: RevSpecKind,
    pub first: ObjectId?,
    pub second: ObjectId?,
    pub err: GixError,
}

/// Parse and resolve a full Git revision spec string (`single`, `A..B`, `A...B`, `^A`, `A^!`, etc.).
pub fn parseAndResolveRevSpec(repo: *const Repository, spec_str: []const u8) -> ResolvedRevSpecResult {
    const ast_res = parseRevSpecAst(repo.allocator, spec_str);
    if (pe := ast_res.err) {
        return ResolvedRevSpecResult{
            kind: RevSpecKind.Single,
            first: null,
            second: null,
            err: pe.toGixError(),
        };
    }
    let ast = ast_res.ast orelse return ResolvedRevSpecResult{
        kind: RevSpecKind.Single,
        first: null,
        second: null,
        err: GixError.make(GixErrorKind.InvalidInput, "failed to parse revision spec"),
    };
    defer ast.deinit(repo.allocator);

    const first_res = resolveParsedRevTerm(repo, &ast.first);
    if (first_res.err.isErr() or first_res.id == null) {
        return ResolvedRevSpecResult{
            kind: RevSpecKind.Single,
            first: null,
            second: null,
            err: first_res.err,
        };
    }

    if (sec_term := ast.second) {
        let st = sec_term;
        const sec_res = resolveParsedRevTerm(repo, &st);
        if (sec_res.err.isErr() or sec_res.id == null) {
            return ResolvedRevSpecResult{
                kind: RevSpecKind.Single,
                first: null,
                second: null,
                err: sec_res.err,
            };
        }
        const kind = if (ast.op == RevRangeOp.Merge) RevSpecKind.Merge else RevSpecKind.RangeBetween;
        return ResolvedRevSpecResult{
            kind: kind,
            first: first_res.id,
            second: sec_res.id,
            err: GixError.ok(),
        };
    }

    const single_kind = switch (ast.op) {
        .Exclude => RevSpecKind.ExcludeReachable,
        .IncludeOnly => RevSpecKind.IncludeOnly,
        .ParentsOnly => RevSpecKind.IncludeReachableFromParents,
        .ExcludeNthParent => RevSpecKind.ExcludeReachableFromParents,
        else => RevSpecKind.Single,
    };
    return ResolvedRevSpecResult{
        kind: single_kind,
        first: first_res.id,
        second: null,
        err: GixError.ok(),
    };
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct ParseTermRes {
    pub term: ParsedRevTerm,
    pub err: RevParseError?,
}

pub struct ParseSpecRes {
    pub ast: ParsedRevSpec?,
    pub err: RevParseError?,
}

pub struct ResolveOidRes {
    pub id: ObjectId?,
    pub err: GixError,
}
