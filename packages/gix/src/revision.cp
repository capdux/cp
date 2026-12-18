// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Revision specification parsing (`rev_parse`, `rev_parse_single`), Spec ranges, merge-base / LCA, and RevWalk.
// Ported from `src/revision/{mod,walk}.rs` and `src/revision/spec/**`.

const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    Repository,
    Id,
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
    Object,
    findObjectDetached,
} from "./object_core.cp";
import { Tree } from "./object_tree.cp";
import {
    Reference,
    findRefPartial,
    readReflogForName,
} from "./reference.cp";
import {
    Commit,
    Ancestors,
    AncestorsSorting,
    AncestorInfo,
} from "./commit.cp";

// ---------------------------------------------------------------------------
// Revision Spec Types (mirroring `src/revision/spec/mod.rs`)
// ---------------------------------------------------------------------------

pub enum RevSpecKind {
    Single,
    ExcludeReachable,
    RangeBetween,
    Merge,
    IncludeOnly,
    IncludeReachableFromParents,
    ExcludeReachableFromParents,
}

pub enum SpecKind {
    /// A single revision `A`.
    Include,
    /// Excluded revision `^A`.
    Exclude,
    /// Two-dot range `A..B` (reachable from B, excluding A).
    RangeBetween,
    /// Three-dot symmetric difference `A...B`.
    Merge,
    /// `A^!` (include A, exclude all parents of A).
    IncludeOnlyParents,
    /// `A^@` (all parents of A).
    ExcludeParents,
}

pub struct Spec {
    pub kind: SpecKind,
    pub first: ObjectId?,
    pub second: ObjectId?,
    pub first_ref_name: ([]u8)?,
    pub second_ref_name: ([]u8)?,
    pub repo: *const Repository,

    pub static fn single(oid: ObjectId, ref_name: ([]u8)?, repo: *const Repository) -> Spec {
        return Spec{
            kind: SpecKind.Include,
            first: oid,
            second: null,
            first_ref_name: ref_name,
            second_ref_name: null,
            repo: repo,
        };
    }

    pub fn singleId() -> Id? {
        if (_.kind != SpecKind.Include) return null;
        const oid = _.first orelse return null;
        return Id.fromId(oid, _.repo);
    }

    pub fn firstId() -> Id? {
        const oid = _.first orelse return null;
        return Id.fromId(oid, _.repo);
    }

    pub fn secondId() -> Id? {
        const oid = _.second orelse return null;
        return Id.fromId(oid, _.repo);
    }

    pub fn firstRefName() -> ([]const u8)? {
        if (n := _.first_ref_name) return n;
        return null;
    }

    pub fn secondRefName() -> ([]const u8)? {
        if (n := _.second_ref_name) return n;
        return null;
    }

    pub fn deinit(*_) {
        if (n := _.first_ref_name) freeBytes(_.repo.allocator, n);
        if (n := _.second_ref_name) freeBytes(_.repo.allocator, n);
        _.first_ref_name = null;
        _.second_ref_name = null;
    }
}

pub struct RevParseResult {
    pub spec: Spec?,
    pub err: GixError,

