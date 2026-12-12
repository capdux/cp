// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Commit object parsing, encoding, trailers, Ancestors traversal, Describe, and signature inspection.
// Ported from `src/commit/{mod,sign,verify}.rs` and `src/object/commit.rs`.

const std = @import("std");
import { Kind as HashKind, ObjectId, Prefix } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    ObjectDetached,
    Repository,
    Id,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    ActorSignature,
    Object,
    findObjectDetached,
} from "./object_core.cp";
import { Tree } from "./object_tree.cp";
import { ReferencesPlatform } from "./reference.cp";

// ---------------------------------------------------------------------------
// Commit Parsing & Encoding
// ---------------------------------------------------------------------------

pub struct ExtraHeader {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct ParsedCommit {
    pub tree_id: ObjectId,
    pub parents: GixList<ObjectId>,
    pub author: ActorSignature?,
    pub committer: ActorSignature?,
    pub encoding: ([]const u8)?,
    pub gpgsig: ([]u8)?,
    pub extra_headers: GixList<ExtraHeader>,
    pub message: []const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.parents.deinit(allocator);
        _.extra_headers.deinit(allocator);
        if (sig := _.gpgsig) freeBytes(allocator, sig);
        _.gpgsig = null;
    }
}

pub fn parseCommitData(allocator: std.mem.Allocator, data: []const u8) -> ParsedCommit? {
    let tree_id: ObjectId? = null;
    let parents = GixList<ObjectId>.empty();
    let author: ActorSignature? = null;
    let committer: ActorSignature? = null;
    let encoding: ([]const u8)? = null;
    let gpgsig_buf = ByteBuf.empty();
    let has_gpgsig = false;
    let extra = GixList<ExtraHeader>.empty();

    let pos: usize = 0;
    let msg_start: usize = data.len;
    let in_gpgsig = false;

    while (pos < data.len) {
        let end = pos;
        while (end < data.len and data[end] != '\n') {
            end += 1;
        }
        const line = data[pos..end];
        pos = if (end < data.len) end + 1 else data.len;

        if (line.len == 0) {
            msg_start = pos;
            break;
        }

        if (line[0] == ' ') {
            // Multi-line header continuation (e.g. gpgsig)
            if (in_gpgsig) {
                * = gpgsig_buf.append(allocator, '\n');
                * = gpgsig_buf.appendSlice(allocator, line[1..]);
            }
            continue;
        }
        in_gpgsig = false;

        if (startsWith(line, "tree ")) {
            const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[5..]));
            if (decoded.isOk()) tree_id = decoded.id;
        } else if (startsWith(line, "parent ")) {
            const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[7..]));
            if (decoded.isOk()) {
                if (pid := decoded.id) {
                    * = parents.append(allocator, pid);
                }
            }
        } else if (startsWith(line, "author ")) {
            author = ActorSignature.parse(line[7..]);
        } else if (startsWith(line, "committer ")) {
            committer = ActorSignature.parse(line[10..]);
        } else if (startsWith(line, "encoding ")) {
            encoding = line[9..];
        } else if (startsWith(line, "gpgsig ")) {
            in_gpgsig = true;
            has_gpgsig = true;
            * = gpgsig_buf.appendSlice(allocator, line[7..]);
        } else if (sp := std.mem.indexOfScalar(u8, line, ' ')) {
            * = extra.append(allocator, ExtraHeader{
                name: line[0..sp],
                value: line[sp + 1 ..],
            });
        }
    }

    const tid = tree_id orelse {
        parents.deinit(allocator);
        extra.deinit(allocator);
        gpgsig_buf.deinit(allocator);
        return null;
    };

    let gpgsig_out: ([]u8)? = null;
    if (has_gpgsig) {
        gpgsig_out = dupBytes(allocator, gpgsig_buf.slice());
    }
    gpgsig_buf.deinit(allocator);

    return ParsedCommit{
        tree_id: tid,
        parents: parents,
        author: author,
        committer: committer,
        encoding: encoding,
        gpgsig: gpgsig_out,
        extra_headers: extra,
        message: if (msg_start <= data.len) data[msg_start..] else "",
    };
}

