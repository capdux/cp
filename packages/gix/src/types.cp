// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Core types, handles, errors, Id, Progress, Interrupt, InProgress, Shallow, Env, and Repository/ThreadSafeRepository definitions.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Kind as HashKind,
    ObjectId,
    Oid,
    Prefix,
    Ordering,
    EMPTY_BLOB_SHA1,
    EMPTY_TREE_SHA1,
    EMPTY_BLOB_SHA256,
    EMPTY_TREE_SHA256,
    NULL_SHA1_BYTES,
    NULL_SHA256_BYTES,
    hexEncode,
    hexDecode,
    compareBytes,
} from "gix-hash";
import {
    Trust,
    Permission,
    ReadWrite,
    ReadOnly,
    Access,
} from "gix-sec";

// ---------------------------------------------------------------------------
// Generic list & byte buffer utilities
// ---------------------------------------------------------------------------

pub fn emptyU8Slice() -> []u8 {
    let empty: [0]u8 = [];
    return empty[0..0];
}

pub struct GixList<T> {
    pub ptr: []T,
    pub len_val: usize,
    pub cap: usize,

    pub static fn empty() -> GixList<T> {
        let e: [0]T = [];
        return GixList<T>{ ptr: e[0..0], len_val: 0, cap: 0 };
    }

    pub fn len() -> usize {
        return _.len_val;
    }

    pub fn isEmpty() -> bool {
        return _.len_val == 0;
    }

    pub fn slice() -> []const T {
        return _.ptr[0.._.len_val];
    }

    pub fn sliceMut(*_) -> []T {
        return _.ptr[0.._.len_val];
    }

    pub fn clear(*_) {
        _.len_val = 0;
    }

    pub fn reserve(*_, allocator: std.mem.Allocator, additional: usize) -> bool {
        const needed = _.len_val + additional;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        let new_mem = unsafe { allocator.alloc(T, new_cap) } catch return false;
        if (_.len_val > 0) {
            @memcpy(new_mem[0.._.len_val], _.ptr[0.._.len_val]);
        }
        if (_.cap > 0) {
            unsafe { allocator.free(_.ptr[0.._.cap]); }
        }
        _.ptr = new_mem;
        _.cap = new_cap;
        return true;
    }

    pub fn append(*_, allocator: std.mem.Allocator, value: T) -> bool {
        if (!_.reserve(allocator, 1)) return false;
        _.ptr[_.len_val] = value;
        _.len_val += 1;
        return true;
    }

    pub fn appendSlice(*_, allocator: std.mem.Allocator, values: []const T) -> bool {
        if (values.len == 0) return true;
        if (!_.reserve(allocator, values.len)) return false;
        @memcpy(_.ptr[_.len_val .. _.len_val + values.len], values);
        _.len_val += values.len;
        return true;
    }

    pub fn pop(*_) -> T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return _.ptr[_.len_val];
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.cap > 0) {
            unsafe { allocator.free(_.ptr[0.._.cap]); }
        }
        let e: [0]T = [];
        _.ptr = e[0..0];
        _.len_val = 0;
        _.cap = 0;
    }
}

pub type ByteBuf = GixList<u8>;

pub fn dupBytes(allocator: std.mem.Allocator, src: []const u8) -> ([]u8)? {
    if (src.len == 0) {
        const empty = unsafe { allocator.alloc(u8, 0) } catch return null;
        return empty;
    }
    const out = unsafe { allocator.alloc(u8, src.len) } catch return null;
    @memcpy(out, src);
    return out;
}

pub fn freeBytes(allocator: std.mem.Allocator, buf: []const u8) {
    if (buf.len > 0) {
        unsafe { allocator.free(buf); }
    }
}

pub fn gixJoinPath(allocator: std.mem.Allocator, base: []const u8, child: []const u8) -> ([]u8)? {
    if (base.len == 0) return dupBytes(allocator, child);
    if (child.len == 0) return dupBytes(allocator, base);
    const has_sep = base[base.len - 1] == '/' or base[base.len - 1] == '\\';
    const child_trimmed = if (child[0] == '/' or child[0] == '\\') child[1..] else child;
    const total = base.len + (if (has_sep) @as(usize, 0) else @as(usize, 1)) + child_trimmed.len;
    let out = unsafe { allocator.alloc(u8, total) } catch return null;
    @memcpy(out[0..base.len], base);
    let pos: usize = base.len;
    if (!has_sep) {
        out[pos] = '/';
        pos += 1;
    }
    @memcpy(out[pos .. pos + child_trimmed.len], child_trimmed);
    return out;
}

pub fn gixJoinPath3(allocator: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8) -> ([]u8)? {
    const ab_opt = gixJoinPath(allocator, a, b);
    const ab = ab_opt orelse return null;
    defer { unsafe { allocator.free(ab); } }
    return gixJoinPath(allocator, ab, c);
}

pub fn parentDirPath(path: []const u8) -> ([]const u8)? {
    if (path.len == 0) return null;
    let end: usize = path.len;
    while (end > 1 and (path[end - 1] == '/' or path[end - 1] == '\\')) {
        end -= 1;
    }
    let idx: usize = end;
    while (idx > 0) {
        idx -= 1;
        if (path[idx] == '/' or path[idx] == '\\') {
            if (idx == 0) return "/";
            return path[0..idx];
        }
    }
    return null;
}

pub fn fileNameOfPath(path: []const u8) -> []const u8 {
    let end: usize = path.len;
    while (end > 1 and (path[end - 1] == '/' or path[end - 1] == '\\')) {
        end -= 1;
    }
    let idx: usize = end;
    while (idx > 0) {
        idx -= 1;
        if (path[idx] == '/' or path[idx] == '\\') {
            return path[idx + 1 .. end];
        }
    }
    return path[0..end];
}

pub fn isAbsPath(path: []const u8) -> bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 and path[1] == ':' and (path[2] == '\\' or path[2] == '/')) return true;
    return false;
}

pub fn eqBytes(a: []const u8, b: []const u8) -> bool {
    return std.mem.eql(u8, a, b);
}

