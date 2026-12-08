// Reflog iteration (forward & reverse) and reflog creation/appending.
// 1:1 port of `gix-ref/src/store/file/log/iter.rs`, `loose/reference/logiter.rs`, and `loose/reflog.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import {
    ByteBuf,
    SharedPermissions,
    appendSlice,
    dirCreateAll,
    removeDirTree,
    parentPath,
    isRegularFile,
    isDirectory,
    readFileToBuf,
} from "./buf.cp";
import {
    LogLineError,
    LineRef,
    LineRefResult,
    Line,
    LineResult,
    checkLogMessageNewlines,
    writeSignatureRefToBuf,
} from "./log.cp";

/// How a file store handles writing reflog entries (`gix_ref::store::WriteReflog`).
pub enum WriteReflog {
    Always,
    Normal,
    Disable,
}

/// Error kind for reflog file operations.
pub enum ReflogErrorKind {
    None,
    InvalidRefName,
    MissingCommitter,
    IoError,
    BufferTooSmall,
    InvalidLine,
    MessageContainsNewline,
}

/// Detailed error for reflog read/write operations.
pub struct ReflogError {
    pub kind: ReflogErrorKind = ReflogErrorKind.None;
    pub message: []const u8 = "";

    pub static fn ok(): ReflogError { return ReflogError {}; }
    pub static fn make(kind: ReflogErrorKind, msg: []const u8): ReflogError {
        return ReflogError { kind: kind, message: msg };
    }
    pub static fn missingCommitter(): ReflogError {
        return ReflogError {
            kind: ReflogErrorKind.MissingCommitter,
            message: "reflog messages need a committer which isn't set",
        };
    }

    pub fn isOk(): bool { return _.kind == ReflogErrorKind.None; }
    pub fn isErr(): bool { return _.kind != ReflogErrorKind.None; }
}

/// Forward iterator over reflog lines from oldest to newest (`gix_ref::file::log::iter::Forward`).
pub struct ForwardLogIter {
    pub data: []const u8 = "",
    pub cursor: usize = 0;
    pub line_number: usize = 0;

    pub static fn init(lines: []const u8): ForwardLogIter {
        return ForwardLogIter { data: lines, cursor: 0, line_number: 0 };
    }

    pub fn next(*_): LineRefResult? {
        if (_.cursor >= _.data.len) return null;

        const remaining = _.data[_.cursor.._.data.len];
        let end = remaining.len;
        let advance = remaining.len;
        if (nl := std.mem.indexOfScalar(u8, remaining, '\n')) {
            end = nl;
            advance = nl + 1;
            if (end > 0 && remaining[end - 1] == '\r') {
                end -= 1;
            }
        }
        const line_slice = remaining[0..end];
        _.cursor += advance;
        _.line_number += 1;

        const parsed = LineRef.fromBytes(line_slice);
        if (!parsed.ok) {
            return LineRefResult.failure(parsed.err.withPosition(_.line_number, false));
        }
        return parsed;
    }
}

/// Reverse iterator over reflog lines from most recent to oldest (`gix_ref::file::log::iter::Reverse`).
pub struct ReverseLogIter {
    pub data: []const u8 = "",
    pub end_pos: usize = 0;
    pub count: usize = 0;

    pub static fn init(lines: []const u8): ReverseLogIter {
        let end = lines.len;
        if (end > 0 && lines[end - 1] == '\n') {
            end -= 1;
        }
        return ReverseLogIter { data: lines, end_pos: end, count: 0 };
    }

    pub fn next(*_): LineResult? {
        if (_.end_pos == 0) return null;

        const slice = _.data[0.._.end_pos];
        let line_slice = slice;
        if (nl := std.mem.lastIndexOfScalar(u8, slice, '\n')) {
            line_slice = slice[nl + 1..slice.len];
            _.end_pos = nl;
        } else {
            line_slice = slice;
            _.end_pos = 0;
        }
        if (line_slice.len > 0 && line_slice[line_slice.len - 1] == '\r') {
            line_slice = line_slice[0..line_slice.len - 1];
        }
        _.count += 1;
        const parsed = LineRef.fromBytes(line_slice);
        if (!parsed.ok) {
            return LineResult.failure(parsed.err.withPosition(_.count, true));
        }
        return LineResult.success(parsed.value.toOwned());
    }
}