pub fn encodeCommitBytes(
    allocator: std.mem.Allocator,
    tree_id: ObjectId,
    parents: []const ObjectId,
    author: ActorSignature,
    committer: ActorSignature,
    message: []const u8,
    encoding: ([]const u8)?,
) -> ([]u8)? {
    let buf = ByteBuf.empty();
    let hex_buf: [64]u8 = undefined;

    const tree_hex = tree_id.toHexInto(&hex_buf);
    if (!buf.appendSlice(allocator, "tree ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, tree_hex)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }

    for (p of parents) {
        const p_hex = p.toHexInto(&hex_buf);
        if (!buf.appendSlice(allocator, "parent ")) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, p_hex)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    }

    const auth_str = author.format(allocator) orelse { buf.deinit(allocator); return null; };
    defer allocator.free(auth_str);
    if (!buf.appendSlice(allocator, "author ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, auth_str)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }

    const comm_str = committer.format(allocator) orelse { buf.deinit(allocator); return null; };
    defer allocator.free(comm_str);
    if (!buf.appendSlice(allocator, "committer ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, comm_str)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }

    if (enc := encoding) {
        if (!buf.appendSlice(allocator, "encoding ")) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, enc)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    }

    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, message)) { buf.deinit(allocator); return null; }

    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// Commit Message & Trailers
// ---------------------------------------------------------------------------

pub struct Trailer {
    pub token: []const u8,
    pub value: []const u8,
}

pub struct CommitMessage {
    pub raw: []const u8,

    pub static fn fromBytes(raw: []const u8) -> CommitMessage {
        return CommitMessage{ raw: raw };
    }

    pub fn summary() -> []const u8 {
        if (nl := std.mem.indexOfScalar(u8, _.raw, '\n')) {
            return std.mem.trimRight(u8, _.raw[0..nl], "\r");
        }
        return std.mem.trimRight(u8, _.raw, "\r");
    }

    pub fn body() -> ([]const u8)? {
        const nl = std.mem.indexOfScalar(u8, _.raw, '\n') orelse return null;
        const rest = std.mem.trimLeft(u8, _.raw[nl + 1 ..], "\r\n");
        if (rest.len == 0) return null;
        return rest;
    }

    pub fn trailers(allocator: std.mem.Allocator) -> GixList<Trailer> {
        let out = GixList<Trailer>.empty();
        const trimmed = std.mem.trimRight(u8, _.raw, " \t\r\n");
        if (trimmed.len == 0) return out;

        // Find last paragraph
        let para_start: usize = 0;
        if (sep := std.mem.lastIndexOf(u8, trimmed, "\n\n")) {
            para_start = sep + 2;
        }
        const para = trimmed[para_start..];
        let pos: usize = 0;
        while (pos < para.len) {
            let end = pos;
            while (end < para.len and para[end] != '\n') {
                end += 1;
            }
            const line = std.mem.trimRight(u8, para[pos..end], "\r");
            pos = if (end < para.len) end + 1 else para.len;
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                if (colon > 0) {
                    const tok = trimAsciiWhitespace(line[0..colon]);
                    const val = trimAsciiWhitespace(line[colon + 1 ..]);
                    if (tok.len > 0 and std.mem.indexOfScalar(u8, tok, ' ') == null) {
                        * = out.append(allocator, Trailer{ token: tok, value: val });
                    }
                }
            }
        }
        return out;
    }
}

// ---------------------------------------------------------------------------
// Commit Handle (mirroring `gix::Commit`)
// ---------------------------------------------------------------------------

pub struct Commit {
    pub id: ObjectId,
    pub data: []u8,
    pub repo: *const Repository,

    pub static fn init(id: ObjectId, data: []u8, repo: *const Repository) -> Commit {
        return Commit{ id: id, data: data, repo: repo };
    }

    pub fn decode() -> ParsedCommit? {
        return parseCommitData(_.repo.allocator, _.data);
    }

    pub fn treeId() -> ObjectId? {
        let pos: usize = 0;
        while (pos < _.data.len) {
            let end = pos;
            while (end < _.data.len and _.data[end] != '\n') {
                end += 1;
            }
            const line = _.data[pos..end];
            if (line.len == 0) break;
            if (startsWith(line, "tree ")) {
                const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[5..]));
                if (decoded.isOk()) return decoded.id;
            }
            pos = if (end < _.data.len) end + 1 else _.data.len;
        }
        return null;
    }

    pub fn tree() -> CommitTreeRes1 {
        const tid = _.treeId() orelse return .{
            tree: null,
            err: GixError.make(GixErrorKind.InvalidObject, "commit missing tree id"),
        };
        const res = findObjectDetached(_.repo, tid);
        if (res.err.isErr()) return .{ tree: null, err: res.err };
        const det = res.obj orelse return .{ tree: null, err: GixError.make(GixErrorKind.NotFound, "tree object not found") };
        if (det.kind != ObjectKind.Tree) {
            freeBytes(_.repo.allocator, det.data);
            return .{ tree: null, err: GixError.make(GixErrorKind.ObjectKindMismatch, "expected tree object") };
        }
        return .{ tree: Tree.init(det.id, det.data, _.repo), err: GixError.ok() };
    }

    pub fn parentIds(allocator: std.mem.Allocator) -> GixList<ObjectId> {
        let out = GixList<ObjectId>.empty();
        let pos: usize = 0;
        while (pos < _.data.len) {
            let end = pos;
            while (end < _.data.len and _.data[end] != '\n') {
                end += 1;
            }
            const line = _.data[pos..end];
            if (line.len == 0) break;
            if (startsWith(line, "parent ")) {
                const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[7..]));
                if (decoded.isOk()) {
                    if (pid := decoded.id) {
                        * = out.append(allocator, pid);
                    }
                }
            }
            pos = if (end < _.data.len) end + 1 else _.data.len;
        }
        return out;
    }

    pub fn firstParentId() -> ObjectId? {
        let pos: usize = 0;
        while (pos < _.data.len) {
            let end = pos;
            while (end < _.data.len and _.data[end] != '\n') {
                end += 1;
            }
            const line = _.data[pos..end];
            if (line.len == 0) break;
            if (startsWith(line, "parent ")) {
                const decoded = ObjectId.fromHex(trimAsciiWhitespace(line[7..]));
                if (decoded.isOk()) return decoded.id;
            }
            pos = if (end < _.data.len) end + 1 else _.data.len;
        }
        return null;
    }

    pub fn author() -> ActorSignature? {
        let pos: usize = 0;
        while (pos < _.data.len) {
            let end = pos;
            while (end < _.data.len and _.data[end] != '\n') {
                end += 1;
            }
            const line = _.data[pos..end];
            if (line.len == 0) break;
            if (startsWith(line, "author ")) return ActorSignature.parse(line[7..]);
            pos = if (end < _.data.len) end + 1 else _.data.len;
        }
        return null;
    }

    pub fn committer() -> ActorSignature? {
        let pos: usize = 0;
        while (pos < _.data.len) {
            let end = pos;
            while (end < _.data.len and _.data[end] != '\n') {
                end += 1;
            }
            const line = _.data[pos..end];
            if (line.len == 0) break;
            if (startsWith(line, "committer ")) return ActorSignature.parse(line[10..]);
            pos = if (end < _.data.len) end + 1 else _.data.len;
        }
        return null;
    }

    pub fn timeSeconds() -> i64 {
        if (c := _.committer()) return c.time_seconds;
        if (a := _.author()) return a.time_seconds;
        return 0;
    }

    pub fn messageRaw() -> []const u8 {
        if (sep := std.mem.indexOf(u8, _.data, "\n\n")) {
            return _.data[sep + 2 ..];
        }
        return "";
    }

    pub fn message() -> CommitMessage {
        return CommitMessage.fromBytes(_.messageRaw());
    }

    pub fn summary() -> []const u8 {
        return _.message().summary();
    }

    pub fn body() -> ([]const u8)? {
        return _.message().body();
    }

    pub fn idHandle() -> Id {
        return Id.fromId(_.id, _.repo);
    }

    pub fn shortId() -> Prefix {
        return _.idHandle().shorten();
    }

    pub fn ancestors() -> Ancestors {
        return Ancestors.fromTip(_.repo, _.id);
    }

    pub fn describe() -> DescribePlatform {
        return DescribePlatform.init(_.repo, _.id);
    }

    pub fn detach() -> ObjectDetached {
        return ObjectDetached.init(_.id, ObjectKind.Commit, _.data);
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.data);
        _.data = emptyU8Slice();
    }
}