pub fn eqIgnoreAsciiCase(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' and a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' and b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

pub fn startsWith(haystack: []const u8, prefix: []const u8) -> bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

pub fn endsWith(haystack: []const u8, suffix: []const u8) -> bool {
    return std.mem.endsWith(u8, haystack, suffix);
}

pub fn trimAsciiWhitespace(s: []const u8) -> []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

// ---------------------------------------------------------------------------
// Core Error Model
// ---------------------------------------------------------------------------

pub enum GixErrorKind {
    None,
    NotFound,
    InvalidInput,
    InvalidObject,
    InvalidReference,
    InvalidConfig,
    InvalidRevision,
    AmbiguousPrefix,
    NotARepository,
    UnsupportedFormat,
    UnsupportedExtension,
    PermissionDenied,
    UntrustedRepository,
    IoError,
    Interrupted,
    UnbornHead,
    DetachedHead,
    PeelError,
    ObjectKindMismatch,
    AlreadyExists,
    Locked,
    OutOfMemory,
    CycleDetected,
    SignatureError,
    MergeConflict,
    InternalError,
}

pub struct GixError {
    pub kind: GixErrorKind,
    pub message: []const u8,
    pub detail: []const u8,

    pub static fn ok() -> GixError {
        return GixError{ kind: GixErrorKind.None, message: "", detail: "" };
    }

    pub static fn make(kind: GixErrorKind, message: []const u8) -> GixError {
        return GixError{ kind: kind, message: message, detail: "" };
    }

    pub static fn withDetail(kind: GixErrorKind, message: []const u8, detail: []const u8) -> GixError {
        return GixError{ kind: kind, message: message, detail: detail };
    }

    pub fn isOk() -> bool {
        return _.kind == GixErrorKind.None;
    }

    pub fn isErr() -> bool {
        return _.kind != GixErrorKind.None;
    }

    pub fn isNotFound() -> bool {
        return _.kind == GixErrorKind.NotFound;
    }

    pub fn isInterrupted() -> bool {
        return _.kind == GixErrorKind.Interrupted;
    }
}

// ---------------------------------------------------------------------------
// Object Kind & Repository Kind & InProgress State
// ---------------------------------------------------------------------------

pub enum ObjectKind {
    Tree,
    Blob,
    Commit,
    Tag,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Tree => "tree",
            .Blob => "blob",
            .Commit => "commit",
            .Tag => "tag",
        };
    }

    pub static fn fromBytes(bytes: []const u8) -> ObjectKind? {
        if (eqBytes(bytes, "tree")) return ObjectKind.Tree;
        if (eqBytes(bytes, "blob")) return ObjectKind.Blob;
        if (eqBytes(bytes, "commit")) return ObjectKind.Commit;
        if (eqBytes(bytes, "tag")) return ObjectKind.Tag;
        return null;
    }

    pub fn isTree() -> bool {
        return _ == ObjectKind.Tree;
    }

    pub fn isBlob() -> bool {
        return _ == ObjectKind.Blob;
    }

    pub fn isCommit() -> bool {
        return _ == ObjectKind.Commit;
    }

    pub fn isTag() -> bool {
        return _ == ObjectKind.Tag;
    }
}

pub enum RepositoryKind {
    /// A repository with a worktree and a `.git` directory.
    Common,
    /// A linked worktree created via `git worktree add`.
    LinkedWorkTree,
    /// A submodule repository whose git directory lives inside the parent's `.git/modules/`.
    Submodule,
    /// A bare repository with no worktree.
    Bare,

    pub fn isBare() -> bool {
        return _ == RepositoryKind.Bare;
    }

    pub fn hasWorktree() -> bool {
        return _ != RepositoryKind.Bare;
    }

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Common => "common",
            .LinkedWorkTree => "linked-worktree",
            .Submodule => "submodule",
            .Bare => "bare",
        };
    }
}

/// Tell what operation is currently in progress in a repository.
pub enum InProgress {
    /// A mailbox is being applied (`git am`).
    ApplyMailbox,
    /// A rebase is happening while a mailbox is being applied.
    ApplyMailboxRebase,
    /// A git bisect operation has not yet been concluded.
    Bisect,
    /// A cherry-pick operation.
    CherryPick,
    /// A cherry-pick with multiple commits pending.
    CherryPickSequence,
    /// A merge operation.
    Merge,
    /// A rebase operation.
    Rebase,
    /// An interactive rebase operation.
    RebaseInteractive,
    /// A revert operation.
    Revert,
    /// A revert operation with multiple commits pending.
    RevertSequence,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .ApplyMailbox => "apply-mailbox",
            .ApplyMailboxRebase => "apply-mailbox-rebase",
            .Bisect => "bisect",
            .CherryPick => "cherry-pick",
            .CherryPickSequence => "cherry-pick-sequence",
            .Merge => "merge",
            .Rebase => "rebase",
            .RebaseInteractive => "rebase-interactive",
            .Revert => "revert",
            .RevertSequence => "revert-sequence",
        };
    }
}

// ---------------------------------------------------------------------------
// ObjectHeader & ObjectDetached
// ---------------------------------------------------------------------------

pub struct ObjectHeader {
    pub kind: ObjectKind,
    pub size: u64,

    pub static fn init(kind: ObjectKind, size: u64) -> ObjectHeader {
        return ObjectHeader{ kind: kind, size: size };
    }
}

/// A detached, self-contained object without a borrowed reference to a repository.
pub struct ObjectDetached {
    pub id: ObjectId,
    pub kind: ObjectKind,
    pub data: []u8,

    pub static fn init(id: ObjectId, kind: ObjectKind, data: []u8) -> ObjectDetached {
        return ObjectDetached{ id: id, kind: kind, data: data };
    }

    pub fn clone(allocator: std.mem.Allocator) -> ObjectDetached? {
        const copy = dupBytes(allocator, _.data) orelse return null;
        return ObjectDetached{
            id: _.id,
            kind: _.kind,
            data: copy,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { allocator.free(_.data); }
        }
        _.data = emptyU8Slice();
    }

