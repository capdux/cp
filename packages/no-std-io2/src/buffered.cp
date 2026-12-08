// packages/no-std-io2/src/buffered.cp — BufReader, BufWriter, LineWriter, IntoInnerError, SplitIter, LinesIter (mirrors no_std_io2::io::buffered)
const std = @import("std");
import {
    IoError,
    ErrorKind,
    SizeResult,
    U64Result,
    UnitResult,
    SliceResult,
    SeekFrom,
} from "./error.cp";
import {
    AnyReader,
    AnyWriter,
    AnySeeker,
} from "./traits.cp";
import {
    memchr,
    memrchr,
    isValidUtf8,
} from "./util.cp";

/// Default internal buffer size for fixed-stack `BufReader`, `BufWriter`, and `LineWriter`.
pub const BUFFERED_DEFAULT_CAP: usize = 4096;

/// An error returned by `BufWriter.intoInner` / `LineWriter.intoInner` when flushing fails.
/// Mirrors `no_std_io2::io::IntoInnerError<W>`.
pub struct IntoInnerError {
    pub writer: AnyWriter,
    pub err: IoError,

    pub static fn init(writer: AnyWriter, err: IoError): IntoInnerError {
        return IntoInnerError { writer: writer, err: err };
    }

    pub fn errorRef(): IoError {
        return _.err;
    }

    pub fn intoError(): IoError {
        return _.err;
    }

    pub fn intoInner(): AnyWriter {
        return _.writer;
    }
}

/// Result of `intoInner()` on `BufWriter` or `LineWriter`.
pub struct IntoInnerResult {
    pub writer: AnyWriter,
    pub err: IntoInnerError?,

    pub static fn ok(w: AnyWriter): IntoInnerResult {
        return IntoInnerResult { writer: w, err: null };
    }