// ---------------------------------------------------------------------------
// Ancestors Traversal (mirroring `gix::revision::walk::Platform` / `Commit::ancestors`)
// ---------------------------------------------------------------------------

pub enum AncestorsSorting {
    BreadthFirst,
    ByCommitTime,
    ByCommitTimeCutoff,
}

pub struct AncestorInfo {
    pub id: ObjectId,
    pub commit_time: i64,
    pub parent_count: usize,
    pub first_parent: ObjectId?,
}

pub struct Ancestors {
    pub repo: *const Repository,
    pub tips: GixList<ObjectId>,
    pub hidden: GixList<ObjectId>,
    pub sorting: AncestorsSorting,
    pub first_parent_only: bool,
    pub cutoff_time: i64?,

    pub static fn fromTip(repo: *const Repository, tip: ObjectId) -> Ancestors {
        let tips = GixList<ObjectId>.empty();
        * = tips.append(repo.allocator, tip);
        return Ancestors{
            repo: repo,
            tips: tips,
            hidden: GixList<ObjectId>.empty(),
            sorting: AncestorsSorting.BreadthFirst,
            first_parent_only: false,
            cutoff_time: null,
        };
    }

    pub static fn fromTips(repo: *const Repository, tips_slice: []const ObjectId) -> Ancestors {
        let tips = GixList<ObjectId>.empty();
        for (t of tips_slice) {
            * = tips.append(repo.allocator, t);
        }
        return Ancestors{
            repo: repo,
            tips: tips,
            hidden: GixList<ObjectId>.empty(),
            sorting: AncestorsSorting.BreadthFirst,
            first_parent_only: false,
            cutoff_time: null,
        };
    }