    pub fn size() -> usize {
        return _.data.len;
    }

    pub fn header() -> ObjectHeader {
        return ObjectHeader{ kind: _.kind, size: @as(u64, _.data.len) };
    }
}

// ---------------------------------------------------------------------------
// HeadOwned
// ---------------------------------------------------------------------------

pub enum HeadOwnedKind {
    /// The existing reference the symbolic HEAD points to.
    Symbolic,
    /// The yet-to-be-created reference the symbolic HEAD refers to.
    Unborn,
    /// HEAD points directly to an object, not to a symbolic reference.
    Detached,
}

pub struct HeadOwned {
    pub kind: HeadOwnedKind,
    pub referent_name: []u8,
    pub target_id: ObjectId?,
    pub peeled_id: ObjectId?,

    pub static fn symbolic(allocator: std.mem.Allocator, referent_name: []const u8, target_id: ObjectId?, peeled_id: ObjectId?) -> HeadOwned? {
        const name_copy = dupBytes(allocator, referent_name) orelse return null;
        return HeadOwned{
            kind: HeadOwnedKind.Symbolic,
            referent_name: name_copy,
            target_id: target_id,
            peeled_id: peeled_id,
        };
    }

    pub static fn unborn(allocator: std.mem.Allocator, referent_name: []const u8) -> HeadOwned? {
        const name_copy = dupBytes(allocator, referent_name) orelse return null;
        return HeadOwned{
            kind: HeadOwnedKind.Unborn,
            referent_name: name_copy,
            target_id: null,
            peeled_id: null,
        };
    }

    pub static fn detached(target: ObjectId, peeled: ObjectId?) -> HeadOwned {
        return HeadOwned{
            kind: HeadOwnedKind.Detached,
            referent_name: emptyU8Slice(),
            target_id: target,
            peeled_id: peeled,
        };
    }

    pub fn isUnborn() -> bool {
        return _.kind == HeadOwnedKind.Unborn;
    }

    pub fn isDetached() -> bool {
        return _.kind == HeadOwnedKind.Detached;
    }

    pub fn isSymbolic() -> bool {
        return _.kind == HeadOwnedKind.Symbolic;
    }

    pub fn referentName() -> ([]const u8)? {
        if (_.kind == HeadOwnedKind.Detached) return null;
        return _.referent_name;
    }

    pub fn id() -> ObjectId? {
        if (p := _.peeled_id) return p;
        return _.target_id;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.referent_name.len > 0) {
            unsafe { allocator.free(_.referent_name); }
        }
        _.referent_name = emptyU8Slice();
    }
}

// ---------------------------------------------------------------------------
// Progress & Count (mirroring gix-features::progress / prodash)
// ---------------------------------------------------------------------------

pub enum ProgressUnit {
    None,
    Bytes,
    Objects,
    Entries,
    Files,
    Lines,
    Commits,
    Custom,

    pub fn label() -> []const u8 {
        return switch (_) {
            .None => "",
            .Bytes => "B",
            .Objects => "objects",
            .Entries => "entries",
            .Files => "files",
            .Lines => "lines",
            .Commits => "commits",
            .Custom => "items",
        };
    }
}

pub struct Count {
    pub value: usize,
    pub max_value: usize?,
    pub unit: ProgressUnit,

    pub static fn init(max_value: usize?, unit: ProgressUnit) -> Count {
        return Count{ value: 0, max_value: max_value, unit: unit };
    }

    pub fn set(*_, step_val: usize) {
        _.value = step_val;
    }

    pub fn step() -> usize {
        return _.value;
    }

    pub fn incBy(*_, step_val: usize) {
        _.value += step_val;
    }

    pub fn inc(*_) {
        _.value += 1;
    }

    pub fn max() -> usize? {
        return _.max_value;
    }

    pub fn setMax(*_, max_val: usize?) {
        _.max_value = max_val;
    }

    pub fn fraction() -> f64? {
        if (m := _.max_value) {
            if (m == 0) return 1.0;
            return @as(f64, @floatFromInt(_.value)) / @as(f64, @floatFromInt(m));
        }
        return null;
    }
}

pub struct Progress {
    pub name: []const u8,
    pub count: Count,
    pub message: []const u8,
    pub is_done: bool,
    pub is_failed: bool,
    pub depth: u16,

    pub static fn init(name: []const u8) -> Progress {
        return Progress{
            name: name,
            count: Count.init(null, ProgressUnit.None),
            message: "",
            is_done: false,
            is_failed: false,
            depth: 0,
        };
    }

    pub static fn discard() -> Progress {
        return Progress.init("");
    }

    pub fn initTask(*_, max_val: usize?, unit: ProgressUnit) {
        _.count = Count.init(max_val, unit);
        _.is_done = false;
        _.is_failed = false;
    }

    pub fn setName(*_, name_val: []const u8) {
        _.name = name_val;
    }

    pub fn set(*_, step_val: usize) {
        _.count.set(step_val);
    }

    pub fn inc(*_) {
        _.count.inc();
    }

    pub fn incBy(*_, step_val: usize) {
        _.count.incBy(step_val);
    }

    pub fn info(*_, msg: []const u8) {
        _.message = msg;
    }

    pub fn done(*_, msg: []const u8) {
        _.message = msg;
        _.is_done = true;
    }

    pub fn fail(*_, msg: []const u8) {
        _.message = msg;
        _.is_failed = true;
    }

    pub fn addChild(name: []const u8) -> Progress {
        return Progress{
            name: name,
            count: Count.init(null, ProgressUnit.None),
            message: "",
            is_done: false,
            is_failed: false,
            depth: _.depth + 1,
        };
    }

    pub fn step() -> usize {
        return _.count.step();
    }

    pub fn max() -> usize? {
        return _.count.max();
    }
}

pub type NestedProgress = Progress;
pub type DiscardProgress = Progress;