    pub static fn fail(e: IntoInnerError): IntoInnerResult {
        return IntoInnerResult { writer: e.writer, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

/// The `BufReader` struct adds buffering to any `AnyReader`.
/// Mirrors `no_std_io2::io::BufReader<R, const S: usize>` with configurable logical capacity
/// up to `BUFFERED_DEFAULT_CAP` (zero heap allocation, 100% `no_std` friendly).
pub struct BufReader {
    inner: AnyReader,
    buf: [BUFFERED_DEFAULT_CAP]u8,
    cap: usize,
    pos: usize,
    filled: usize,

    /// Create a new `BufReader` with default buffer capacity (`BUFFERED_DEFAULT_CAP`).
    pub static fn new(inner: AnyReader): BufReader {
        return BufReader.withCapacity(BUFFERED_DEFAULT_CAP, inner);
    }

    /// Create a new `BufReader` with a specified buffer capacity (clamped to `BUFFERED_DEFAULT_CAP`).
    pub static fn withCapacity(capBytes: usize, inner: AnyReader): BufReader {
        const effCap = if (capBytes == 0) 1 else if (capBytes > BUFFERED_DEFAULT_CAP) BUFFERED_DEFAULT_CAP else capBytes;
        return BufReader {
            inner: inner,
            buf: std.mem.zeroes([BUFFERED_DEFAULT_CAP]u8),
            cap: effCap,
            pos: 0,
            filled: 0,
        };
    }

    /// Return the underlying `AnyReader`.
    pub fn getRef(): AnyReader {
        return _.inner;
    }

    /// Consume and return the underlying `AnyReader` (discarding unread buffered bytes).
    pub fn intoInner(): AnyReader {
        return _.inner;
    }

    /// Return the currently buffered unread slice.
    pub fn buffer(): []const u8 {
        return _.buf[_.pos.._.filled];
    }

    /// Return the configured capacity of the internal buffer.
    pub fn capacity(): usize {
        return _.cap;
    }

    /// Discard the internal buffer contents.
    pub fn discardBuffer(*_) {
        _.pos = 0;
        _.filled = 0;
    }

    /// Returns true if the buffer has unread bytes or the underlying reader yields more bytes.
    pub fn hasDataLeft(*_): bool {
        const res = _.fillBuf();
        if (res.isErr()) return false;
        return res.slice.len > 0;
    }

    /// `BufRead::fill_buf` — fill the internal buffer if empty and return the buffered slice.
    pub fn fillBuf(*_): SliceResult {
        if (_.pos >= _.filled) {
            const r = _.inner.read(_.buf[0.._.cap]);
            if (err := r.err) return SliceResult.fail(err);
            _.pos = 0;
            _.filled = r.value;
        }
        return SliceResult.ok(_.buf[_.pos.._.filled]);
    }

    /// `BufRead::consume` — mark `amt` bytes of the internal buffer as consumed.
    pub fn consume(*_, amt: usize) {
        const avail = _.filled - _.pos;
        const step = if (amt < avail) amt else avail;
        _.pos += step;
    }

    /// `Read::read` — read bytes into `out`, bypassing the internal buffer for large empty-buffer reads.
    pub fn read(*_, out: []u8): SizeResult {
        if (out.len == 0) return SizeResult.ok(0);
        // If internal buffer is empty and caller wants >= cap bytes, bypass buffer directly.
        if (_.pos == _.filled and out.len >= _.cap) {
            _.discardBuffer();
            return _.inner.read(out);
        }
        const avail = _.fillBuf();
        if (err := avail.err) return SizeResult.fail(err);
        if (avail.slice.len == 0) return SizeResult.ok(0);
        const n = if (out.len < avail.slice.len) out.len else avail.slice.len;
        @memcpy(out[0..n], avail.slice[0..n]);
        _.consume(n);
        return SizeResult.ok(n);
    }

    /// `Read::read_exact` — fill `out` completely or fail with `UnexpectedEof`.
    pub fn readExact(*_, out: []u8): UnitResult {
        let offset: usize = 0;
        while (offset < out.len) {
            const r = _.read(out[offset..]);
            if (err := r.err) {
                if (err.isKind(.Interrupted)) continue;
                return UnitResult.fail(err);
            }
            if (r.value == 0) {
                return UnitResult.fail(IoError.new(.UnexpectedEof, "failed to fill whole buffer"));
            }
            offset += r.value;
        }
        return UnitResult.ok();
    }

    /// `Read::read_to_end` — drain buffered bytes and read remaining bytes until EOF.
    pub fn readToEnd(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        let total: usize = 0;
        while (true) {
            const avail = _.fillBuf();
            if (err := avail.err) {
                if (err.isKind(.Interrupted)) continue;
                return SizeResult.fail(err);
            }
            if (avail.slice.len == 0) return SizeResult.ok(total);
            out.appendSlice(allocator, avail.slice) catch {
                return SizeResult.failKind(.OutOfMemory);
            };
            const n = avail.slice.len;
            _.consume(n);
            total += n;
        }
    }

    /// `Read::read_to_string` — read until EOF and validate UTF-8.
    pub fn readToString(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        const startLen = out.items.len;
        const r = _.readToEnd(out, allocator);
        if (r.isErr()) return r;
        if (!isValidUtf8(out.items[startLen..])) {
            out.items.len = startLen;
            return SizeResult.fail(IoError.new(.InvalidData, "stream did not contain valid UTF-8"));
        }
        return r;
    }

    /// `BufRead::read_until` — read all bytes into `out` until `delim` (inclusive) or EOF.
    pub fn readUntil(
        *_,
        delim: u8,
        out: *std.ArrayListUnmanaged(u8),
        allocator: std.mem.Allocator,
    ): SizeResult {
        let total: usize = 0;
        while (true) {
            const avail = _.fillBuf();
            if (err := avail.err) {
                if (err.isKind(.Interrupted)) continue;
                return SizeResult.fail(err);
            }
            if (avail.slice.len == 0) return SizeResult.ok(total);

            if (idx := memchr(delim, avail.slice)) {
                const take = idx + 1;
                out.appendSlice(allocator, avail.slice[0..take]) catch {
                    return SizeResult.failKind(.OutOfMemory);
                };
                _.consume(take);
                total += take;
                return SizeResult.ok(total);
            } else {
                const n = avail.slice.len;
                out.appendSlice(allocator, avail.slice) catch {
                    return SizeResult.failKind(.OutOfMemory);
                };
                _.consume(n);
                total += n;
            }
        }
    }

    /// `BufRead::skip_until` — skip all bytes until `delim` (inclusive) or EOF, returning count skipped.
    pub fn skipUntil(*_, delim: u8): SizeResult {
        let total: usize = 0;
        while (true) {
            const avail = _.fillBuf();
            if (err := avail.err) {
                if (err.isKind(.Interrupted)) continue;
                return SizeResult.fail(err);
            }
            if (avail.slice.len == 0) return SizeResult.ok(total);

            if (idx := memchr(delim, avail.slice)) {
                const take = idx + 1;
                _.consume(take);
                total += take;
                return SizeResult.ok(total);
            } else {
                const n = avail.slice.len;
                _.consume(n);
                total += n;
            }
        }
    }

    /// `BufRead::read_line` — read until `\n` (inclusive) or EOF, validating UTF-8.
    pub fn readLine(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        const startLen = out.items.len;
        const r = _.readUntil('\n', out, allocator);
        if (r.isErr()) return r;
        if (!isValidUtf8(out.items[startLen..])) {
            out.items.len = startLen;
            return SizeResult.fail(IoError.new(.InvalidData, "stream did not contain valid UTF-8"));
        }
        return r;
    }

    /// Seek via an `AnySeeker` bound to the same underlying stream, keeping the buffer
    /// valid on relative seeks inside the currently buffered range (mirrors `BufReader::seek_relative`).
    pub fn seekRelative(*_, seeker: AnySeeker, offset: i64): UnitResult {
        const curPos: i64 = @intCast(_.pos);
        const curFilled: i64 = @intCast(_.filled);
        if (offset >= -curPos and offset <= (curFilled - curPos)) {
            const nextPos: i64 = curPos + offset;
            _.pos = @intCast(nextPos);
            return UnitResult.ok();
        }
        // Adjust for unread buffered bytes before seeking underlying stream
        const remainder: i64 = curFilled - curPos;
        _.discardBuffer();
        return seeker.seekRelative(offset - remainder);
    }

    /// Expose this `BufReader` as an `AnyReader`.
    pub fn asReader(*_): AnyReader {
        return AnyReader { ctx: unsafe { @ptrCast(_) }, readFn: bufReaderReadThunk };
    }

    /// Return a `SplitIter` splitting on `delim`.
    pub fn split(*_, delim: u8): SplitIter {
        return SplitIter.init(_, delim);
    }

    /// Return a `LinesIter` yielding lines stripped of `\n` / `\r\n`.
    pub fn lines(*_): LinesIter {
        return LinesIter.init(_);
    }
}

fn bufReaderReadThunk(ctx: *anyopaque, out: []u8): SizeResult {
    const br: *BufReader = unsafe { @ptrCast(@alignCast(ctx)) };
    return br.read(out);
}

/// Iterator over chunks delimited by a byte from a `BufReader` (mirrors `std::io::Split`).
pub struct SplitIter {
    reader: *BufReader,
    delim: u8,

    pub static fn init(reader: *BufReader, delim: u8): SplitIter {
        return SplitIter { reader: reader, delim: delim };
    }

    /// Read the next segment (delimiter stripped) into `out`.
    /// Returns `SizeResult.ok(0)` on EOF (when nothing was read).
    pub fn next(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        out.clearRetainingCapacity();
        const r = _.reader.readUntil(_.delim, out, allocator);
        if (r.isErr() or r.value == 0) return r;
        if (out.items.len > 0 and out.items[out.items.len - 1] == _.delim) {
            out.items.len -= 1;
        }
        return SizeResult.ok(r.value);
    }
}

/// Iterator over UTF-8 lines from a `BufReader`, stripping trailing `\n` and `\r\n`
/// (mirrors `std::io::Lines`).
pub struct LinesIter {
    reader: *BufReader,

    pub static fn init(reader: *BufReader): LinesIter {
        return LinesIter { reader: reader };
    }

    /// Read the next line into `out` (with trailing `\n` or `\r\n` removed).
    /// Returns `SizeResult.ok(0)` on EOF.
    pub fn next(*_, out: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): SizeResult {
        out.clearRetainingCapacity();
        const r = _.reader.readLine(out, allocator);
        if (r.isErr() or r.value == 0) return r;
        if (out.items.len > 0 and out.items[out.items.len - 1] == '\n') {
            out.items.len -= 1;
            if (out.items.len > 0 and out.items[out.items.len - 1] == '\r') {
                out.items.len -= 1;
            }
        }
        return SizeResult.ok(r.value);
    }
}

/// Wraps an `AnyWriter` and buffers its output (mirrors `no_std_io2::io::BufWriter<W, const S: usize>`).
pub struct BufWriter {
    inner: AnyWriter,
    buf: [BUFFERED_DEFAULT_CAP]u8,
    cap: usize,
    len: usize,
    panicked: bool,

    pub static fn new(inner: AnyWriter): BufWriter {
        return BufWriter.withCapacity(BUFFERED_DEFAULT_CAP, inner);
    }

    pub static fn withCapacity(capBytes: usize, inner: AnyWriter): BufWriter {
        const effCap = if (capBytes == 0) 1 else if (capBytes > BUFFERED_DEFAULT_CAP) BUFFERED_DEFAULT_CAP else capBytes;
        return BufWriter {
            inner: inner,
            buf: std.mem.zeroes([BUFFERED_DEFAULT_CAP]u8),
            cap: effCap,
            len: 0,
            panicked: false,
        };
    }

    pub fn getRef(): AnyWriter {
        return _.inner;
    }

    pub fn buffer(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn capacity(): usize {
        return _.cap;
    }

    pub fn spareCapacity(): usize {
        return _.cap - _.len;
    }

    /// Flush only the internal buffer to `inner` without calling `inner.flush()`.
    pub fn flushBuf(*_): UnitResult {
        let written: usize = 0;
        const total = _.len;
        let ret = UnitResult.ok();

        while (written < total) {
            const w = _.inner.write(_.buf[written..total]);
            if (err := w.err) {
                if (err.isKind(.Interrupted)) continue;
                ret = UnitResult.fail(err);
                break;
            }
            if (w.value == 0) {
                ret = UnitResult.fail(IoError.new(.WriteZero, "failed to write the buffered data"));
                break;
            }
            written += w.value;
        }

        if (written > 0) {
            const rem = total - written;
            if (rem > 0) {
                std.mem.copyForwards(u8, _.buf[0..rem], _.buf[written..total]);
            }
            _.len = rem;
        }
        return ret;
    }

    /// `Write::write` — buffer small writes, flush and bypass on large writes.
    pub fn write(*_, data: []const u8): SizeResult {
        if (data.len == 0) return SizeResult.ok(0);
        if (data.len > _.spareCapacity()) {
            const f = _.flushBuf();
            if (err := f.err) return SizeResult.fail(err);
        }
        if (data.len >= _.cap) {
            return _.inner.write(data);
        }
        @memcpy(_.buf[_.len.._.len + data.len], data);
        _.len += data.len;
        return SizeResult.ok(data.len);
    }

    /// `Write::write_all` — write all bytes through the buffer.
    pub fn writeAll(*_, data: []const u8): UnitResult {
        if (data.len <= _.spareCapacity()) {
            @memcpy(_.buf[_.len.._.len + data.len], data);
            _.len += data.len;
            return UnitResult.ok();
        }
        const f = _.flushBuf();
        if (f.isErr()) return f;
        if (data.len >= _.cap) {
            return _.inner.writeAll(data);
        }
        @memcpy(_.buf[0..data.len], data);
        _.len = data.len;
        return UnitResult.ok();
    }

    /// `Write::flush` — flush internal buffer and then flush underlying writer.
    pub fn flush(*_): UnitResult {
        const f = _.flushBuf();
        if (f.isErr()) return f;
        return _.inner.flush();
    }

    /// Unwrap this `BufWriter`, flushing buffered data first.
    /// Returns `IntoInnerError` if flushing fails.
    pub fn intoInner(*_): IntoInnerResult {
        const f = _.flushBuf();
        if (err := f.err) {
            return IntoInnerResult.fail(IntoInnerError.init(_.inner, err));
        }
        return IntoInnerResult.ok(_.inner);
    }

    /// Expose this `BufWriter` as an `AnyWriter`.
    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: bufWriterWriteThunk,
            flushFn: bufWriterFlushThunk,
        };
    }
}

fn bufWriterWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const bw: *BufWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return bw.write(data);
}

fn bufWriterFlushThunk(ctx: *anyopaque): UnitResult {
    const bw: *BufWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return bw.flush();
}

/// Wraps an `AnyWriter` and flushes automatically whenever a newline (`\n`) is detected.
/// Mirrors `no_std_io2::io::LineWriter<W, const S: usize>`.
pub struct LineWriter {
    inner: BufWriter,

