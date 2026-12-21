// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Git references: Category, Target, Reference, ReferenceEdit, ReferenceLog, packed-refs, loose refs, and iteration.
// Ported from `src/reference/{mod,edits,iter,log,remote}.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsIsDirectory } from "./types.cp";
import { fsMkdir, fsReadFileSync, fsWriteFileSync, fsRemove } from "./types.cp";
import { Kind as HashKind, ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    MemRefEntry,
    Repository,
    Id,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    parentDirPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    ActorSignature,
    Object,
    ObjectResult,
    findObjectDetached,
} from "./object_core.cp";
import { Tree } from "./object_tree.cp";

// ---------------------------------------------------------------------------
// Reference Category & Name Validation
// ---------------------------------------------------------------------------

pub enum Category {
    Tag,
    LocalBranch,
    RemoteBranch,
    Note,
    PseudoRef,
    MainPseudoRef,
    WorktreePrivate,
    LinkedPseudoRef,
    Bisect,
    Rewritten,
    Worktree,

    pub fn prefix() -> []const u8 {
        return switch (_) {
            .Tag => "refs/tags/",
            .LocalBranch => "refs/heads/",
            .RemoteBranch => "refs/remotes/",
            .Note => "refs/notes/",
            .Bisect => "refs/bisect/",
            .Rewritten => "refs/rewritten/",
            .Worktree => "refs/worktree/",
            .PseudoRef, .MainPseudoRef, .WorktreePrivate, .LinkedPseudoRef => "",
        };
    }

    pub fn isWorktreePrivate() -> bool {
        return _ == Category.PseudoRef or
            _ == Category.WorktreePrivate or
            _ == Category.LinkedPseudoRef or
            _ == Category.Bisect or
            _ == Category.Rewritten or
            _ == Category.Worktree;
    }
}

pub fn classifyRefName(full_name: []const u8) -> Category? {
    if (startsWith(full_name, "refs/heads/")) return Category.LocalBranch;
    if (startsWith(full_name, "refs/tags/")) return Category.Tag;
    if (startsWith(full_name, "refs/remotes/")) return Category.RemoteBranch;
    if (startsWith(full_name, "refs/notes/")) return Category.Note;
    if (startsWith(full_name, "refs/bisect/")) return Category.Bisect;
    if (startsWith(full_name, "refs/rewritten/")) return Category.Rewritten;
    if (startsWith(full_name, "refs/worktree/")) return Category.Worktree;
    if (eqBytes(full_name, "HEAD") or
        eqBytes(full_name, "FETCH_HEAD") or
        eqBytes(full_name, "ORIG_HEAD") or
        eqBytes(full_name, "MERGE_HEAD") or
        eqBytes(full_name, "CHERRY_PICK_HEAD") or
        eqBytes(full_name, "REVERT_HEAD") or
        eqBytes(full_name, "BISECT_HEAD"))
    {
        return Category.PseudoRef;
    }
    return null;
}

pub fn shortenRefName(full_name: []const u8) -> []const u8 {
    if (startsWith(full_name, "refs/heads/")) return full_name[11..];
    if (startsWith(full_name, "refs/tags/")) return full_name[10..];
    if (startsWith(full_name, "refs/remotes/")) return full_name[13..];
    if (startsWith(full_name, "refs/notes/")) return full_name[11..];
    return full_name;
}

/// Validate a Git reference name according to `git-check-ref-format(1)`.
pub fn validateRefName(name: []const u8) -> GixError {
    if (name.len == 0) return GixError.make(GixErrorKind.InvalidReference, "reference name is empty");
    if (name[0] == '/' or name[name.len - 1] == '/') {
        return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot start or end with '/'", name);
    }
    if (name[0] == '.' or name[name.len - 1] == '.') {
        return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot start or end with '.'", name);
    }
    if (endsWith(name, ".lock")) {
        return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot end with '.lock'", name);
    }
    if (eqBytes(name, "@")) {
        return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot be '@'", name);
    }
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const ch = name[i];
        if (ch < 0x20 or ch == 0x7f or ch == ' ' or ch == '~' or ch == '^' or ch == ':' or ch == '?' or ch == '*' or ch == '[' or ch == '\\') {
            return GixError.withDetail(GixErrorKind.InvalidReference, "reference name contains forbidden character", name);
        }
        if (i + 1 < name.len) {
            const nxt = name[i + 1];
            if (ch == '.' and nxt == '.') {
                return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot contain '..'", name);
            }
            if (ch == '/' and nxt == '/') {
                return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot contain '//'", name);
            }
            if (ch == '@' and nxt == '{') {
                return GixError.withDetail(GixErrorKind.InvalidReference, "reference name cannot contain '@{'", name);
            }
            if (ch == '/' and nxt == '.') {
                return GixError.withDetail(GixErrorKind.InvalidReference, "reference path component cannot start with '.'", name);
            }
        }
    }
    return GixError.ok();
}