    pub fn withSorting(*_, sorting: AncestorsSorting) -> Ancestors {
        _.sorting = sorting;
        return _.*;
    }

    pub fn withFirstParentOnly(*_, enable: bool) -> Ancestors {
        _.first_parent_only = enable;
        return _.*;
    }

    pub fn withHidden(*_, hidden_ids: []const ObjectId) -> Ancestors {
        for (h of hidden_ids) {
            * = _.hidden.append(_.repo.allocator, h);
        }
        return _.*;
    }

    pub fn withCutoffTime(*_, ts: i64) -> Ancestors {
        _.sorting = AncestorsSorting.ByCommitTimeCutoff;
        _.cutoff_time = ts;
        return _.*;
    }

    /// Collect reachable ancestor commits in configured traversal order.
    pub fn collect(allocator: std.mem.Allocator) -> CommitCollectRes {
        let visited = GixList<ObjectId>.empty();
        defer visited.deinit(allocator);

        // Pre-mark hidden commits and their ancestors as visited
        let hide_queue = GixList<ObjectId>.empty();
        defer hide_queue.deinit(allocator);
        for (h of _.hidden.slice()) {
            * = hide_queue.append(allocator, h);
            * = visited.append(allocator, h);
        }
        let hq_idx: usize = 0;
        while (hq_idx < hide_queue.len_val) : (hq_idx += 1) {
            const cur = hide_queue.ptr[hq_idx];
            const res = findObjectDetached(_.repo, cur);
            if (res.err.isErr()) continue;
            if (det := res.obj) {
                let c = Commit.init(det.id, det.data, _.repo);
                let pids = c.parentIds(allocator);
                for (p of pids.slice()) {
                    let seen = false;
                    for (v of visited.slice()) {
                        if (v.eql(p)) { seen = true; break; }
                    }
                    if (!seen) {
                        * = visited.append(allocator, p);
                        * = hide_queue.append(allocator, p);
                    }
                }
                pids.deinit(allocator);
                c.deinit();
            }
        }

        // BFS / commit-time traversal from tips
        let out = GixList<AncestorInfo>.empty();
        let queue = GixList<ObjectId>.empty();
        defer queue.deinit(allocator);

        for (t of _.tips.slice()) {
            let seen = false;
            for (v of visited.slice()) {
                if (v.eql(t)) { seen = true; break; }
            }
            if (!seen) {
                * = visited.append(allocator, t);
                * = queue.append(allocator, t);
            }
        }

        let q_idx: usize = 0;
        while (q_idx < queue.len_val) : (q_idx += 1) {
            const cur_id = queue.ptr[q_idx];
            const res = findObjectDetached(_.repo, cur_id);
            if (res.err.isErr()) {
                return .{ commits: out, err: res.err };
            }
            const det = res.obj orelse continue;
            let c = Commit.init(det.id, det.data, _.repo);
            const ctime = c.timeSeconds();
            let pids = c.parentIds(allocator);
            const first_p: ObjectId? = if (pids.len() > 0) pids.ptr[0] else null;

            let skip_cutoff = false;
            if (cutoff := _.cutoff_time) {
                if (ctime < cutoff) skip_cutoff = true;
            }
            if (!skip_cutoff) {
                * = out.append(allocator, AncestorInfo{
                    id: cur_id,
                    commit_time: ctime,
                    parent_count: pids.len(),
                    first_parent: first_p,
                });

                let pi: usize = 0;
                while (pi < pids.len_val) : (pi += 1) {
                    if (_.first_parent_only and pi > 0) break;
                    const p = pids.ptr[pi];
                    let seen = false;
                    for (v of visited.slice()) {
                        if (v.eql(p)) { seen = true; break; }
                    }
                    if (!seen) {
                        * = visited.append(allocator, p);
                        * = queue.append(allocator, p);
                    }
                }
            }
            pids.deinit(allocator);
            c.deinit();
        }

        // If ByCommitTime sorting requested, sort descending by commit_time
        if (_.sorting == AncestorsSorting.ByCommitTime or _.sorting == AncestorsSorting.ByCommitTimeCutoff) {
            let i: usize = 1;
            while (i < out.len_val) : (i += 1) {
                const key = out.ptr[i];
                let j: usize = i;
                while (j > 0 and out.ptr[j - 1].commit_time < key.commit_time) : (j -= 1) {
                    out.ptr[j] = out.ptr[j - 1];
                }
                out.ptr[j] = key;
            }
        }

        return .{ commits: out, err: GixError.ok() };
    }