    pub static fn new(inner: AnyWriter): LineWriter {
        return LineWriter { inner: BufWriter.new(inner) };
    }

    pub static fn withCapacity(capBytes: usize, inner: AnyWriter): LineWriter {
        return LineWriter { inner: BufWriter.withCapacity(capBytes, inner) };
    }

    pub fn getRef(): AnyWriter {
        return _.inner.getRef();
    }

    pub fn buffer(): []const u8 {
        return _.inner.buffer();
    }

    pub fn capacity(): usize {
        return _.inner.capacity();
    }

    /// `Write::write` — flushes immediately through the last `\n` in `data`, buffering any remainder.
    pub fn write(*_, data: []const u8): SizeResult {
        if (data.len == 0) return SizeResult.ok(0);

        if (nlIdx := memrchr('\n', data)) {
            const flushExisting = _.inner.flushBuf();
            if (err := flushExisting.err) return SizeResult.fail(err);

            const throughNl = data[0..nlIdx + 1];
            const w = _.inner.inner.writeAll(throughNl);
            if (err := w.err) return SizeResult.fail(err);

            const tail = data[nlIdx + 1..];
            if (tail.len > 0) {
                const wt = _.inner.writeAll(tail);
                if (err := wt.err) return SizeResult.fail(err);
            }
            return SizeResult.ok(data.len);
        }

        return _.inner.write(data);
    }

    /// `Write::write_all` — write all bytes with newline-triggered flushing.
    pub fn writeAll(*_, data: []const u8): UnitResult {
        const res = _.write(data);
        if (err := res.err) return UnitResult.fail(err);
        if (res.value < data.len) {
            return UnitResult.failKind(.WriteZero);
        }
        return UnitResult.ok();
    }

    /// `Write::flush` — flush buffered bytes and underlying writer.
    pub fn flush(*_): UnitResult {
        return _.inner.flush();
    }

    /// Flush and unwrap into the underlying `AnyWriter`.
    pub fn intoInner(*_): IntoInnerResult {
        return _.inner.intoInner();
    }

    pub fn asWriter(*_): AnyWriter {
        return AnyWriter {
            ctx: unsafe { @ptrCast(_) },
            writeFn: lineWriterWriteThunk,
            flushFn: lineWriterFlushThunk,
        };
    }
}

fn lineWriterWriteThunk(ctx: *anyopaque, data: []const u8): SizeResult {
    const lw: *LineWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return lw.write(data);
}

fn lineWriterFlushThunk(ctx: *anyopaque): UnitResult {
    const lw: *LineWriter = unsafe { @ptrCast(@alignCast(ctx)) };
    return lw.flush();
}
