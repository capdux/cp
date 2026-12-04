// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Criterion error types, diagnostic macros, and filesystem/serialization utilities.
// Mirrors `criterion/src/error.rs`, `criterion/src/macros_private.rs`, and `criterion/src/fs.rs`.

const FEATURE_STD: bool = true;
const FEATURE_CSV_OUTPUT: bool = true;

/// Maximum path buffer length in bytes for benchmark output paths.
pub const MAX_PATH_LEN: usize = 256;

/// Maximum error message buffer length in bytes.
pub const MAX_MSG_LEN: usize = 256;

/// Maximum serialized text buffer length in bytes for JSON/CSV/HTML fragments.
pub const MAX_TEXT_LEN: usize = 1024;

/// Maximum number of virtual filesystem entries stored in-memory when running
/// in pure zero-I/O mode.
pub const MAX_FS_ENTRIES: usize = 64;

/// Fixed-capacity UTF-8 text buffer used throughout Criterion for zero-allocation
/// path manipulation, formatting, and diagnostic messages.
@[Copy, Clone, PartialEq, Debug]
pub struct TextBuf {
    pub data: [256]u8;
    pub len: usize = 0;

    /// Creates a new empty `TextBuf`.
    pub static fn empty(): TextBuf {
        const zero: [256]u8 = [0; 256];
        return TextBuf { data: zero, len: 0 };
    }

    /// Creates a `TextBuf` from a byte slice, truncating if longer than 256 bytes.
    pub static fn fromSlice(s: []const u8): TextBuf {
        let buf = TextBuf.empty();
        buf.pushSlice(s);
        return buf;
    }

    /// Returns the active byte slice of this buffer.
    pub fn asSlice(): []const u8 {
        return _.data[0.._.len];
    }

    /// Returns the number of bytes currently stored.
    pub fn length(): usize {
        return _.len;
    }

    /// Returns true if the buffer is empty.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Clears the buffer contents.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Appends a single byte if capacity remains.
    pub fn pushByte(*_, b: u8) {
        if (_.len < MAX_MSG_LEN) {
            _.data[_.len] = b;
            _.len += 1;
        }
    }

    /// Appends a byte slice, truncating at capacity.
    pub fn pushSlice(*_, s: []const u8) {
        let i: usize = 0;
        while (i < s.len && _.len < MAX_MSG_LEN) {
            _.data[_.len] = s[i];
            _.len += 1;
            i += 1;
        }
    }

    /// Appends another `TextBuf` onto this buffer.
    pub fn pushBuf(*_, other: TextBuf) {
        _.pushSlice(other.data[0..other.len]);
    }

    /// Appends an unsigned 64-bit integer formatted in base 10.
    pub fn pushU64(*_, value: u64) {
        if (value == 0) {
            _.pushByte(48);
            return;
        }
        let tmp: [32]u8 = [0; 32];
        let mut_val = value;
        let count: usize = 0;
        while (mut_val > 0 && count < 32) {
            const digit = (mut_val % 10) as u8;
            tmp[count] = 48 + digit;
            mut_val = mut_val / 10;
            count += 1;
        }
        let k = count;
        while (k > 0) {
            k -= 1;
            _.pushByte(tmp[k]);
        }
    }

    /// Appends a signed 64-bit integer formatted in base 10.
    pub fn pushI64(*_, value: i64) {
        if (value < 0) {
            _.pushByte(45);
            const abs_val = (0 - value) as u64;
            _.pushU64(abs_val);
        } else {
            _.pushU64(value as u64);
        }
    }

    /// Appends a path component separated by `/`.
    pub fn pushPath(*_, segment: []const u8) {
        if (_.len > 0 && _.data[_.len - 1] != 47 && segment.len > 0 && segment[0] != 47) {
            _.pushByte(47);
        }
        _.pushSlice(segment);
    }