    pub fn deinit(*_) {
        _.tips.deinit(_.repo.allocator);
        _.hidden.deinit(_.repo.allocator);
    }
}

// ---------------------------------------------------------------------------
// Commit Describe (mirroring `src/commit/mod.rs` describe)
// ---------------------------------------------------------------------------

pub enum DescribeSelectRef {
    AnnotatedTags,
    AllTags,
    AllRefs,
}

pub struct DescribeFormat {
    pub name: ([]u8)?,
    pub depth: usize,
    pub id: ObjectId,
    pub hex_len: usize,
    pub dirty_suffix: ([]const u8)?,
    pub long_format: bool,

    pub fn toString(allocator: std.mem.Allocator) -> ([]u8)? {
        let buf = ByteBuf.empty();
        let hex_buf: [64]u8 = undefined;
        const full_hex = _.id.toHexInto(&hex_buf);
        const abbrev_len = if (_.hex_len < full_hex.len) _.hex_len else full_hex.len;
        const short_hex = full_hex[0..abbrev_len];

        if (n := _.name) {
            if (!buf.appendSlice(allocator, n)) { buf.deinit(allocator); return null; }
            if (_.depth > 0 or _.long_format) {
                let d_buf: [32]u8 = undefined;
                const d_str = std.fmt.bufPrint(&d_buf, "-{d}-g", .{_.depth}) catch {
                    buf.deinit(allocator);
                    return null;
                };
                if (!buf.appendSlice(allocator, d_str)) { buf.deinit(allocator); return null; }
                if (!buf.appendSlice(allocator, short_hex)) { buf.deinit(allocator); return null; }
            }
        } else {
            if (!buf.appendSlice(allocator, short_hex)) { buf.deinit(allocator); return null; }
        }

        if (dirty := _.dirty_suffix) {
            if (!buf.appendSlice(allocator, dirty)) { buf.deinit(allocator); return null; }
        }

        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (n := _.name) freeBytes(allocator, n);
        _.name = null;
    }
}