// ---------------------------------------------------------------------------
// Process-Global Interrupt Handling (mirroring src/interrupt.rs)
// ---------------------------------------------------------------------------

pub struct InterruptState {
    pub triggered: std.atomic.Value(bool),
    pub deregister_count: std.atomic.Value(usize),
    pub grace_count: std.atomic.Value(usize),
    pub received_count: std.atomic.Value(usize),
}

pub let GLOBAL_INTERRUPT: InterruptState = InterruptState{
    triggered: std.atomic.Value(bool).init(false),
    deregister_count: std.atomic.Value(usize).init(0),
    grace_count: std.atomic.Value(usize).init(1),
    received_count: std.atomic.Value(usize).init(0),
};

pub fn isInterrupted() -> bool {
    return GLOBAL_INTERRUPT.triggered.load(.seq_cst);
}

pub fn triggerInterrupt() {
    GLOBAL_INTERRUPT.triggered.store(true, .seq_cst);
    * = GLOBAL_INTERRUPT.received_count.fetchAdd(1, .seq_cst);
}

pub fn resetInterrupt() {
    GLOBAL_INTERRUPT.triggered.store(false, .seq_cst);
    GLOBAL_INTERRUPT.received_count.store(0, .seq_cst);
}

pub struct Deregister {
    pub do_reset: bool,
    pub active: bool,

    pub static fn init() -> Deregister {
        return Deregister{ do_reset: false, active: true };
    }

    pub fn withReset(*_, toggle: bool) -> Deregister {
        _.do_reset = toggle;
        return _.*;
    }

    pub fn deregister(*_) -> GixError {
        if (!_.active) return GixError.ok();
        _.active = false;
        const prev = GLOBAL_INTERRUPT.deregister_count.fetchSub(1, .seq_cst);
        if (prev <= 1 and _.do_reset) {
            resetInterrupt();
        }
        return GixError.ok();
    }
}

pub fn initInterruptHandlerDefault(grace_count: usize) -> Deregister {
    const prev = GLOBAL_INTERRUPT.deregister_count.fetchAdd(1, .seq_cst);
    if (prev == 0) {
        GLOBAL_INTERRUPT.grace_count.store(grace_count, .seq_cst);
    }
    return Deregister.init();
}

pub struct InterruptFlag {
    pub local_flag: std.atomic.Value(bool),
    pub check_global: bool,

    pub static fn init(check_global: bool) -> InterruptFlag {
        return InterruptFlag{
            local_flag: std.atomic.Value(bool).init(false),
            check_global: check_global,
        };
    }

    pub fn trigger(*_) {
        _.local_flag.store(true, .seq_cst);
    }

    pub fn reset(*_) {
        _.local_flag.store(false, .seq_cst);
    }

    pub fn isTriggered() -> bool {
        if (_.local_flag.load(.seq_cst)) return true;
        if (_.check_global and isInterrupted()) return true;
        return false;
    }

    pub fn check() -> GixError {
        if (_.isTriggered()) {
            return GixError.make(GixErrorKind.Interrupted, "operation interrupted");
        }
        return GixError.ok();
    }
}

// ---------------------------------------------------------------------------
// Environment Utilities (mirroring src/env.rs)
// ---------------------------------------------------------------------------

pub fn envVar(name: []const u8) -> ([]const u8)? {
    if (name.len >= 511) return null;
    let buf: [512]u8 = undefined;
    @memcpy(buf[0..name.len], name);
    buf[name.len] = 0;
    const raw = std.c.getenv(buf[0..name.len :0].ptr) orelse return null;
    return std.mem.span(raw);
}

pub fn envVarBool(name: []const u8) -> bool? {
    const raw = envVar(name) orelse return null;
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0) return false;
    if (eqIgnoreAsciiCase(trimmed, "1") or
        eqIgnoreAsciiCase(trimmed, "true") or
        eqIgnoreAsciiCase(trimmed, "yes") or
        eqIgnoreAsciiCase(trimmed, "on"))
    {
        return true;
    }
    if (eqIgnoreAsciiCase(trimmed, "0") or
        eqIgnoreAsciiCase(trimmed, "false") or
        eqIgnoreAsciiCase(trimmed, "no") or
        eqIgnoreAsciiCase(trimmed, "off"))
    {
        return false;
    }
    return null;
}

pub fn envVarInt(name: []const u8) -> i64? {
    const raw = envVar(name) orelse return null;
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0) return null;
    return std.fmt.parseInt(i64, trimmed, 10) catch null;
}

pub fn defaultBranchName() -> []const u8 {
    return "main";
}

// ---------------------------------------------------------------------------
// Shallow Repository Support (mirroring src/shallow.rs)
// ---------------------------------------------------------------------------

pub enum ShallowUpdateKind {
    Shallow,
    Unshallow,
}

pub struct ShallowUpdate {
    pub kind: ShallowUpdateKind,
    pub id: ObjectId,
}

pub struct ShallowCommits {
    pub commits: GixList<ObjectId>,

    pub static fn empty() -> ShallowCommits {
        return ShallowCommits{ commits: GixList<ObjectId>.empty() };
    }

    pub fn isShallow() -> bool {
        return !_.commits.isEmpty();
    }

    pub fn len() -> usize {
        return _.commits.len();
    }

    pub fn contains(id: ObjectId) -> bool {
        for (c of _.commits.slice()) {
            if (c.eql(id)) return true;
        }
        return false;
    }

    pub fn add(*_, allocator: std.mem.Allocator, id: ObjectId) -> bool {
        if (_.contains(id)) return true;
        return _.commits.append(allocator, id);
    }