/// Chunked file-backed reverse reflog iterator reading blocks from the end of an open fd.
pub struct FileReverseLogIter {
    pub fd: std.posix.fd_t = -1;
    pub file_pos: u64 = 0;
    pub buf: []u8 = undefined;
    pub has_last_nl: bool = false;
    pub last_nl_pos: usize = 0;
    pub count: usize = 0;
    pub active: bool = false;

    pub static fn initFromFd(fd: std.posix.fd_t, buf: []u8): FileReverseLogIterResult {
        if (buf.len == 0) {
            return FileReverseLogIterResult.failure(
                ReflogError.make(
                    ReflogErrorKind.BufferTooSmall,
                    "Zero sized buffers are not allowed, use 256 bytes or more for typical logs",
                ),
            );
        }
        const st = std.posix.fstat(fd) catch {
            return FileReverseLogIterResult.failure(
                ReflogError.make(ReflogErrorKind.IoError, "Could not stat reflog file"),
            );
        };
        const size: u64 = if (st.size > 0) @as(u64, @intCast(st.size)) else 0;
        return FileReverseLogIterResult.success(FileReverseLogIter {
            fd: fd,
            file_pos: size,
            buf: buf,
            has_last_nl: false,
            last_nl_pos: 0,
            count: 0,
            active: true,
        });
    }

    pub fn deinit(*_) {
        if (_.active && _.fd >= 0) {
            std.posix.close(_.fd);
            _.fd = -1;
            _.active = false;
        }
    }

    pub fn next(*_): LineResult? {
        if (!_.active) return null;

        while (true) {
            if (!_.has_last_nl) {
                const npos: u64 = if (_.file_pos > @as(u64, @intCast(_.buf.len)))
                    _.file_pos - @as(u64, @intCast(_.buf.len))
                else
                    0;
                const n: usize = @as(usize, @intCast(_.file_pos - npos));
                if (n == 0) {
                    _.deinit();
                    return null;
                }
                if (!preadExactFd(_.fd, _.buf[0..n], npos)) {
                    _.deinit();
                    return LineResult.failure(LogLineError.malformed("I/O error reading reflog"));
                }
                _.file_pos = npos;
                _.last_nl_pos = if (_.buf[n - 1] != '\n') n else n - 1;
                _.has_last_nl = true;
                continue;
            }

            const end = _.last_nl_pos;
            if (start := std.mem.lastIndexOfScalar(u8, _.buf[0..end], '\n')) {
                _.last_nl_pos = start;
                _.count += 1;
                const parsed = LineRef.fromBytes(_.buf[start + 1..end]);
                if (!parsed.ok) {
                    return LineResult.failure(parsed.err.withPosition(_.count, true));
                }
                return LineResult.success(parsed.value.toOwned());
            }

            if (_.file_pos == 0) {
                _.deinit();
                if (end == 0) return null;
                _.count += 1;
                const parsed = LineRef.fromBytes(_.buf[0..end]);
                if (!parsed.ok) {
                    return LineResult.failure(parsed.err.withPosition(_.count, true));
                }
                return LineResult.success(parsed.value.toOwned());
            }

            const avail = _.buf.len - end;
            const npos: u64 = if (_.file_pos > @as(u64, @intCast(avail)))
                _.file_pos - @as(u64, @intCast(avail))
            else
                0;
            if (npos == _.file_pos) {
                _.deinit();
                return LineResult.failure(LogLineError.malformed("buffer too small for reflog line"));
            }
            const n: usize = @as(usize, @intCast(_.file_pos - npos));
            let k: usize = end;
            while (k > 0) {
                k -= 1;
                _.buf[k + n] = _.buf[k];
            }
            if (!preadExactFd(_.fd, _.buf[0..n], npos)) {
                _.deinit();
                return LineResult.failure(LogLineError.malformed("I/O error reading reflog"));
            }
            _.file_pos = npos;
            _.last_nl_pos = n + end;
        }
    }
}

/// Result of opening a `FileReverseLogIter`.
pub struct FileReverseLogIterResult {
    pub ok: bool = false;
    pub value: FileReverseLogIter = FileReverseLogIter {},
    pub err: ReflogError = ReflogError {},

    pub static fn success(it: FileReverseLogIter): FileReverseLogIterResult {
        return FileReverseLogIterResult { ok: true, value: it, err: ReflogError.ok() };
    }

    pub static fn failure(e: ReflogError): FileReverseLogIterResult {
        return FileReverseLogIterResult { ok: false, value: FileReverseLogIter {}, err: e };
    }
}