// ---------------------------------------------------------------------------
// Reference Target
// ---------------------------------------------------------------------------

pub enum TargetKind {
    Object,
    Symbolic,
}

pub struct Target {
    pub kind: TargetKind,
    pub oid: ObjectId?,
    pub symbolic_name: []u8,

    pub static fn object(oid: ObjectId) -> Target {
        return Target{
            kind: TargetKind.Object,
            oid: oid,
            symbolic_name: emptyU8Slice(),
        };
    }

    pub static fn symbolic(allocator: std.mem.Allocator, referent: []const u8) -> Target? {
        const copy = dupBytes(allocator, referent) orelse return null;
        return Target{
            kind: TargetKind.Symbolic,
            oid: null,
            symbolic_name: copy,
        };
    }

    pub fn isSymbolic() -> bool {
        return _.kind == TargetKind.Symbolic;
    }

    pub fn tryId() -> ObjectId? {
        if (_.kind == TargetKind.Object) return _.oid;
        return null;
    }

    pub fn tryName() -> ([]const u8)? {
        if (_.kind == TargetKind.Symbolic) return _.symbolic_name;
        return null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.symbolic_name);
        _.symbolic_name = emptyU8Slice();
    }
}

// ---------------------------------------------------------------------------
// Reflog Parsing & Reading (mirroring `src/reference/log.rs`)
// ---------------------------------------------------------------------------

pub struct LogLine {
    pub previous_oid: ObjectId,
    pub new_oid: ObjectId,
    pub signature: ActorSignature,
    pub message: []const u8,
}

pub struct ReferenceLog {
    pub raw_data: []u8,
    pub lines: GixList<LogLine>,

    pub static fn empty() -> ReferenceLog {
        return ReferenceLog{
            raw_data: emptyU8Slice(),
            lines: GixList<LogLine>.empty(),
        };
    }

    pub fn len() -> usize {
        return _.lines.len();
    }

    pub fn isEmpty() -> bool {
        return _.lines.isEmpty();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.lines.deinit(allocator);
        freeBytes(allocator, _.raw_data);
        _.raw_data = emptyU8Slice();
    }
}

pub fn parseReflogLine(line: []const u8) -> LogLine? {
    const trimmed = std.mem.trimEnd(u8, line, "\r\n");
    if (trimmed.len == 0) return null;
    const sp1 = std.mem.indexOfScalar(u8, trimmed, ' ') orelse return null;
    const prev_dec = ObjectId.fromHex(trimmed[0..sp1]);
    if (!prev_dec.ok) return null;
    const prev_oid = prev_dec.value;

    const rest1 = trimmed[sp1 + 1 ..];
    const sp2 = std.mem.indexOfScalar(u8, rest1, ' ') orelse return null;
    const new_dec = ObjectId.fromHex(rest1[0..sp2]);
    if (!new_dec.ok) return null;
    const new_oid = new_dec.value;

    const rest2 = rest1[sp2 + 1 ..];
    let sig_part = rest2;
    let msg_part: []const u8 = "";
    if (tab_idx := std.mem.indexOfScalar(u8, rest2, '\t')) {
        sig_part = rest2[0..tab_idx];
        msg_part = rest2[tab_idx + 1 ..];
    }
    const sig = ActorSignature.parse(sig_part) orelse return null;
    return LogLine{
        previous_oid: prev_oid,
        new_oid: new_oid,
        signature: sig,
        message: msg_part,
    };
}