    pub fn remove(*_, id: ObjectId) -> bool {
        let i: usize = 0;
        while (i < _.commits.len_val) : (i += 1) {
            if (_.commits.ptr[i].eql(id)) {
                let j = i;
                while (j + 1 < _.commits.len_val) : (j += 1) {
                    _.commits.ptr[j] = _.commits.ptr[j + 1];
                }
                _.commits.len_val -= 1;
                return true;
            }
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.commits.deinit(allocator);
    }
}

pub fn parseShallowFile(allocator: std.mem.Allocator, data: []const u8) -> ShallowCommits {
    let out = ShallowCommits.empty();
    let pos: usize = 0;
    while (pos < data.len) {
        let line_end = pos;
        while (line_end < data.len and data[line_end] != '\n') {
            line_end += 1;
        }
        const line = trimAsciiWhitespace(data[pos..line_end]);
        pos = if (line_end < data.len) line_end + 1 else data.len;
        if (line.len == 0 or line[0] == '#') continue;
        const decoded = ObjectId.fromHex(line);
        if (decoded.ok) {
            * = out.add(allocator, decoded.value);
        }
    }
    return out;
}

pub fn formatShallowFile(allocator: std.mem.Allocator, commits: *const ShallowCommits) -> ([]u8)? {
    let buf = ByteBuf.empty();
    for (c of commits.commits.slice()) {
        let hex_buf: [64]u8 = undefined;
        const hex_slice = c.toHexInto(&hex_buf);
        if (!buf.appendSlice(allocator, hex_slice)) {
            buf.deinit(allocator);
            return null;
        }
        if (!buf.append(allocator, '\n')) {
            buf.deinit(allocator);
            return null;
        }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// Auto hex length calculation (mirroring src/id.rs)
// ---------------------------------------------------------------------------

pub fn calculateAutoHexLen(num_packed_objects: u64) -> usize {
    if (num_packed_objects == 0) return 7;
    const lz: u32 = @intCast(@clz(num_packed_objects));
    const bits: u32 = @as(u32, 64) - lz;
    const half: u32 = (bits + 1) / 2;
    const len: usize = @intCast(half);
    return if (len < 7) 7 else len;
}

// ---------------------------------------------------------------------------
// In-Memory & Disk Backing Structures for Repository
// ---------------------------------------------------------------------------

/// Stored loose/memory object entry for fast in-process repository operations.
pub struct MemObjectEntry {
    pub id: ObjectId,
    pub kind: ObjectKind,
    pub data: []u8,
}

/// Stored reference entry for in-process / cached reference table.
pub struct MemRefEntry {
    pub name: []u8,
    pub is_symbolic: bool,
    pub symbolic_target: []u8,
    pub target_id: ObjectId?,
    pub peeled_id: ObjectId?,
}

/// Stored config key-value pair for repository config snapshot/cache.
pub struct ConfigKV {
    pub section: []u8,
    pub subsection: ([]u8)?,
    pub key: []u8,
    pub value: []u8,
    pub source_rank: u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.section.len > 0) unsafe { allocator.free(_.section); }
        if (s := _.subsection) {
            if (s.len > 0) unsafe { allocator.free(s); }
        }
        if (_.key.len > 0) unsafe { allocator.free(_.key); }
        if (_.value.len > 0) unsafe { allocator.free(_.value); }
    }
}

/// Core configuration flags cached on `Repository` / `ThreadSafeRepository`.
pub struct RepoConfigFlags {
    pub is_bare: bool,
    pub file_mode: bool,
    pub ignore_case: bool,
    pub precompose_unicode: bool,
    pub symlinks: bool,
    pub trust_stat: bool,
    pub log_all_ref_updates: u8, // 0=false, 1=true, 2=always
    pub hex_len: usize?,
    pub object_hash: HashKind,
    pub repository_format_version: u32,
    pub multi_pack_index: bool,
    pub commit_graph: bool,
    pub reflog_expire_days: u32,
    pub disambiguate_kind: u8, // 0=none, 1=commit, 2=committish, 3=tree, 4=treeish, 5=blob
    pub default_branch: []u8,
    pub user_name: ([]u8)?,
    pub user_email: ([]u8)?,
    pub excludes_file: ([]u8)?,
    pub attributes_file: ([]u8)?,
    pub hooks_path: ([]u8)?,
    pub worktree_override: ([]u8)?,
    pub ssh_command: ([]u8)?,
    pub fsmonitor: ([]u8)?,
    pub sparse_checkout: bool,
    pub sparse_checkout_cone: bool,
    pub autocrlf: u8, // 0=false, 1=true, 2=input
    pub eol: u8,      // 0=native, 1=lf, 2=crlf
    pub check_stat: u8, // 0=default, 1=minimal
    pub protect_hfs: bool,
    pub protect_ntfs: bool,
    pub quote_path: bool,
    pub diff_algorithm: u8, // 0=myers, 1=minimal, 2=patience, 3=histogram
    pub diff_renames: u8,   // 0=false, 1=true, 2=copies
    pub diff_rename_limit: usize,
    pub merge_renormalize: bool,
    pub merge_conflict_style: u8, // 0=merge, 1=diff3, 2=zdiff3
    pub object_cache_size: usize?,

    pub static fn default() -> RepoConfigFlags {
        return RepoConfigFlags{
            is_bare: false,
            file_mode: true,
            ignore_case: false,
            precompose_unicode: false,
            symlinks: true,
            trust_stat: true,
            log_all_ref_updates: 1,
            hex_len: null,
            object_hash: HashKind.Sha1,
            repository_format_version: 0,
            multi_pack_index: true,
            commit_graph: true,
            reflog_expire_days: 90,
            disambiguate_kind: 0,
            default_branch: emptyU8Slice(),
            user_name: null,
            user_email: null,
            excludes_file: null,
            attributes_file: null,
            hooks_path: null,
            worktree_override: null,
            ssh_command: null,
            fsmonitor: null,
            sparse_checkout: false,
            sparse_checkout_cone: false,
            autocrlf: 0,
            eol: 0,
            check_stat: 0,
            protect_hfs: false,
            protect_ntfs: true,
            quote_path: true,
            diff_algorithm: 0,
            diff_renames: 1,
            diff_rename_limit: 1000,
            merge_renormalize: false,
            merge_conflict_style: 0,
            object_cache_size: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.default_branch.len > 0) unsafe { allocator.free(_.default_branch); }
        if (v := _.user_name) freeBytes(allocator, v);
        if (v := _.user_email) freeBytes(allocator, v);
        if (v := _.excludes_file) freeBytes(allocator, v);
        if (v := _.attributes_file) freeBytes(allocator, v);
        if (v := _.hooks_path) freeBytes(allocator, v);
        if (v := _.worktree_override) freeBytes(allocator, v);
        if (v := _.ssh_command) freeBytes(allocator, v);
        if (v := _.fsmonitor) freeBytes(allocator, v);
        _.default_branch = emptyU8Slice();
        _.user_name = null;
        _.user_email = null;
        _.excludes_file = null;
        _.attributes_file = null;
        _.hooks_path = null;
        _.worktree_override = null;
        _.ssh_command = null;
        _.fsmonitor = null;
    }
}

/// Permissions governing config/env/git_dir access when opening a repository.
pub struct RepoPermissions {
    pub git_dir: Trust,
    pub env_git_dir: Permission,
    pub env_identity: Permission,
    pub env_xdg_config_home: Permission,
    pub env_home: Permission,
    pub env_http_transport: Permission,
    pub env_ssh: Permission,
    pub config_system: bool,
    pub config_git: bool,
    pub config_user: bool,
    pub config_env: bool,
    pub config_includes: bool,