    /// Returns true if this buffer equals the given byte slice.
    pub fn equalsSlice(s: []const u8): bool {
        if (_.len != s.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.data[i] != s[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if this buffer starts with the given prefix.
    pub fn startsWith(prefix: []const u8): bool {
        if (prefix.len > _.len) {
            return false;
        }
        let i: usize = 0;
        while (i < prefix.len) {
            if (_.data[i] != prefix[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns true if this buffer contains the given substring.
    pub fn containsSlice(needle: []const u8): bool {
        if (needle.len == 0) {
            return true;
        }
        if (needle.len > _.len) {
            return false;
        }
        let i: usize = 0;
        while (i + needle.len <= _.len) {
            let matched = true;
            let j: usize = 0;
            while (j < needle.len) {
                if (_.data[i + j] != needle[j]) {
                    matched = false;
                    break;
                }
                j += 1;
            }
            if (matched) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Large fixed-capacity text buffer for rendered HTML, SVG, CSV, and JSON payloads.
@[Copy, Clone, PartialEq, Debug]
pub struct LargeBuf {
    pub data: [1024]u8;
    pub len: usize = 0;

    /// Creates an empty `LargeBuf`.
    pub static fn empty(): LargeBuf {
        const zero: [1024]u8 = [0; 1024];
        return LargeBuf { data: zero, len: 0 };
    }

    /// Returns the active slice of bytes.
    pub fn asSlice(): []const u8 {
        return _.data[0.._.len];
    }

    /// Clears the buffer.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Appends a single byte if within capacity.
    pub fn pushByte(*_, b: u8) {
        if (_.len < MAX_TEXT_LEN) {
            _.data[_.len] = b;
            _.len += 1;
        }
    }

    /// Appends a byte slice.
    pub fn pushSlice(*_, s: []const u8) {
        let i: usize = 0;
        while (i < s.len && _.len < MAX_TEXT_LEN) {
            _.data[_.len] = s[i];
            _.len += 1;
            i += 1;
        }
    }

    /// Appends a `TextBuf`.
    pub fn pushText(*_, t: TextBuf) {
        _.pushSlice(t.data[0..t.len]);
    }

    /// Appends an unsigned 64-bit integer.
    pub fn pushU64(*_, value: u64) {
        let tmp = TextBuf.empty();
        tmp.pushU64(value);
        _.pushText(tmp);
    }
}

/// Categorized error kinds matching `criterion::error::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CriterionErrorKind {
    /// Failed to access or open a file at `path`.
    AccessError,
    /// Failed to copy a file from `from` to `to`.
    CopyError,
    /// Failed to serialize or deserialize a JSON/CBOR artifact.
    SerdeError,
    /// Failed to write a CSV report record (`csv_output` feature).
    CsvError,
    /// Failed to read or write an IPC connection message.
    ConnectionError,
    /// Invalid configuration or empty sample input.
    InvalidInput,
}

/// Criterion error value carrying structured path and diagnostic context.
/// Mirrors `criterion::error::Error`.
@[Copy, Clone, PartialEq, Debug]
pub struct CriterionError {
    pub kind: CriterionErrorKind;
    pub path: TextBuf;
    pub to_path: TextBuf;
    pub detail: TextBuf;

    /// Constructs an `AccessError` for the given file path and reason.
    pub static fn accessError(path: []const u8, detail: []const u8): CriterionError {
        return CriterionError {
            kind: CriterionErrorKind.AccessError,
            path: TextBuf.fromSlice(path),
            to_path: TextBuf.empty(),
            detail: TextBuf.fromSlice(detail),
        };
    }

    /// Constructs a `CopyError` for copying `src_path` to `to`.
    pub static fn copyError(src_path: []const u8, to: []const u8, detail: []const u8): CriterionError {
        return CriterionError {
            kind: CriterionErrorKind.CopyError,
            path: TextBuf.fromSlice(src_path),
            to_path: TextBuf.fromSlice(to),
            detail: TextBuf.fromSlice(detail),
        };
    }

    /// Constructs a `SerdeError` for serialization failures at `path`.
    pub static fn serdeError(path: []const u8, detail: []const u8): CriterionError {
        return CriterionError {
            kind: CriterionErrorKind.SerdeError,
            path: TextBuf.fromSlice(path),
            to_path: TextBuf.empty(),
            detail: TextBuf.fromSlice(detail),
        };
    }

    /// Constructs a `CsvError` when the `csv_output` feature is enabled.
    @cfg(FEATURE_CSV_OUTPUT)
    pub static fn csvError(detail: []const u8): CriterionError {
        return CriterionError {
            kind: CriterionErrorKind.CsvError,
            path: TextBuf.empty(),
            to_path: TextBuf.empty(),
            detail: TextBuf.fromSlice(detail),
        };
    }

    /// Constructs a `ConnectionError` for cargo-criterion IPC failures.
    pub static fn connectionError(detail: []const u8): CriterionError {
        return CriterionError {
            kind: CriterionErrorKind.ConnectionError,
            path: TextBuf.empty(),
            to_path: TextBuf.empty(),
            detail: TextBuf.fromSlice(detail),
        };
    }

    /// Constructs an `InvalidInput` error.
    pub static fn invalidInput(detail: []const u8): CriterionError {
        return CriterionError {
            kind: CriterionErrorKind.InvalidInput,
            path: TextBuf.empty(),
            to_path: TextBuf.empty(),
            detail: TextBuf.fromSlice(detail),
        };
    }

    /// Returns the short static description matching `std::error::Error::description`.
    pub fn description(): []const u8 {
        match (_.kind) {
            CriterionErrorKind.AccessError => return "AccessError",
            CriterionErrorKind.CopyError => return "CopyError",
            CriterionErrorKind.SerdeError => return "SerdeError",
            CriterionErrorKind.CsvError => return "CsvError",
            CriterionErrorKind.ConnectionError => return "ConnectionError",
            CriterionErrorKind.InvalidInput => return "InvalidInput",
        }
    }

    /// Formats a human-readable error message matching `fmt::Display for Error`.
    pub fn formatDisplay(): TextBuf {
        let out = TextBuf.empty();
        match (_.kind) {
            CriterionErrorKind.AccessError => {
                out.pushSlice("Failed to access file ");
                out.pushBuf(_.path);
                out.pushSlice(": ");
                out.pushBuf(_.detail);
            }
            CriterionErrorKind.CopyError => {
                out.pushSlice("Failed to copy file ");
                out.pushBuf(_.path);
                out.pushSlice(" to ");
                out.pushBuf(_.to_path);
                out.pushSlice(": ");
                out.pushBuf(_.detail);
            }
            CriterionErrorKind.SerdeError => {
                out.pushSlice("Failed to read or write file ");
                out.pushBuf(_.path);
                out.pushSlice(" due to serialization error: ");
                out.pushBuf(_.detail);
            }
            CriterionErrorKind.CsvError => {
                out.pushSlice("CSV error: ");
                out.pushBuf(_.detail);
            }
            CriterionErrorKind.ConnectionError => {
                out.pushSlice("Connection error: ");
                out.pushBuf(_.detail);
            }
            CriterionErrorKind.InvalidInput => {
                out.pushSlice("Invalid input: ");
                out.pushBuf(_.detail);
            }
        }
        return out;
    }
}

/// Boolean result mirroring `criterion::error::Result<bool>`.
@[Copy, Clone, PartialEq, Debug]
pub struct BoolResult {
    pub ok: bool;
    pub value: bool;
    pub err: CriterionError;

    /// Constructs a successful `BoolResult`.
    pub static fn okVal(v: bool): BoolResult {
        return BoolResult { ok: true, value: v, err: CriterionError.invalidInput("") };
    }

    /// Constructs a failed `BoolResult`.
    pub static fn errVal(e: CriterionError): BoolResult {
        return BoolResult { ok: false, value: false, err: e };
    }
}

/// Buffer result mirroring `criterion::error::Result<LargeBuf>`.
@[Copy, Clone, PartialEq, Debug]
pub struct BufResult {
    pub ok: bool;
    pub value: LargeBuf;
    pub err: CriterionError;

    /// Constructs a successful `BufResult`.
    pub static fn okVal(v: LargeBuf): BufResult {
        return BufResult { ok: true, value: v, err: CriterionError.invalidInput("") };
    }

    /// Constructs a failed `BufResult`.
    pub static fn errVal(e: CriterionError): BufResult {
        return BufResult { ok: false, value: LargeBuf.empty(), err: e };
    }
}

// ============================================================================
// Migrated Rust `macro_rules!` #1, #2, #3, #4 from `criterion/src/macros_private.rs`:
//   1. `error!`
//   2. `info!`
//   3. `log_if_err!`
//   4. `try_else_return!`
// ============================================================================

/// Diagnostic log ring buffer capturing Criterion error and debug messages.
@[Copy, Clone, PartialEq, Debug]
pub struct DiagnosticLog {
    pub debug_enabled: bool;
    pub error_count: usize;
    pub info_count: usize;
    pub last_message: TextBuf;

    /// Creates a new diagnostic logger with debug output flag.
    pub static fn create(debug_enabled: bool): DiagnosticLog {
        return DiagnosticLog {
            debug_enabled: debug_enabled,
            error_count: 0,
            info_count: 0,
            last_message: TextBuf.empty(),
        };
    }

    /// Migrated `error!` macro (`macros_private.rs`): formats and records
    /// `"Criterion.rs ERROR: <msg>"`.
    pub fn macroError(*_, msg: []const u8): TextBuf {
        let out = TextBuf.fromSlice("Criterion.rs ERROR: ");
        out.pushSlice(msg);
        _.error_count += 1;
        _.last_message = out;
        return out;
    }

    /// Migrated `info!` macro (`macros_private.rs`): formats and records
    /// `"Criterion.rs DEBUG: <msg>"` when `debug_enabled` is true.
    pub fn macroInfo(*_, msg: []const u8): TextBuf {
        if (!_.debug_enabled) {
            return TextBuf.empty();
        }
        let out = TextBuf.fromSlice("Criterion.rs DEBUG: ");
        out.pushSlice(msg);
        _.info_count += 1;
        _.last_message = out;
        return out;
    }

    /// Logs a `CriterionError` matching `criterion::error::log_error`.
    pub fn logError(*_, e: CriterionError): TextBuf {
        const display = e.formatDisplay();
        let msg = TextBuf.fromSlice("error: ");
        msg.pushBuf(display);
        return _.macroError(msg.asSlice());
    }

    /// Migrated `log_if_err!` macro (`macros_private.rs`): logs error if `!res.ok`
    /// and ignores `Ok` values.
    pub fn macroLogIfErr(*_, res: BoolResult): bool {
        if (!res.ok) {
            * = _.logError(res.err);
            return false;
        }
        return true;
    }

    /// Migrated `try_else_return!` macro (`macros_private.rs`): unwraps `res.value`
    /// on success, or logs the error and returns `fallback` on failure.
    pub fn macroTryElseReturn(*_, res: BufResult, fallback: LargeBuf): LargeBuf {
        if (res.ok) {
            return res.value;
        }
        * = _.logError(res.err);
        return fallback;
    }
}

/// Standalone `log_error` helper matching `criterion::error::log_error`.
pub fn logError(e: CriterionError): TextBuf {
    let logger = DiagnosticLog.create(false);
    return logger.logError(e);
}

// ============================================================================
// Filesystem helpers mirroring `criterion/src/fs.rs`
// ============================================================================

/// In-memory virtual file entry for deterministic pure-CP baseline persistence.
@[Copy, Clone, PartialEq, Debug]
pub struct VirtualFile {
    pub occupied: bool;
    pub is_dir: bool;
    pub path: TextBuf;
    pub content: LargeBuf;

    /// Creates an empty unoccupied virtual file slot.
    pub static fn empty(): VirtualFile {
        return VirtualFile {
            occupied: false,
            is_dir: false,
            path: TextBuf.empty(),
            content: LargeBuf.empty(),
        };
    }
}

/// Deterministic in-memory filesystem store mirroring `criterion::fs` operations
/// (`load`, `save`, `mkdirp`, `cp`, `is_dir`, `list_existing_benchmarks`).
@cfg(FEATURE_STD)
pub struct CriterionFs {
    pub entries: [64]VirtualFile;
    pub count: usize = 0;

    /// Creates a new empty `CriterionFs`.
    pub static fn create(): CriterionFs {
        const entries: [64]VirtualFile = [VirtualFile.empty(); 64];
        return CriterionFs {
            entries: entries,
            count: 0,
        };
    }

    /// Checks whether a directory exists at `path`.
    pub fn isDir(path: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].occupied && _.entries[i].is_dir && _.entries[i].path.equalsSlice(path)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Creates a directory (and any parent markers) matching `fs::mkdirp`.
    pub fn mkdirp(*_, path: []const u8): BoolResult {
        if (_.isDir(path)) {
            return BoolResult.okVal(true);
        }
        if (_.count >= MAX_FS_ENTRIES) {
            return BoolResult.errVal(CriterionError.accessError(path, "virtual fs capacity exceeded"));
        }
        let entry = VirtualFile.empty();
        entry.occupied = true;
        entry.is_dir = true;
        entry.path = TextBuf.fromSlice(path);
        _.entries[_.count] = entry;
        _.count += 1;
        return BoolResult.okVal(true);
    }

    /// Saves serialized content to `path`, matching `fs::save`.
    pub fn save(*_, content: LargeBuf, path: []const u8): BoolResult {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].occupied && !_.entries[i].is_dir && _.entries[i].path.equalsSlice(path)) {
                _.entries[i].content = content;
                return BoolResult.okVal(true);
            }
            i += 1;
        }
        if (_.count >= MAX_FS_ENTRIES) {
            return BoolResult.errVal(CriterionError.accessError(path, "virtual fs full"));
        }
        let entry = VirtualFile.empty();
        entry.occupied = true;
        entry.is_dir = false;
        entry.path = TextBuf.fromSlice(path);
        entry.content = content;
        _.entries[_.count] = entry;
        _.count += 1;
        return BoolResult.okVal(true);
    }

    /// Loads serialized content from `path`, matching `fs::load`.
    pub fn load(path: []const u8): BufResult {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].occupied && !_.entries[i].is_dir && _.entries[i].path.equalsSlice(path)) {
                return BufResult.okVal(_.entries[i].content);
            }
            i += 1;
        }
        return BufResult.errVal(CriterionError.accessError(path, "file not found"));
    }

    /// Copies a file from `src_path` to `to`, matching `fs::cp`.
    pub fn cp(*_, src_path: []const u8, to: []const u8): BoolResult {
        const loaded = _.load(src_path);
        if (!loaded.ok) {
            return BoolResult.errVal(CriterionError.copyError(src_path, to, "source not found"));
        }
        return _.save(loaded.value, to);
    }

    /// Counts existing files under a given directory prefix.
    pub fn countUnderPrefix(prefix: []const u8): usize {
        let found: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].occupied && !_.entries[i].is_dir && _.entries[i].path.startsWith(prefix)) {
                found += 1;
            }
            i += 1;
        }
        return found;
    }
}

/// Sanitizes a benchmark ID into a filesystem-safe directory name.
/// Replaces `/`, `\`, `:`, `*`, `?`, `"`, `<`, `>`, `|` with `_`.
pub fn makeFilenameSafe(raw: []const u8): TextBuf {
    let out = TextBuf.empty();
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c == 47 || c == 92 || c == 58 || c == 42 || c == 63 || c == 34 || c == 60 || c == 62 || c == 124) {
            out.pushByte(95);
        } else {
            out.pushByte(c);
        }
        i += 1;
    }
    return out;
}