pub fn readReflogForName(repo: *const Repository, full_name: []const u8) -> ReferenceLog {
    const alloc = repo.allocator;
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const base_dir = if (eqBytes(full_name, "HEAD")) repo.git_dir else common;
    const logs_dir = gixJoinPath(alloc, base_dir, "logs") orelse return ReferenceLog.empty();
    defer { unsafe { alloc.free(logs_dir); } }
    const log_path = gixJoinPath(alloc, logs_dir, full_name) orelse return ReferenceLog.empty();
    defer { unsafe { alloc.free(log_path); } }

    if (!fsExists(log_path)) return ReferenceLog.empty();
    const raw = fsReadFileSync(alloc, log_path) catch return ReferenceLog.empty();

    let out = ReferenceLog{
        raw_data: raw,
        lines: GixList<LogLine>.empty(),
    };
    let pos: usize = 0;
    while (pos < raw.len) {
        let end = pos;
        while (end < raw.len and raw[end] != '\n') {
            end += 1;
        }
        if (parsed := parseReflogLine(raw[pos..end])) {
            * = out.lines.append(alloc, parsed);
        }
        pos = if (end < raw.len) end + 1 else raw.len;
    }
    return out;
}

pub fn reflogExistsForName(repo: *const Repository, full_name: []const u8) -> bool {
    const alloc = repo.allocator;
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const base_dir = if (eqBytes(full_name, "HEAD")) repo.git_dir else common;
    const logs_dir = gixJoinPath(alloc, base_dir, "logs") orelse return false;
    defer { unsafe { alloc.free(logs_dir); } }
    const log_path = gixJoinPath(alloc, logs_dir, full_name) orelse return false;
    defer { unsafe { alloc.free(log_path); } }
    return fsExists(log_path);
}

// ---------------------------------------------------------------------------
// Low-Level Reference Resolution (mem_refs + loose files + packed-refs)
// ---------------------------------------------------------------------------

pub struct RawRefRecord {
    pub name: []u8,
    pub target: Target,
    pub peeled: ObjectId?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.name);
        _.target.deinit(allocator);
    }
}

pub fn parseLooseRefContent(allocator: std.mem.Allocator, content: []const u8) -> Target? {
    const trimmed = trimAsciiWhitespace(content);
    if (trimmed.len == 0) return null;
    if (startsWith(trimmed, "ref:")) {
        const sym = trimAsciiWhitespace(trimmed[4..]);
        if (sym.len == 0) return null;
        return Target.symbolic(allocator, sym);
    }
    const decoded = ObjectId.fromHex(trimmed);
    if (decoded.ok) {
        return Target.object(decoded.value);
    }
    return null;
}

/// Search `<common_dir>/packed-refs` for `full_name`.
pub fn findInPackedRefs(repo: *const Repository, full_name: []const u8) -> RawRefRecord? {
    const alloc = repo.allocator;
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const packed_path = gixJoinPath(alloc, common, "packed-refs") orelse return null;
    defer { unsafe { alloc.free(packed_path); } }
    if (!fsExists(packed_path)) return null;
    const bytes = fsReadFileSync(alloc, packed_path) catch return null;
    defer { unsafe { alloc.free(bytes); } }

    let pos: usize = 0;
    let matched_oid: ObjectId? = null;
    let peeled_oid: ObjectId? = null;

    while (pos < bytes.len) {
        let end = pos;
        while (end < bytes.len and bytes[end] != '\n') {
            end += 1;
        }
        const line = trimAsciiWhitespace(bytes[pos..end]);
        pos = if (end < bytes.len) end + 1 else bytes.len;

        if (line.len == 0 or line[0] == '#') continue;
        if (line[0] == '^') {
            if (matched_oid != null) {
                const pdec = ObjectId.fromHex(line[1..]);
                if (pdec.ok) peeled_oid = pdec.value;
                break;
            }
            continue;
        }
        if (matched_oid != null) break;

        const sp = std.mem.indexOfScalar(u8, line, ' ') orelse continue;
        const ref_name = line[sp + 1 ..];
        if (eqBytes(ref_name, full_name)) {
            const decoded = ObjectId.fromHex(line[0..sp]);
            if (decoded.ok) {
                matched_oid = decoded.value;
            }
        }
    }

    if (oid := matched_oid) {
        const name_dup = dupBytes(alloc, full_name) orelse return null;
        return RawRefRecord{
            name: name_dup,
            target: Target.object(oid),
            peeled: peeled_oid,
        };
    }
    return null;
}