    pub static fn all() -> RepoPermissions {
        return RepoPermissions{
            git_dir: Trust.Full,
            env_git_dir: Permission.Allow,
            env_identity: Permission.Allow,
            env_xdg_config_home: Permission.Allow,
            env_home: Permission.Allow,
            env_http_transport: Permission.Allow,
            env_ssh: Permission.Allow,
            config_system: true,
            config_git: true,
            config_user: true,
            config_env: true,
            config_includes: true,
        };
    }

    pub static fn isolated() -> RepoPermissions {
        return RepoPermissions{
            git_dir: Trust.Full,
            env_git_dir: Permission.Deny,
            env_identity: Permission.Deny,
            env_xdg_config_home: Permission.Deny,
            env_home: Permission.Deny,
            env_http_transport: Permission.Deny,
            env_ssh: Permission.Deny,
            config_system: false,
            config_git: false,
            config_user: false,
            config_env: false,
            config_includes: false,
        };
    }

    pub static fn secure() -> RepoPermissions {
        return RepoPermissions{
            git_dir: Trust.Reduced,
            env_git_dir: Permission.Forbid,
            env_identity: Permission.Deny,
            env_xdg_config_home: Permission.Deny,
            env_home: Permission.Deny,
            env_http_transport: Permission.Deny,
            env_ssh: Permission.Deny,
            config_system: true,
            config_git: false,
            config_user: false,
            config_env: false,
            config_includes: false,
        };
    }
}

/// Buffer freelist for reusing object/reference buffers (mirroring `src/repository/freelist.rs`).
pub struct BufferFreelist {
    pub buffers: GixList<[]u8>,
    pub max_buffers: usize,
    pub max_buf_cap: usize,

    pub static fn init(max_buffers: usize, max_buf_cap: usize) -> BufferFreelist {
        return BufferFreelist{
            buffers: GixList<[]u8>.empty(),
            max_buffers: max_buffers,
            max_buf_cap: max_buf_cap,
        };
    }

    pub fn take(*_) -> ([]u8)? {
        return _.buffers.pop();
    }

    pub fn put(*_, allocator: std.mem.Allocator, buf: []u8) {
        if (buf.len == 0 or buf.len > _.max_buf_cap or _.buffers.len() >= _.max_buffers) {
            if (buf.len > 0) unsafe { allocator.free(buf); }
            return;
        }
        if (!_.buffers.append(allocator, buf)) {
            unsafe { allocator.free(buf); }
        }
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (b of _.buffers.slice()) {
            if (b.len > 0) unsafe { allocator.free(b); }
        }
        _.buffers.clear();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.buffers.deinit(allocator);
    }
}

/// Thread-safe handle to a Git repository (mirroring `ThreadSafeRepository`).
/// Can be converted to a thread-local `Repository` via `toThreadLocal()`.
pub struct ThreadSafeRepository {
    pub allocator: std.mem.Allocator,
    pub git_dir: []u8,
    pub work_dir: ([]u8)?,
    pub common_dir: ([]u8)?,
    pub kind: RepositoryKind,
    pub permissions: RepoPermissions,
    pub config: RepoConfigFlags,
    pub config_entries: GixList<ConfigKV>,
    pub mem_objects: GixList<MemObjectEntry>,
    pub mem_refs: GixList<MemRefEntry>,
    pub object_cache_hits: u64,
    pub object_cache_misses: u64,

    pub static fn createEmpty(
        allocator: std.mem.Allocator,
        git_dir: []const u8,
        work_dir: ([]const u8)?,
        common_dir: ([]const u8)?,
        kind: RepositoryKind,
    ) -> ThreadSafeRepository? {
        const gd = dupBytes(allocator, git_dir) orelse return null;
        let wd: ([]u8)? = null;
        if (w := work_dir) {
            wd = dupBytes(allocator, w) orelse {
                unsafe { allocator.free(gd); }
                return null;
            };
        }
        let cd: ([]u8)? = null;
        if (c := common_dir) {
            cd = dupBytes(allocator, c) orelse {
                unsafe { allocator.free(gd); }
                if (w2 := wd) unsafe { allocator.free(w2); }
                return null;
            };
        }
        return ThreadSafeRepository{
            allocator: allocator,
            git_dir: gd,
            work_dir: wd,
            common_dir: cd,
            kind: kind,
            permissions: RepoPermissions.all(),
            config: RepoConfigFlags.default(),
            config_entries: GixList<ConfigKV>.empty(),
            mem_objects: GixList<MemObjectEntry>.empty(),
            mem_refs: GixList<MemRefEntry>.empty(),
            object_cache_hits: 0,
            object_cache_misses: 0,
        };
    }

    pub fn gitDir() -> []const u8 {
        return _.git_dir;
    }

    pub fn workDir() -> ([]const u8)? {
        if (w := _.work_dir) return w;
        return null;
    }