    pub static fn ok(spec: Spec) -> RevParseResult {
        return RevParseResult{ spec: spec, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> RevParseResult {
        return RevParseResult{ spec: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.spec != null;
    }
}

pub struct SingleRevResult {
    pub id: Id?,
    pub ref_name: ([]u8)?,
    pub err: GixError,

    pub static fn ok(id: Id, ref_name: ([]u8)?) -> SingleRevResult {
        return SingleRevResult{ id: id, ref_name: ref_name, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> SingleRevResult {
        return SingleRevResult{ id: null, ref_name: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.id != null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (n := _.ref_name) freeBytes(allocator, n);
        _.ref_name = null;
    }
}

// ---------------------------------------------------------------------------
// Hex Prefix Disambiguation Helper
// ---------------------------------------------------------------------------

pub fn isAllHexChars(s: []const u8) -> bool {
    if (s.len == 0) return false;
    for (ch of s) {
        const ok = (ch >= '0' and ch <= '9') or (ch >= 'a' and ch <= 'f') or (ch >= 'A' and ch <= 'F');
        if (!ok) return false;
    }
    return true;
}

/// Resolve an abbreviated hex prefix (len >= 4) against in-memory objects.
pub fn disambiguatePrefixInRepo(repo: *const Repository, hex_prefix: []const u8) -> RevisionIdRes1 {
    if (hex_prefix.len < 4 or !isAllHexChars(hex_prefix)) {
        return .{ id: null, ambiguous: false };
    }
    // Exact full hex first
    const expected_full: usize = if (repo.config.object_hash == HashKind.Sha256) 64 else 40;
    if (hex_prefix.len == expected_full) {
        const decoded = ObjectId.fromHex(hex_prefix);
        if (decoded.ok) return .{ id: decoded.value, ambiguous: false };
    }

    let matched: ObjectId? = null;
    let hex_buf: [64]u8 = undefined;
    for (entry of repo.mem_objects.slice()) {
        const full_hex = entry.id.toHexInto(&hex_buf);
        if (full_hex.len >= hex_prefix.len and eqIgnoreAsciiCase(full_hex[0..hex_prefix.len], hex_prefix)) {
            if (prev := matched) {
                if (!prev.eql(entry.id)) {
                    return .{ id: null, ambiguous: true };
                }
            } else {
                matched = entry.id;
            }
        }
    }
    return .{ id: matched, ambiguous: false };
}

// ---------------------------------------------------------------------------
// Navigation Helpers (`~N`, `^N`, `^{type}`, `:path`, `@{N}`)
// ---------------------------------------------------------------------------

pub fn navigateNthParent(repo: *const Repository, commit_id: ObjectId, parent_num: usize) -> RevisionIdRes2 {
    const det_res = findObjectDetached(repo, commit_id);
    if (det_res.err.isErr()) return .{ id: null, err: det_res.err };
    let obj = Object.fromDetached(det_res.obj orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "object not found") }, repo);
    defer obj.deinit();

    // Peel tags to commit first
    const c_res = obj.peelToKind(ObjectKind.Commit);
    if (c_res.err.isErr()) return .{ id: null, err: c_res.err };
    let c_obj = c_res.object orelse return .{ id: null, err: GixError.make(GixErrorKind.ObjectKindMismatch, "expected commit") };
    if (parent_num == 0) {
        const cid = c_obj.id;
        c_obj.deinit();
        return .{ id: cid, err: GixError.ok() };
    }

    let c = Commit.init(c_obj.id, c_obj.data, repo);
    defer c.deinit();
    let pids = c.parentIds(repo.allocator);
    defer pids.deinit(repo.allocator);

    if (parent_num > pids.len()) {
        return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "commit does not have requested parent index") };
    }
    return .{ id: pids.ptr[parent_num - 1], err: GixError.ok() };
}

pub fn navigateFirstParentAncestors(repo: *const Repository, start_id: ObjectId, generations: usize) -> RevisionIdRes2 {
    let cur = start_id;
    let step: usize = 0;
    while (step < generations) : (step += 1) {
        const res = navigateNthParent(repo, cur, 1);
        if (res.err.isErr()) return res;
        cur = res.id orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "ancestor not found") };
    }
    return .{ id: cur, err: GixError.ok() };
}

pub fn peelIdToKind(repo: *const Repository, oid: ObjectId, target_kind: ObjectKind?) -> RevisionIdRes2 {
    const det_res = findObjectDetached(repo, oid);
    if (det_res.err.isErr()) return .{ id: null, err: det_res.err };
    let obj = Object.fromDetached(det_res.obj orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "object not found") }, repo);
    defer obj.deinit();

    if (tk := target_kind) {
        const r = obj.peelToId(tk);
        return .{ id: r.id, err: r.err };
    }
    const peeled = obj.peelTagsToEnd();
    if (peeled.err.isErr()) return .{ id: null, err: peeled.err };
    let pobj = peeled.object orelse return .{ id: oid, err: GixError.ok() };
    const final_id = pobj.id;
    pobj.deinit();
    return .{ id: final_id, err: GixError.ok() };
}