/// Find a reference by exact full name (e.g. `"HEAD"`, `"refs/heads/main"`).
pub fn findRefExact(repo: *const Repository, full_name: []const u8) -> RawRefRecord? {
    const alloc = repo.allocator;

    // 1. Check in-memory refs
    for (r of repo.mem_refs.slice()) {
        if (eqBytes(r.name, full_name)) {
            const name_dup = dupBytes(alloc, r.name) orelse return null;
            if (r.is_symbolic) {
                const tgt = Target.symbolic(alloc, r.symbolic_target) orelse {
                    unsafe { alloc.free(name_dup); }
                    return null;
                };
                return RawRefRecord{ name: name_dup, target: tgt, peeled: r.peeled_id };
            } else if (oid := r.target_id) {
                return RawRefRecord{ name: name_dup, target: Target.object(oid), peeled: r.peeled_id };
            }
            unsafe { alloc.free(name_dup); }
            return null;
        }
    }

    // 2. Check loose ref file on disk
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const base_dir = if (eqBytes(full_name, "HEAD") or startsWith(full_name, "FETCH_HEAD") or startsWith(full_name, "ORIG_HEAD") or startsWith(full_name, "MERGE_HEAD"))
        repo.git_dir
    else
        common;
    if (loose_path := gixJoinPath(alloc, base_dir, full_name)) {
        defer { unsafe { alloc.free(loose_path); } }
        if (fsExists(loose_path) and !fsIsDirectory(loose_path)) {
            if (content := fsReadFileSync(alloc, loose_path) catch null) {
                defer { unsafe { alloc.free(content); } }
                if (tgt := parseLooseRefContent(alloc, content)) {
                    const name_dup = dupBytes(alloc, full_name) orelse {
                        let t2 = tgt;
                        t2.deinit(alloc);
                        return null;
                    };
                    return RawRefRecord{ name: name_dup, target: tgt, peeled: null };
                }
            }
        }
    }

    // 3. Check packed-refs
    return findInPackedRefs(repo, full_name);
}

/// DWIM partial reference resolution per `gitrevisions(7)` (`<name>`, `refs/<name>`, `refs/tags/<name>`, `refs/heads/<name>`, `refs/remotes/<name>`, `refs/remotes/<name>/HEAD`).
pub fn findRefPartial(repo: *const Repository, partial: []const u8) -> RawRefRecord? {
    if (r := findRefExact(repo, partial)) return r;

    const alloc = repo.allocator;
    const prefixes: [4][]const u8 = [
        "refs/",
        "refs/tags/",
        "refs/heads/",
        "refs/remotes/",
    ];
    for (pfx of prefixes) {
        let buf = ByteBuf.empty();
        * = buf.appendSlice(alloc, pfx);
        * = buf.appendSlice(alloc, partial);
        const found = findRefExact(repo, buf.slice());
        buf.deinit(alloc);
        if (found != null) return found;
    }

    // Try `refs/remotes/<partial>/HEAD`
    let rem_head = ByteBuf.empty();
    * = rem_head.appendSlice(alloc, "refs/remotes/");
    * = rem_head.appendSlice(alloc, partial);
    * = rem_head.appendSlice(alloc, "/HEAD");
    const found_rh = findRefExact(repo, rem_head.slice());
    rem_head.deinit(alloc);
    return found_rh;
}

// ---------------------------------------------------------------------------
// High-Level Reference Handle (mirroring `gix::Reference`)
// ---------------------------------------------------------------------------

pub struct Reference {
    pub full_name: []u8,
    pub target: Target,
    pub peeled: ObjectId?,
    pub repo: *const Repository,

    pub static fn fromRecord(rec: RawRefRecord, repo: *const Repository) -> Reference {
        return Reference{
            full_name: rec.name,
            target: rec.target,
            peeled: rec.peeled,
            repo: repo,
        };
    }

    pub fn name() -> []const u8 {
        return _.full_name;
    }

    pub fn shorthand() -> []const u8 {
        return shortenRefName(_.full_name);
    }

    pub fn category() -> Category? {
        return classifyRefName(_.full_name);
    }

    pub fn isSymbolic() -> bool {
        return _.target.isSymbolic();
    }

    pub fn tryId() -> ObjectId? {
        if (p := _.peeled) return p;
        return _.target.tryId();
    }

    pub fn idHandle() -> Id? {
        const oid = _.tryId() orelse return null;
        return Id.fromId(oid, _.repo);
    }