    pub fn commonDir() -> []const u8 {
        if (c := _.common_dir) return c;
        return _.git_dir;
    }

    pub fn repoKind() -> RepositoryKind {
        return _.kind;
    }

    pub fn isBare() -> bool {
        return _.kind == RepositoryKind.Bare or _.work_dir == null;
    }

    pub fn objectHash() -> HashKind {
        return _.config.object_hash;
    }

    pub fn toThreadLocal() -> Repository {
        return Repository{
            allocator: _.allocator,
            git_dir: _.git_dir,
            work_dir: _.work_dir,
            common_dir: _.common_dir,
            kind: _.kind,
            permissions: _.permissions,
            config: _.config,
            config_entries: _.config_entries,
            mem_objects: _.mem_objects,
            mem_refs: _.mem_refs,
            freelist: BufferFreelist.init(16, 4 * 1024 * 1024),
            object_cache_size: _.config.object_cache_size,
            object_cache_hits: _.object_cache_hits,
            object_cache_misses: _.object_cache_misses,
            owns_backing: false,
        };
    }

    pub fn deinit(*_) {
        const alloc = _.allocator;
        freeBytes(alloc, _.git_dir);
        if (w := _.work_dir) freeBytes(alloc, w);
        if (c := _.common_dir) freeBytes(alloc, c);
        _.config.deinit(alloc);
        for (kv of _.config_entries.slice()) {
            freeBytes(alloc, kv.section);
            if (sub := kv.subsection) freeBytes(alloc, sub);
            freeBytes(alloc, kv.key);
            freeBytes(alloc, kv.value);
        }
        _.config_entries.deinit(alloc);
        for (obj of _.mem_objects.slice()) {
            freeBytes(alloc, obj.data);
        }
        _.mem_objects.deinit(alloc);
        for (r of _.mem_refs.slice()) {
            freeBytes(alloc, r.name);
            freeBytes(alloc, r.symbolic_target);
        }
        _.mem_refs.deinit(alloc);
    }
}

/// Thread-local handle to a Git repository (mirroring `gix::Repository`).
pub struct Repository {
    pub allocator: std.mem.Allocator,
    pub git_dir: []u8,
    pub work_dir: ([]u8)?,
    pub common_dir: ([]u8)?,
    pub kind: RepositoryKind,
    pub permissions: RepoPermissions,
    pub config: RepoConfigFlags,
    pub config_entries: GixList<ConfigKV>,
    pub mem_objects: GixList<MemObjectEntry>,
    pub mem_refs: GixList<MemRefEntry>,
    pub freelist: BufferFreelist,
    pub object_cache_size: usize?,
    pub object_cache_hits: u64,
    pub object_cache_misses: u64,
    pub owns_backing: bool,

    pub static fn createOwned(
        allocator: std.mem.Allocator,
        git_dir: []const u8,
        work_dir: ([]const u8)?,
        common_dir: ([]const u8)?,
        kind: RepositoryKind,
    ) -> Repository? {
        const gd = dupBytes(allocator, git_dir) orelse return null;
        let wd: ([]u8)? = null;
        if (w := work_dir) {
            wd = dupBytes(allocator, w) orelse {
                unsafe { allocator.free(gd); }
                return null;
            };
        }
        let cd: ([]u8)? = null;
        if (c := common_dir) {
            cd = dupBytes(allocator, c) orelse {
                unsafe { allocator.free(gd); }
                if (w2 := wd) unsafe { allocator.free(w2); }
                return null;
            };
        }
        return Repository{
            allocator: allocator,
            git_dir: gd,
            work_dir: wd,
            common_dir: cd,
            kind: kind,
            permissions: RepoPermissions.all(),
            config: RepoConfigFlags.default(),
            config_entries: GixList<ConfigKV>.empty(),
            mem_objects: GixList<MemObjectEntry>.empty(),
            mem_refs: GixList<MemRefEntry>.empty(),
            freelist: BufferFreelist.init(16, 4 * 1024 * 1024),
            object_cache_size: null,
            object_cache_hits: 0,
            object_cache_misses: 0,
            owns_backing: true,
        };
    }

    pub fn commonDir() -> []const u8 {
        if (c := _.common_dir) return c;
        return _.git_dir;
    }

    pub fn isBare() -> bool {
        return _.work_dir == null;
    }

    pub fn intoSync(*_) -> ThreadSafeRepository {
        _.freelist.deinit(_.allocator);
        _.owns_backing = false;
        return ThreadSafeRepository{
            allocator: _.allocator,
            git_dir: _.git_dir,
            work_dir: _.work_dir,
            common_dir: _.common_dir,
            kind: _.kind,
            permissions: _.permissions,
            config: _.config,
            config_entries: _.config_entries,
            mem_objects: _.mem_objects,
            mem_refs: _.mem_refs,
            object_cache_hits: _.object_cache_hits,
            object_cache_misses: _.object_cache_misses,
        };
    }

    pub fn reuseBuffer(*_, buf: []u8) {
        _.freelist.put(_.allocator, buf);
    }

    pub fn deinit(*_) {
        const alloc = _.allocator;
        _.freelist.deinit(alloc);
        if (!_.owns_backing) return;
        freeBytes(alloc, _.git_dir);
        if (w := _.work_dir) freeBytes(alloc, w);
        if (c := _.common_dir) freeBytes(alloc, c);
        _.config.deinit(alloc);
        for (kv of _.config_entries.slice()) {
            freeBytes(alloc, kv.section);
            if (sub := kv.subsection) freeBytes(alloc, sub);
            freeBytes(alloc, kv.key);
            freeBytes(alloc, kv.value);
        }
        _.config_entries.deinit(alloc);
        for (obj of _.mem_objects.slice()) {
            freeBytes(alloc, obj.data);
        }
        _.mem_objects.deinit(alloc);
        for (r of _.mem_refs.slice()) {
            freeBytes(alloc, r.name);
            freeBytes(alloc, r.symbolic_target);
        }
        _.mem_refs.deinit(alloc);
    }
}

// ---------------------------------------------------------------------------
// Id (an ObjectId infused with a Repository pointer, mirroring src/id.rs)
// ---------------------------------------------------------------------------

pub struct Id {
    pub inner: ObjectId,
    pub repo: *const Repository,