fn preadExactFd(fd: std.posix.fd_t, dst: []u8, offset: u64): bool {
    let total: usize = 0;
    while (total < dst.len) {
        const n = std.posix.pread(fd, dst[total..dst.len], offset + @as(u64, @intCast(total))) catch return false;
        if (n == 0) return false;
        total += n;
    }
    return true;
}

/// Returns `true` if Git's default rules auto-create a reflog for `relative_ref_name`.
pub fn shouldAutocreateReflog(relative_ref_name: []const u8): bool {
    return std.mem.startsWith(u8, relative_ref_name, "refs/heads/")
        || std.mem.startsWith(u8, relative_ref_name, "refs/remotes/")
        || std.mem.startsWith(u8, relative_ref_name, "refs/notes/")
        || std.mem.startsWith(u8, relative_ref_name, "refs/worktree/")
        || std.mem.eql(u8, relative_ref_name, "HEAD");
}

/// Read an entire reflog file at `log_path` into `buf` and return a `ForwardLogIter`,
/// or `null` if the reflog does not exist (or is a directory).
pub fn openForwardLogIter(log_path: []const u8, buf: *ByteBuf): ForwardLogIter? {
    if (isDirectory(log_path)) return null;
    if (!readFileToBuf(log_path, buf)) return null;
    return ForwardLogIter.init(buf.asSlice());
}

/// Read an entire reflog file at `log_path` into `buf` and return a `ReverseLogIter`,
/// or `null` if the reflog does not exist (or is a directory).
pub fn openReverseLogIter(log_path: []const u8, buf: *ByteBuf): ReverseLogIter? {
    if (isDirectory(log_path)) return null;
    if (!readFileToBuf(log_path, buf)) return null;
    return ReverseLogIter.init(buf.asSlice());
}

/// Append a single reflog entry to `log_path` according to `write_reflog` policy.
pub fn createOrAppendReflog(
    log_path: []const u8,
    relative_name: []const u8,
    write_reflog: WriteReflog,
    _shared_perms: SharedPermissions,
    previous_oid: ObjectId?,
    new_oid: ObjectId,
    committer: SignatureRef?,
    message: []const u8,
    force_create_reflog: bool,
): ReflogError {
    * = _shared_perms;
    if (write_reflog == WriteReflog.Disable) {
        return ReflogError.ok();
    }

    const msg_err = checkLogMessageNewlines(message);
    if (msg_err.isErr()) {
        return ReflogError.make(ReflogErrorKind.MessageContainsNewline, msg_err.message);
    }

    const force = force_create_reflog || write_reflog == WriteReflog.Always;
    const should_create = force || shouldAutocreateReflog(relative_name);

    if (should_create) {
        const pdir = parentPath(log_path);
        if (pdir.len > 0) {
            if (!dirCreateAll(pdir)) {
                return ReflogError.make(ReflogErrorKind.IoError, "Could not create reflog directory");
            }
        }
    }

    if (isDirectory(log_path)) {
        * = removeDirTree(log_path);
    }

    const exists = isRegularFile(log_path);
    if (!exists && !should_create) {
        return ReflogError.ok();
    }

    const sig = committer ?? return ReflogError.missingCommitter();
    const prev = previous_oid ?? ObjectId.nullId(new_oid.kind());

    let line_buf = ByteBuf.new();
    defer line_buf.deinit();
    if (exists) {
        * = readFileToBuf(log_path, &line_buf);
    }
    line_buf.writeOidHex(prev);
    line_buf.push(' ');
    line_buf.writeOidHex(new_oid);
    line_buf.push(' ');
    if (!writeSignatureRefToBuf(&line_buf, sig.trim())) {
        return ReflogError.make(ReflogErrorKind.InvalidLine, "Could not format committer signature");
    }
    if (message.len > 0) {
        line_buf.push('\t');
        appendSlice(&line_buf, message);
    }
    line_buf.push('\n');

    const io = std.Io.Threaded.global_single_threaded.io();
    const f = std.Io.Dir.createFile(.cwd(), io, log_path, .{ .truncate = true }) catch {
        return ReflogError.make(ReflogErrorKind.IoError, "Could not open reflog for appending");
    };
    defer f.close(io);
    f.writeStreamingAll(io, line_buf.asSlice()) catch {
        return ReflogError.make(ReflogErrorKind.IoError, "Could not append reflog entry");
    };

    return ReflogError.ok();
}