    /// Follow symbolic reference chain up to 16 hops until a direct object reference is reached.
    pub fn follow() -> ReferenceRefOutRes1 {
        if (!_.isSymbolic()) {
            const name_dup = dupBytes(_.repo.allocator, _.full_name) orelse {
                return .{ ref_out: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
            };
            return .{
                ref_out: Reference{
                    full_name: name_dup,
                    target: Target.object(_.target.oid orelse ObjectId.nullSha1()),
                    peeled: _.peeled,
                    repo: _.repo,
                },
                err: GixError.ok(),
            };
        }

        let cur_target = _.target.symbolic_name;
        let hops: usize = 0;
        let owned_sym: ([]u8)? = null;
        defer if (s := owned_sym) freeBytes(_.repo.allocator, s);

        while (hops < 16) : (hops += 1) {
            const rec = findRefExact(_.repo, cur_target) orelse {
                return .{
                    ref_out: null,
                    err: GixError.withDetail(GixErrorKind.NotFound, "symbolic reference target not found", cur_target),
                };
            };
            if (!rec.target.isSymbolic()) {
                return .{ ref_out: Reference.fromRecord(rec, _.repo), err: GixError.ok() };
            }
            const next_sym = dupBytes(_.repo.allocator, rec.target.symbolic_name) orelse {
                let r2 = rec;
                r2.deinit(_.repo.allocator);
                return .{ ref_out: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
            };
            let r2 = rec;
            r2.deinit(_.repo.allocator);
            if (old := owned_sym) freeBytes(_.repo.allocator, old);
            owned_sym = next_sym;
            cur_target = next_sym;
        }
        return .{
            ref_out: null,
            err: GixError.make(GixErrorKind.CycleDetected, "symbolic reference loop exceeded 16 hops"),
        };
    }

    /// Follow symbolic refs and peel any annotated tags to return the target `ObjectId`.
    pub fn peelToId() -> ReferenceIdRes2 {
        if (p := _.peeled) return .{ id: p, err: GixError.ok() };
        const followed = _.follow();
        if (followed.err.isErr()) return .{ id: null, err: followed.err };
        let direct = followed.ref_out orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "unborn reference") };
        defer direct.deinit();

        const oid = direct.target.tryId() orelse return .{ id: null, err: GixError.make(GixErrorKind.InvalidReference, "missing oid") };
        const obj_res = findObjectDetached(_.repo, oid);
        if (obj_res.err.isErr()) {
            // If object isn't loaded locally, return direct OID
            return .{ id: oid, err: GixError.ok() };
        }
        let obj = Object.fromDetached(obj_res.obj orelse return .{ id: oid, err: GixError.ok() }, _.repo);
        defer obj.deinit();
        if (obj.kind != ObjectKind.Tag) return .{ id: oid, err: GixError.ok() };
        const peeled_res = obj.peelTagsToEnd();
        if (peeled_res.err.isErr()) return .{ id: null, err: peeled_res.err };
        let peeled_obj = peeled_res.object orelse return .{ id: oid, err: GixError.ok() };
        const final_id = peeled_obj.id;
        peeled_obj.deinit();
        return .{ id: final_id, err: GixError.ok() };
    }

    pub fn peelToIdInPlace(*_) -> ReferenceIdRes2 {
        const res = _.peelToId();
        if (res.err.isOk()) {
            _.peeled = res.id;
        }
        return res;
    }

    pub fn peelToObject() -> ObjectResult {
        const id_res = _.peelToId();
        if (id_res.err.isErr()) return ObjectResult.fail(id_res.err);
        const oid = id_res.id orelse return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "missing peeled id"));
        const det_res = findObjectDetached(_.repo, oid);
        if (det_res.err.isErr()) return ObjectResult.fail(det_res.err);
        const det = det_res.obj orelse return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "object not found"));
        return ObjectResult.ok(Object.fromDetached(det, _.repo));
    }

    pub fn peelToTree() -> ReferenceTreeRes3 {
        const obj_res = _.peelToObject();
        if (obj_res.err.isErr()) return .{ tree: null, err: obj_res.err };
        let obj = obj_res.object orelse return .{ tree: null, err: GixError.make(GixErrorKind.NotFound, "object not found") };
        defer obj.deinit();
        const tree_obj_res = obj.peelToKind(ObjectKind.Tree);
        if (tree_obj_res.err.isErr()) return .{ tree: null, err: tree_obj_res.err };
        const tobj = tree_obj_res.object orelse return .{ tree: null, err: GixError.make(GixErrorKind.NotFound, "tree not found") };
        return .{ tree: Tree.init(tobj.id, tobj.data, _.repo), err: GixError.ok() };
    }

    pub fn logExists() -> bool {
        return reflogExistsForName(_.repo, _.full_name);
    }

    pub fn logIter() -> ReferenceLog {
        return readReflogForName(_.repo, _.full_name);
    }

    pub fn remoteName() -> ([]const u8)? {
        if (startsWith(_.full_name, "refs/remotes/")) {
            const rest = _.full_name[13..];
            if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
                return rest[0..slash];
            }
        }
        return null;
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.full_name);
        _.full_name = emptyU8Slice();
        _.target.deinit(_.repo.allocator);
    }
}