pub fn resolveTreePathFromRev(repo: *const Repository, rev_id: ObjectId, path: []const u8) -> RevisionIdRes2 {
    const tree_oid_res = peelIdToKind(repo, rev_id, ObjectKind.Tree);
    if (tree_oid_res.err.isErr()) return tree_oid_res;
    const tid = tree_oid_res.id orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "tree not found") };

    const det_res = findObjectDetached(repo, tid);
    if (det_res.err.isErr()) return .{ id: null, err: det_res.err };
    const det = det_res.obj orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "tree not found") };
    let tree = Tree.init(det.id, det.data, repo);
    defer tree.deinit();

    const trimmed = std.mem.trim(u8, path, "/");
    if (trimmed.len == 0) return .{ id: tid, err: GixError.ok() };

    const lookup = tree.lookupEntryByPath(trimmed);
    if (lookup.err.isErr()) return .{ id: null, err: lookup.err };
    let entry = lookup.entry orelse {
        return .{ id: null, err: GixError.withDetail(GixErrorKind.NotFound, "path not found in tree", path) };
    };
    const oid = entry.oid;
    entry.deinit();
    return .{ id: oid, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Single Revision Resolver (`revParseSingle`)
// ---------------------------------------------------------------------------

fn findBaseEnd(expr: []const u8) -> usize {
    let i: usize = 0;
    while (i < expr.len) : (i += 1) {
        const ch = expr[i];
        if (ch == '~' or ch == '^' or ch == ':') return i;
        if (ch == '@' and i + 1 < expr.len and expr[i + 1] == '{') return i;
    }
    return expr.len;
}

pub fn revParseSingle(repo: *const Repository, expr: []const u8) -> SingleRevResult {
    const trimmed = trimAsciiWhitespace(expr);
    if (trimmed.len == 0) {
        return SingleRevResult.fail(GixError.make(GixErrorKind.InvalidRevision, "empty revision expression"));
    }

    const base_end = findBaseEnd(trimmed);
    const base_raw = trimmed[0..base_end];
    const base = if (eqBytes(base_raw, "@") or base_raw.len == 0) "HEAD" else base_raw;

    let cur_id: ObjectId? = null;
    let ref_name: ([]u8)? = null;

    // 1. Try ref resolution first
    if (rec := findRefPartial(repo, base)) {
        let r = Reference.fromRecord(rec, repo);
        ref_name = dupBytes(repo.allocator, r.name());
        const peeled = r.peelToId();
        r.deinit();
        if (peeled.err.isOk()) {
            cur_id = peeled.id;
        }
    }

    // 2. Try hex OID / prefix disambiguation
    if (cur_id == null) {
        const dis = disambiguatePrefixInRepo(repo, base);
        if (dis.ambiguous) {
            if (rn := ref_name) freeBytes(repo.allocator, rn);
            return SingleRevResult.fail(GixError.withDetail(GixErrorKind.AmbiguousPrefix, "ambiguous object id prefix", base));
        }
        cur_id = dis.id;
    }

    let oid = cur_id orelse {
        if (rn := ref_name) freeBytes(repo.allocator, rn);
        return SingleRevResult.fail(GixError.withDetail(GixErrorKind.NotFound, "revision could not be resolved", trimmed));
    };

    // 3. Apply navigation operators (`~N`, `^N`, `^{kind}`, `@{N}`, `:path`)
    let pos = base_end;
    while (pos < trimmed.len) {
        const op = trimmed[pos];
        if (op == ':') {
            const path = trimmed[pos + 1 ..];
            const pres = resolveTreePathFromRev(repo, oid, path);
            if (pres.err.isErr()) {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(pres.err);
            }
            if (next_id := pres.id) {
                oid = next_id;
            } else {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(GixError.make(GixErrorKind.NotFound, "tree path not found"));
            }
            if (rn := ref_name) { freeBytes(repo.allocator, rn); ref_name = null; }
            break;
        } else if (op == '~') {
            pos += 1;
            const num_start = pos;
            while (pos < trimmed.len and trimmed[pos] >= '0' and trimmed[pos] <= '9') {
                pos += 1;
            }
            const count: usize = if (pos > num_start)
                (std.fmt.parseInt(usize, trimmed[num_start..pos], 10) catch 1)
            else
                1;
            const nres = navigateFirstParentAncestors(repo, oid, count);
            if (nres.err.isErr()) {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(nres.err);
            }
            if (next_id := nres.id) {
                oid = next_id;
            } else {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(GixError.make(GixErrorKind.NotFound, "ancestor not found"));
            }
            if (rn := ref_name) { freeBytes(repo.allocator, rn); ref_name = null; }
        } else if (op == '^') {
            pos += 1;
            if (pos < trimmed.len and trimmed[pos] == '{') {
                const close_opt = std.mem.indexOfScalarPos(u8, trimmed, pos + 1, '}');
                if (close_opt == null) {
                    if (rn := ref_name) freeBytes(repo.allocator, rn);
                    return SingleRevResult.fail(GixError.make(GixErrorKind.InvalidRevision, "unclosed '^{' operator"));
                }
                const close = close_opt orelse unreachable;
                const inner = trimmed[pos + 1 .. close];
                pos = close + 1;
                let target_kind: ObjectKind? = null;
                if (inner.len > 0) {
                    target_kind = ObjectKind.fromBytes(inner);
                    if (target_kind == null) {
                        if (rn := ref_name) freeBytes(repo.allocator, rn);
                        return SingleRevResult.fail(GixError.withDetail(GixErrorKind.InvalidRevision, "unknown peel type", inner));
                    }
                }
                const pres = peelIdToKind(repo, oid, target_kind);
                if (pres.err.isErr()) {
                    if (rn := ref_name) freeBytes(repo.allocator, rn);
                    return SingleRevResult.fail(pres.err);
                }
                oid = pres.id orelse oid;
                if (rn := ref_name) { freeBytes(repo.allocator, rn); ref_name = null; }
            } else {
                const num_start = pos;
                while (pos < trimmed.len and trimmed[pos] >= '0' and trimmed[pos] <= '9') {
                    pos += 1;
                }
                const pnum: usize = if (pos > num_start)
                    (std.fmt.parseInt(usize, trimmed[num_start..pos], 10) catch 1)
                else
                    1;
                const nres = navigateNthParent(repo, oid, pnum);
                if (nres.err.isErr()) {
                    if (rn := ref_name) freeBytes(repo.allocator, rn);
                    return SingleRevResult.fail(nres.err);
                }
                if (next_id := nres.id) {
                    oid = next_id;
                } else {
                    if (rn := ref_name) freeBytes(repo.allocator, rn);
                    return SingleRevResult.fail(GixError.make(GixErrorKind.NotFound, "parent not found"));
                }
                if (rn := ref_name) { freeBytes(repo.allocator, rn); ref_name = null; }
            }
        } else if (op == '@' and pos + 1 < trimmed.len and trimmed[pos + 1] == '{') {
            const close_opt = std.mem.indexOfScalarPos(u8, trimmed, pos + 2, '}');
            if (close_opt == null) {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(GixError.make(GixErrorKind.InvalidRevision, "unclosed '@{' operator"));
            }
            const close = close_opt orelse unreachable;
            const sel = trimmed[pos + 2 .. close];
            pos = close + 1;
            const idx_val = std.fmt.parseInt(usize, sel, 10) catch {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(GixError.withDetail(GixErrorKind.InvalidRevision, "unsupported reflog selector", sel));
            };
            const rname: []const u8 = ref_name orelse "HEAD";
            let log = readReflogForName(repo, rname);
            defer log.deinit(repo.allocator);
            if (idx_val >= log.len()) {
                if (rn := ref_name) freeBytes(repo.allocator, rn);
                return SingleRevResult.fail(GixError.make(GixErrorKind.NotFound, "reflog entry out of range"));
            }
            oid = log.lines.ptr[log.len() - 1 - idx_val].new_oid;
        } else {
            if (rn := ref_name) freeBytes(repo.allocator, rn);
            return SingleRevResult.fail(GixError.withDetail(GixErrorKind.InvalidRevision, "unexpected character in revspec", trimmed));
        }
    }

    return SingleRevResult.ok(Id.fromId(oid, repo), ref_name);
}

// ---------------------------------------------------------------------------
// Full Revision Range Parser (`revParse`)
// ---------------------------------------------------------------------------

pub fn revParse(repo: *const Repository, spec_str: []const u8) -> RevParseResult {
    const trimmed = trimAsciiWhitespace(spec_str);
    if (trimmed.len == 0) {
        return RevParseResult.fail(GixError.make(GixErrorKind.InvalidRevision, "empty revision spec"));
    }

    // Check `^A` exclusion prefix
    if (trimmed[0] == '^') {
        const inner = revParseSingle(repo, trimmed[1..]);
        if (inner.err.isErr()) return RevParseResult.fail(inner.err);
        const hid = inner.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "not found"));
        return RevParseResult.ok(Spec{
            kind: SpecKind.Exclude,
            first: hid.inner,
            second: null,
            first_ref_name: inner.ref_name,
            second_ref_name: null,
            repo: repo,
        });
    }

    // Check `A...B` symmetric merge range
    if (dots3 := std.mem.indexOf(u8, trimmed, "...")) {
        const lhs_str = if (dots3 == 0) "HEAD" else trimmed[0..dots3];
        const rhs_str = if (dots3 + 3 >= trimmed.len) "HEAD" else trimmed[dots3 + 3 ..];
        const lhs = revParseSingle(repo, lhs_str);
        if (lhs.err.isErr()) return RevParseResult.fail(lhs.err);
        const rhs = revParseSingle(repo, rhs_str);
        if (rhs.err.isErr()) {
            let l2 = lhs;
            l2.deinit(repo.allocator);
            return RevParseResult.fail(rhs.err);
        }
        return RevParseResult.ok(Spec{
            kind: SpecKind.Merge,
            first: (lhs.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "lhs"))).inner,
            second: (rhs.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "rhs"))).inner,
            first_ref_name: lhs.ref_name,
            second_ref_name: rhs.ref_name,
            repo: repo,
        });
    }

    // Check `A..B` range
    if (dots2 := std.mem.indexOf(u8, trimmed, "..")) {
        const lhs_str = if (dots2 == 0) "HEAD" else trimmed[0..dots2];
        const rhs_str = if (dots2 + 2 >= trimmed.len) "HEAD" else trimmed[dots2 + 2 ..];
        const lhs = revParseSingle(repo, lhs_str);
        if (lhs.err.isErr()) return RevParseResult.fail(lhs.err);
        const rhs = revParseSingle(repo, rhs_str);
        if (rhs.err.isErr()) {
            let l2 = lhs;
            l2.deinit(repo.allocator);
            return RevParseResult.fail(rhs.err);
        }
        return RevParseResult.ok(Spec{
            kind: SpecKind.RangeBetween,
            first: (lhs.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "lhs"))).inner,
            second: (rhs.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "rhs"))).inner,
            first_ref_name: lhs.ref_name,
            second_ref_name: rhs.ref_name,
            repo: repo,
        });
    }

    // Check `A^!` and `A^@`
    if (endsWith(trimmed, "^!")) {
        const inner = revParseSingle(repo, trimmed[0 .. trimmed.len - 2]);
        if (inner.err.isErr()) return RevParseResult.fail(inner.err);
        const hid = inner.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "not found"));
        return RevParseResult.ok(Spec{
            kind: SpecKind.IncludeOnlyParents,
            first: hid.inner,
            second: null,
            first_ref_name: inner.ref_name,
            second_ref_name: null,
            repo: repo,
        });
    }
    if (endsWith(trimmed, "^@")) {
        const inner = revParseSingle(repo, trimmed[0 .. trimmed.len - 2]);
        if (inner.err.isErr()) return RevParseResult.fail(inner.err);
        const hid = inner.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "not found"));
        return RevParseResult.ok(Spec{
            kind: SpecKind.ExcludeParents,
            first: hid.inner,
            second: null,
            first_ref_name: inner.ref_name,
            second_ref_name: null,
            repo: repo,
        });
    }

    // Standard single revision
    const single = revParseSingle(repo, trimmed);
    if (single.err.isErr()) return RevParseResult.fail(single.err);
    const hid = single.id orelse return RevParseResult.fail(GixError.make(GixErrorKind.NotFound, "not found"));
    return RevParseResult.ok(Spec.single(hid.inner, single.ref_name, repo));
}