pub struct DescribePlatform {
    pub repo: *const Repository,
    pub commit_id: ObjectId,
    pub select_ref: DescribeSelectRef,
    pub first_parent: bool,
    pub id_as_fallback: bool,
    pub max_candidates: usize,
    pub long_format: bool,
    pub dirty_suffix: ([]const u8)?,

    pub static fn init(repo: *const Repository, commit_id: ObjectId) -> DescribePlatform {
        return DescribePlatform{
            repo: repo,
            commit_id: commit_id,
            select_ref: DescribeSelectRef.AnnotatedTags,
            first_parent: false,
            id_as_fallback: false,
            max_candidates: 10,
            long_format: false,
            dirty_suffix: null,
        };
    }

    pub fn names(select: DescribeSelectRef) -> DescribePlatform {
        let out = _.*;
        out.select_ref = select;
        return out;
    }

    pub fn traverseFirstParent(enable: bool) -> DescribePlatform {
        let out = _.*;
        out.first_parent = enable;
        return out;
    }

    pub fn idAsFallback(enable: bool) -> DescribePlatform {
        let out = _.*;
        out.id_as_fallback = enable;
        return out;
    }

    pub fn maxCandidates(max: usize) -> DescribePlatform {
        let out = _.*;
        out.max_candidates = max;
        return out;
    }

    pub fn withLongFormat(enable: bool) -> DescribePlatform {
        let out = _.*;
        out.long_format = enable;
        return out;
    }

    /// Resolve the nearest matching tag/ref to `commit_id` via BFS over parents.
    pub fn format(allocator: std.mem.Allocator) -> CommitFmtRes2 {
        const refs_plat = ReferencesPlatform.fromRepo(_.repo);
        let ref_list = switch (_.select_ref) {
            .AnnotatedTags, .AllTags => refs_plat.tags(),
            .AllRefs => refs_plat.all(),
        };
        defer ref_list.deinit(allocator);

        const hex_len: usize = _.repo.config.hex_len orelse 7;

        let walk = Ancestors.fromTip(_.repo, _.commit_id);
        walk.first_parent_only = _.first_parent;
        const collected = walk.collect(allocator);
        walk.deinit();
        if (collected.err.isErr()) {
            let cl = collected.commits;
            cl.deinit(allocator);
            return .{ fmt: null, err: collected.err };
        }
        let commits = collected.commits;
        defer commits.deinit(allocator);

        let depth: usize = 0;
        while (depth < commits.len_val) : (depth += 1) {
            const cid = commits.ptr[depth].id;
            for (r of ref_list.refs.slice()) {
                const peeled = r.peelToId();
                if (peeled.err.isErr()) continue;
                if (rid := peeled.id) {
                    if (rid.eql(cid)) {
                        const short_name = dupBytes(allocator, r.shorthand()) orelse {
                            return .{ fmt: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
                        };
                        return .{
                            fmt: DescribeFormat{
                                name: short_name,
                                depth: depth,
                                id: _.commit_id,
                                hex_len: hex_len,
                                dirty_suffix: _.dirty_suffix,
                                long_format: _.long_format,
                            },
                            err: GixError.ok(),
                        };
                    }
                }
            }
        }

        if (_.id_as_fallback) {
            return .{
                fmt: DescribeFormat{
                    name: null,
                    depth: 0,
                    id: _.commit_id,
                    hex_len: hex_len,
                    dirty_suffix: _.dirty_suffix,
                    long_format: _.long_format,
                },
                err: GixError.ok(),
            };
        }

        return .{
            fmt: null,
            err: GixError.make(GixErrorKind.NotFound, "no matching tag or reference found for describe"),
        };
    }
}

// ---------------------------------------------------------------------------
// Commit Signing & Verification Primitives (mirroring `src/commit/{sign,verify}.rs`)
// ---------------------------------------------------------------------------

pub enum SignatureFormat {
    OpenPgp,
    X509,
    Ssh,
}

pub enum VerifyStatus {
    NoSignature,
    ValidFormat,
    InvalidFormat,
}

pub struct VerifyOutcome {
    pub status: VerifyStatus,
    pub format: SignatureFormat?,
    pub signature: ([]u8)?,