// ---------------------------------------------------------------------------
// Reference Transactions & Edits (mirroring `src/reference/edits.rs`)
// ---------------------------------------------------------------------------

pub enum PreviousValueKind {
    Any,
    MustNotExist,
    ExistingMustMatch,
    MustExist,
}

pub struct PreviousValue {
    pub kind: PreviousValueKind,
    pub expected_id: ObjectId?,

    pub static fn any() -> PreviousValue {
        return PreviousValue{ kind: PreviousValueKind.Any, expected_id: null };
    }

    pub static fn mustNotExist() -> PreviousValue {
        return PreviousValue{ kind: PreviousValueKind.MustNotExist, expected_id: null };
    }

    pub static fn mustExist() -> PreviousValue {
        return PreviousValue{ kind: PreviousValueKind.MustExist, expected_id: null };
    }

    pub static fn mustExistAndMatch(oid: ObjectId) -> PreviousValue {
        return PreviousValue{ kind: PreviousValueKind.ExistingMustMatch, expected_id: oid };
    }
}

pub enum ReferenceChangeKind {
    UpdateObject,
    UpdateSymbolic,
    Delete,
}

pub struct ReferenceEdit {
    pub name: []const u8,
    pub change_kind: ReferenceChangeKind,
    pub new_id: ObjectId?,
    pub new_symbolic: []const u8,
    pub expected: PreviousValue,
    pub log_message: []const u8,

    pub static fn updateObject(name: []const u8, new_id: ObjectId, expected: PreviousValue, log_msg: []const u8) -> ReferenceEdit {
        return ReferenceEdit{
            name: name,
            change_kind: ReferenceChangeKind.UpdateObject,
            new_id: new_id,
            new_symbolic: "",
            expected: expected,
            log_message: log_msg,
        };
    }

    pub static fn updateDirect(name: []const u8, new_id: ObjectId, expected: PreviousValue, log_msg: []const u8) -> ReferenceEdit {
        return ReferenceEdit.updateObject(name, new_id, expected, log_msg);
    }

    pub static fn updateSymbolic(name: []const u8, target_ref: []const u8, expected: PreviousValue, log_msg: []const u8) -> ReferenceEdit {
        return ReferenceEdit{
            name: name,
            change_kind: ReferenceChangeKind.UpdateSymbolic,
            new_id: null,
            new_symbolic: target_ref,
            expected: expected,
            log_message: log_msg,
        };
    }

    pub static fn deleteRef(name: []const u8, expected: PreviousValue) -> ReferenceEdit {
        return ReferenceEdit{
            name: name,
            change_kind: ReferenceChangeKind.Delete,
            new_id: null,
            new_symbolic: "",
            expected: expected,
            log_message: "",
        };
    }
}

fn ensureParentDirsForRef(allocator: std.mem.Allocator, file_path: []const u8) {
    const parent = parentDirPath(file_path) orelse return;
    if (fsIsDirectory(parent)) return;
    ensureParentDirsForRef(allocator, parent);
    fsMkdir(parent) catch {};
}