    pub static fn fromId(id: ObjectId, repo: *const Repository) -> Id {
        return Id{ inner: id, repo: repo };
    }

    pub fn repository() -> *const Repository {
        return _.repo;
    }

    pub fn detach() -> ObjectId {
        return _.inner;
    }

    pub fn asOid() -> ObjectId {
        return _.inner;
    }

    pub fn kind() -> HashKind {
        return _.inner.kind();
    }

    pub fn isNull() -> bool {
        return _.inner.isNull();
    }

    pub fn isEmptyTree() -> bool {
        return _.inner.isEmptyTree();
    }

    pub fn isEmptyBlob() -> bool {
        return _.inner.isEmptyBlob();
    }

    pub fn eql(other: Id) -> bool {
        return _.inner.eql(other.inner);
    }

    pub fn eqlObjectId(other: ObjectId) -> bool {
        return _.inner.eql(other);
    }

    pub fn cmp(other: Id) -> Ordering {
        return _.inner.cmp(other.inner);
    }

    pub fn toHexInto(buf: []u8) -> []const u8 {
        return _.inner.toHexInto(buf);
    }

    /// Shorten this object id to the hex length configured by `core.abbrev`
    /// (or auto-computed from the repository's packed/in-memory object count).
    pub fn shorten() -> Prefix {
        let hex_len: usize = calculateAutoHexLen(@as(u64, _.repo.mem_objects.len()));
        if (configured := _.repo.config.hex_len) {
            hex_len = configured;
        }
        const max_hex: usize = if (_.inner.kind() == HashKind.Sha256) 64 else 40;
        const clamped = if (hex_len < 4) 4 else if (hex_len > max_hex) max_hex else hex_len;
        const res = Prefix.new(_.inner, clamped);
        if (p := res.prefix) return p;
        return Prefix.fromId(_.inner);
    }

    pub fn shortenOrId() -> Prefix {
        return _.shorten();
    }
}

// ---------------------------------------------------------------------------
// Error-union filesystem helpers (compatible with catch handling across gix)
// ---------------------------------------------------------------------------

pub fn fsReadFileSync(allocator: std.mem.Allocator, path: []const u8) -> anyerror![]u8 {
    const zpath = try allocator.dupeSentinel(u8, path, 0);
    defer { unsafe { allocator.free(zpath); } }
    const fd = std.c.open(zpath.ptr, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return error.FileNotFound;
    defer * = std.c.close(fd);
    let out = OwnedBytes.init(allocator);
    let buf: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &buf, buf.len);
        if (n < 0) return error.IoError;
        if (n == 0) break;
        try out.appendSlice(buf[0..@as(usize, @intCast(n))]);
    }
    return try out.toOwnedSlice();
}

pub fn fsWriteFileSync(path: []const u8, content: []const u8) -> anyerror!void {
    const zpath = try std.heap.page_allocator.dupeSentinel(u8, path, 0);
    defer { unsafe { std.heap.page_allocator.free(zpath); } }
    const fd = std.c.open(zpath.ptr, .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true }, @as(std.c.mode_t, 0o666));
    if (fd < 0) return error.IoError;
    defer * = std.c.close(fd);
    let written: usize = 0;
    while (written < content.len) {
        const n = std.c.write(fd, content.ptr + written, content.len - written);
        if (n <= 0) return error.IoError;
        written += @as(usize, @intCast(n));
    }
}

pub fn fsMkdir(path: []const u8) -> anyerror!void {
    if (path.len == 0) return;
    let i: usize = 1;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/') {
            const sub = path[0..i];
            if (sub.len > 0) {
                const zsub = try std.heap.page_allocator.dupeSentinel(u8, sub, 0);
                defer { unsafe { std.heap.page_allocator.free(zsub); } }
                * = std.c.mkdir(zsub.ptr, @as(std.c.mode_t, 0o755));
            }
        }
        i += 1;
    }
}

pub fn fsIsDirectory(path: []const u8) -> bool {
    const z = std.heap.page_allocator.dupeSentinel(u8, path, 0) catch return false;
    defer { unsafe { std.heap.page_allocator.free(z); } }
    const d = std.c.opendir(z.ptr);
    if (d == null) return false;
    * = std.c.closedir(d.?);
    return true;
}

pub fn fsRemove(path: []const u8) -> anyerror!void {
    const zpath = try std.heap.page_allocator.dupeSentinel(u8, path, 0);
    defer { unsafe { std.heap.page_allocator.free(zpath); } }
    if (std.c.unlink(zpath.ptr) != 0) return error.FileNotFound;
}

pub fn fsDeleteTree(allocator: std.mem.Allocator, path: []const u8) {
    const zpath = allocator.dupeSentinel(u8, path, 0) catch return;
    defer { unsafe { allocator.free(zpath); } }
    const dir = std.c.opendir(zpath.ptr);
    if (dir == null) {
        * = std.c.unlink(zpath.ptr);
        return;
    }
    while (entry := std.c.readdir(dir.?)) {
        let name_len: usize = 0;
        while (name_len < 256 && entry.name[name_len] != 0) name_len += 1;
        if (name_len == 0) continue;
        const name = entry.name[0..name_len];
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        const child = std.fmt.allocPrint(allocator, "{s}/{s}", .{ path, name }) catch continue;
        defer { unsafe { allocator.free(child); } }
        if (entry.type == 4) {
            fsDeleteTree(allocator, child);
        } else {
            if (zc := allocator.dupeSentinel(u8, child, 0) catch null) {
                * = std.c.unlink(zc.ptr);
                unsafe { allocator.free(zc); }
            }
        }
    }
    * = std.c.closedir(dir.?);
    * = std.c.rmdir(zpath.ptr);
}