    pub fn isSigned() -> bool {
        return _.status != VerifyStatus.NoSignature;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.signature) freeBytes(allocator, s);
        _.signature = null;
    }
}

/// Extract the unsigned commit payload (commit bytes with `gpgsig` header removed).
pub fn extractUnsignedCommitPayload(allocator: std.mem.Allocator, commit_data: []const u8) -> ([]u8)? {
    let out = ByteBuf.empty();
    let pos: usize = 0;
    let skipping_sig = false;
    let in_body = false;

    while (pos < commit_data.len) {
        let end = pos;
        while (end < commit_data.len and commit_data[end] != '\n') {
            end += 1;
        }
        const line = commit_data[pos..end];
        const has_nl = end < commit_data.len;
        pos = if (has_nl) end + 1 else commit_data.len;

        if (!in_body) {
            if (line.len == 0) {
                in_body = true;
                skipping_sig = false;
            } else if (startsWith(line, "gpgsig ")) {
                skipping_sig = true;
                continue;
            } else if (skipping_sig and line[0] == ' ') {
                continue;
            } else {
                skipping_sig = false;
            }
        }
        if (!out.appendSlice(allocator, line)) { out.deinit(allocator); return null; }
        if (has_nl) {
            if (!out.append(allocator, '\n')) { out.deinit(allocator); return null; }
        }
    }
    const res = dupBytes(allocator, out.slice());
    out.deinit(allocator);
    return res;
}

/// Inspect a commit's embedded signature block and classify its format (PGP / SSH / X.509).
pub fn inspectCommitSignature(allocator: std.mem.Allocator, commit_data: []const u8) -> VerifyOutcome {
    let parsed_opt = parseCommitData(allocator, commit_data);
    if (parsed_opt == null) {
        return VerifyOutcome{ status: VerifyStatus.NoSignature, format: null, signature: null };
    }
    let parsed = parsed_opt orelse unreachable;
    const sig_opt = parsed.gpgsig;
    parsed.gpgsig = null;
    parsed.deinit(allocator);

    const sig = sig_opt orelse {
        return VerifyOutcome{ status: VerifyStatus.NoSignature, format: null, signature: null };
    };

    if (startsWith(sig, "-----BEGIN PGP SIGNATURE-----")) {
        return VerifyOutcome{ status: VerifyStatus.ValidFormat, format: SignatureFormat.OpenPgp, signature: sig };
    }
    if (startsWith(sig, "-----BEGIN SSH SIGNATURE-----")) {
        return VerifyOutcome{ status: VerifyStatus.ValidFormat, format: SignatureFormat.Ssh, signature: sig };
    }
    if (startsWith(sig, "-----BEGIN SIGNED MESSAGE-----") or startsWith(sig, "-----BEGIN PKCS7-----")) {
        return VerifyOutcome{ status: VerifyStatus.ValidFormat, format: SignatureFormat.X509, signature: sig };
    }
    return VerifyOutcome{ status: VerifyStatus.InvalidFormat, format: null, signature: sig };
}

// Named result structs for optional fields
pub struct CommitTreeRes1 {
    pub tree: Tree?,
    pub err: GixError,
}

pub struct CommitFmtRes2 {
    pub fmt: DescribeFormat?,
    pub err: GixError,
}

pub struct CommitCollectRes {
    pub commits: GixList<AncestorInfo>,
    pub err: GixError,
}