/// Apply a single `ReferenceEdit` to both `repo.mem_refs` and loose ref storage on disk.
pub fn applyReferenceEdit(repo: *Repository, edit: ReferenceEdit) -> GixError {
    const verr = validateRefName(edit.name);
    if (verr.isErr()) return verr;

    const alloc = repo.allocator;
    const existing = findRefExact(repo, edit.name);
    defer if (ex := existing) {
        let ex2 = ex;
        ex2.deinit(alloc);
    }

    // Check previous-value precondition
    switch (edit.expected.kind) {
        .Any => {},
        .MustNotExist => {
            if (existing != null) {
                return GixError.withDetail(GixErrorKind.AlreadyExists, "reference already exists", edit.name);
            }
        },
        .MustExist => {
            if (existing == null) {
                return GixError.withDetail(GixErrorKind.NotFound, "reference does not exist", edit.name);
            }
        },
        .ExistingMustMatch => {
            const ex = existing orelse {
                return GixError.withDetail(GixErrorKind.NotFound, "reference does not exist", edit.name);
            };
            const want = edit.expected.expected_id orelse return GixError.make(GixErrorKind.InvalidInput, "missing expected oid");
            const got = ex.target.tryId() orelse return GixError.make(GixErrorKind.InvalidReference, "reference is symbolic");
            if (!got.eql(want)) {
                return GixError.withDetail(GixErrorKind.Locked, "reference target did not match expected oid", edit.name);
            }
        },
    }

    // Remove existing mem_ref entry if present
    let idx: usize = 0;
    while (idx < repo.mem_refs.len_val) {
        if (eqBytes(repo.mem_refs.ptr[idx].name, edit.name)) {
            freeBytes(alloc, repo.mem_refs.ptr[idx].name);
            freeBytes(alloc, repo.mem_refs.ptr[idx].symbolic_target);
            let j = idx;
            while (j + 1 < repo.mem_refs.len_val) : (j += 1) {
                repo.mem_refs.ptr[j] = repo.mem_refs.ptr[j + 1];
            }
            repo.mem_refs.len_val -= 1;
        } else {
            idx += 1;
        }
    }

    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    const base_dir = if (eqBytes(edit.name, "HEAD")) repo.git_dir else common;
    const disk_path = gixJoinPath(alloc, base_dir, edit.name);
    defer if (dp := disk_path) unsafe { alloc.free(dp); }

    switch (edit.change_kind) {
        .Delete => {
            if (dp := disk_path) {
                if (fsExists(dp)) fsRemove(dp) catch {};
            }
            return GixError.ok();
        },
        .UpdateObject => {
            const oid = edit.new_id orelse return GixError.make(GixErrorKind.InvalidInput, "missing target oid");
            const name_dup = dupBytes(alloc, edit.name) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
            if (!repo.mem_refs.append(alloc, MemRefEntry{
                name: name_dup,
                is_symbolic: false,
                symbolic_target: emptyU8Slice(),
                target_id: oid,
                peeled_id: null,
            })) {
                unsafe { alloc.free(name_dup); }
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
            if (dp := disk_path) {
                if (fsIsDirectory(base_dir)) {
                    ensureParentDirsForRef(alloc, dp);
                    let hex_buf: [65]u8 = undefined;
                    const hex = oid.toHexInto(hex_buf[0..64]);
                    hex_buf[hex.len] = '\n';
                    fsWriteFileSync(dp, hex_buf[0 .. hex.len + 1]) catch {};
                }
            }
            return GixError.ok();
        },
        .UpdateSymbolic => {
            const name_dup = dupBytes(alloc, edit.name) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
            const sym_dup = dupBytes(alloc, edit.new_symbolic) orelse {
                unsafe { alloc.free(name_dup); }
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            };
            if (!repo.mem_refs.append(alloc, MemRefEntry{
                name: name_dup,
                is_symbolic: true,
                symbolic_target: sym_dup,
                target_id: null,
                peeled_id: null,
            })) {
                unsafe { alloc.free(name_dup); }
                unsafe { alloc.free(sym_dup); }
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
            if (dp := disk_path) {
                if (fsIsDirectory(base_dir)) {
                    ensureParentDirsForRef(alloc, dp);
                    let content = ByteBuf.empty();
                    defer content.deinit(alloc);
                    * = content.appendSlice(alloc, "ref: ");
                    * = content.appendSlice(alloc, edit.new_symbolic);
                    * = content.append(alloc, '\n');
                    fsWriteFileSync(dp, content.slice()) catch {};
                }
            }
            return GixError.ok();
        },
    }
}

pub fn applyReferenceEdits(repo: *Repository, edits: []const ReferenceEdit) -> GixError {
    for (ed of edits) {
        const err = applyReferenceEdit(repo, ed);
        if (err.isErr()) return err;
    }
    return GixError.ok();
}

// ---------------------------------------------------------------------------
// References Platform & Iteration (mirroring `src/reference/iter.rs`)
// ---------------------------------------------------------------------------

pub struct ReferenceList {
    pub refs: GixList<Reference>,

    pub static fn empty() -> ReferenceList {
        return ReferenceList{ refs: GixList<Reference>.empty() };
    }

    pub fn len() -> usize {
        return _.refs.len();
    }

    pub fn isEmpty() -> bool {
        return _.refs.isEmpty();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (r of _.refs.sliceMut()) {
            r.deinit();
        }
        _.refs.deinit(allocator);
    }
}

pub struct ReferencesPlatform {
    pub repo: *const Repository,

    pub static fn fromRepo(repo: *const Repository) -> ReferencesPlatform {
        return ReferencesPlatform{ repo: repo };
    }

    pub fn prefixed(prefix: []const u8) -> ReferenceList {
        const alloc = _.repo.allocator;
        let out = ReferenceList.empty();

        // 1. Collect matching in-memory refs
        for (r of _.repo.mem_refs.slice()) {
            if (prefix.len > 0 and !startsWith(r.name, prefix)) continue;
            const name_dup = dupBytes(alloc, r.name) orelse continue;
            if (r.is_symbolic) {
                if (tgt := Target.symbolic(alloc, r.symbolic_target)) {
                    * = out.refs.append(alloc, Reference{
                        full_name: name_dup,
                        target: tgt,
                        peeled: r.peeled_id,
                        repo: _.repo,
                    });
                } else {
                    unsafe { alloc.free(name_dup); }
                }
            } else if (oid := r.target_id) {
                * = out.refs.append(alloc, Reference{
                    full_name: name_dup,
                    target: Target.object(oid),
                    peeled: r.peeled_id,
                    repo: _.repo,
                });
            } else {
                unsafe { alloc.free(name_dup); }
            }
        }

        // 2. Collect matching packed-refs not already in out
        const common: []const u8 = _.repo.common_dir orelse _.repo.git_dir;
        if (packed_path := gixJoinPath(alloc, common, "packed-refs")) {
            defer { unsafe { alloc.free(packed_path); } }
            if (fsExists(packed_path)) {
                if (bytes := fsReadFileSync(alloc, packed_path) catch null) {
                    defer { unsafe { alloc.free(bytes); } }
                    let pos: usize = 0;
                    while (pos < bytes.len) {
                        let end = pos;
                        while (end < bytes.len and bytes[end] != '\n') {
                            end += 1;
                        }
                        const line = trimAsciiWhitespace(bytes[pos..end]);
                        pos = if (end < bytes.len) end + 1 else bytes.len;
                        if (line.len == 0 or line[0] == '#' or line[0] == '^') continue;
                        const sp = std.mem.indexOfScalar(u8, line, ' ') orelse continue;
                        const rname = line[sp + 1 ..];
                        if (prefix.len > 0 and !startsWith(rname, prefix)) continue;

                        let seen = false;
                        for (ex of out.refs.slice()) {
                            if (eqBytes(ex.full_name, rname)) {
                                seen = true;
                                break;
                            }
                        }
                        if (seen) continue;
                        const decoded = ObjectId.fromHex(line[0..sp]);
                        if (decoded.ok) {
                            const oid = decoded.value;
                            const nd = dupBytes(alloc, rname) orelse continue;
                            * = out.refs.append(alloc, Reference{
                                full_name: nd,
                                target: Target.object(oid),
                                peeled: null,
                                repo: _.repo,
                            });
                        }
                    }
                }
            }
        }

        return out;
    }

    pub fn all() -> ReferenceList {
        return _.prefixed("");
    }

    pub fn localBranches() -> ReferenceList {
        return _.prefixed("refs/heads/");
    }

    pub fn remoteBranches() -> ReferenceList {
        return _.prefixed("refs/remotes/");
    }

    pub fn tags() -> ReferenceList {
        return _.prefixed("refs/tags/");
    }

    pub fn notes() -> ReferenceList {
        return _.prefixed("refs/notes/");
    }
}

// Named result structs for optional fields
pub struct ReferenceRefOutRes1 {
    pub ref_out: Reference?,
    pub err: GixError,
}

pub struct ReferenceIdRes2 {
    pub id: ObjectId?,
    pub err: GixError,
}

pub struct ReferenceTreeRes3 {
    pub tree: Tree?,
    pub err: GixError,
}