// ---------------------------------------------------------------------------
// Merge-Base / LCA & Ancestry Queries
// ---------------------------------------------------------------------------

pub struct MergeBaseResult {
    pub id: ObjectId?,
    pub err: GixError,

    pub static fn ok(id: ObjectId) -> MergeBaseResult {
        return MergeBaseResult{ id: id, err: GixError.ok() };
    }

    pub static fn none() -> MergeBaseResult {
        return MergeBaseResult{ id: null, err: GixError.make(GixErrorKind.NotFound, "no common merge-base found") };
    }

    pub static fn fail(err: GixError) -> MergeBaseResult {
        return MergeBaseResult{ id: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.id != null;
    }
}

/// Find the best common ancestor (merge-base) of commits `one` and `two`.
pub fn mergeBase(repo: *const Repository, one: ObjectId, two: ObjectId) -> MergeBaseResult {
    const alloc = repo.allocator;
    if (one.eql(two)) return MergeBaseResult.ok(one);

    let walk1 = Ancestors.fromTip(repo, one);
    const col1 = walk1.collect(alloc);
    walk1.deinit();
    if (col1.err.isErr()) {
        let c1 = col1.commits;
        c1.deinit(alloc);
        return MergeBaseResult.fail(col1.err);
    }
    let anc1 = col1.commits;
    defer anc1.deinit(alloc);

    let walk2 = Ancestors.fromTip(repo, two);
    const col2 = walk2.collect(alloc);
    walk2.deinit();
    if (col2.err.isErr()) {
        let c2 = col2.commits;
        c2.deinit(alloc);
        return MergeBaseResult.fail(col2.err);
    }
    let anc2 = col2.commits;
    defer anc2.deinit(alloc);

    // Pick common ancestor with highest commit_time (most recent LCA)
    let best: AncestorInfo? = null;
    for (a of anc1.slice()) {
        for (b of anc2.slice()) {
            if (a.id.eql(b.id)) {
                if (prev := best) {
                    if (a.commit_time > prev.commit_time) best = a;
                } else {
                    best = a;
                }
                break;
            }
        }
    }
    if (found := best) return MergeBaseResult.ok(found.id);
    return MergeBaseResult.none();
}

/// Compute octopus merge-base across a slice of commit OIDs.
pub fn mergeBaseOctopus(repo: *const Repository, commits: []const ObjectId) -> MergeBaseResult {
    if (commits.len == 0) {
        return MergeBaseResult.fail(GixError.make(GixErrorKind.InvalidInput, "mergeBaseOctopus requires at least one commit"));
    }
    let cur = commits[0];
    let i: usize = 1;
    while (i < commits.len) : (i += 1) {
        const res = mergeBase(repo, cur, commits[i]);
        if (res.err.isErr()) return res;
        cur = res.id orelse return MergeBaseResult.none();
    }
    return MergeBaseResult.ok(cur);
}

/// Return true if `ancestor` is an ancestor of (or equal to) `descendant`.
pub fn isAncestor(repo: *const Repository, ancestor: ObjectId, descendant: ObjectId) -> bool {
    if (ancestor.eql(descendant)) return true;
    const alloc = repo.allocator;
    let walk = Ancestors.fromTip(repo, descendant);
    const col = walk.collect(alloc);
    walk.deinit();
    let commits = col.commits;
    defer commits.deinit(alloc);
    for (c of commits.slice()) {
        if (c.id.eql(ancestor)) return true;
    }
    return false;
}

pub struct AheadBehind {
    pub ahead: usize,
    pub behind: usize,
}

/// Count commits ahead and behind between `local` and `upstream`.
pub fn aheadBehindCounts(repo: *const Repository, local: ObjectId, upstream: ObjectId) -> AheadBehind {
    if (local.eql(upstream)) return AheadBehind{ ahead: 0, behind: 0 };
    const alloc = repo.allocator;

    const local_hide: [1]ObjectId = [upstream];
    let w_ahead = Ancestors.fromTip(repo, local).withHidden(&local_hide);
    const col_a = w_ahead.collect(alloc);
    w_ahead.deinit();
    const ahead_cnt = col_a.commits.len();
    let ca = col_a.commits;
    ca.deinit(alloc);

    const up_hide: [1]ObjectId = [local];
    let w_behind = Ancestors.fromTip(repo, upstream).withHidden(&up_hide);
    const col_b = w_behind.collect(alloc);
    w_behind.deinit();
    const behind_cnt = col_b.commits.len();
    let cb = col_b.commits;
    cb.deinit(alloc);

    return AheadBehind{ ahead: ahead_cnt, behind: behind_cnt };
}

// Named result structs for optional fields
pub struct RevisionIdRes1 {
    pub id: ObjectId?,
    pub ambiguous: bool,
}

pub struct RevisionIdRes2 {
    pub id: ObjectId?,
    pub err: GixError,
}
