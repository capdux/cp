// Git index Entry, EntryMode, Flags, Stage, Stat, and serialization (crates.io/gix-index@0.59.0)
const std = @import("std");
import { ObjectId, Ordering, compareBytes } from "gix-hash";
import {
    ByteRange,
    FileTime,
    appendBeU16,
    appendBeU32,
    encodeVarInt,
} from "./version.cp";
import { Metadata } from "./fs.cp";

/// Raw numeric representation of an entry stage (`0..=3`).
pub type StageRaw = u32;

/// The merge stage of an index entry.
pub enum Stage {
    /// Default unconflicted entry (stage 0).
    Unconflicted,
    /// Common ancestor / base version during a merge conflict (stage 1).
    Base,
    /// Local ("ours") version during a merge conflict (stage 2).
    Ours,
    /// Remote ("theirs") version during a merge conflict (stage 3).
    Theirs,

    /// Convert to raw stage number (`0..=3`).
    pub fn toRaw(): StageRaw {
        return switch (_) {
            Stage.Unconflicted => 0,
            Stage.Base => 1,
            Stage.Ours => 2,
            Stage.Theirs => 3,
        };
    }

    /// Convert from raw stage number (`0..=3`). Returns `null` if out of range.
    pub static fn fromRaw(raw: StageRaw): Stage? {
        if (raw == 0) return Stage.Unconflicted;
        if (raw == 1) return Stage.Base;
        if (raw == 2) return Stage.Ours;
        if (raw == 3) return Stage.Theirs;
        return null;
    }

    /// Compare two stages in ascending numeric order.
    pub fn cmp(other: Stage): Ordering {
        const a = _.toRaw();
        const b = other.toRaw();
        if (a < b) return Ordering.Less;
        if (a > b) return Ordering.Greater;
        return Ordering.Equal;
    }

    /// Fixed-width debug label matching `gix-index` debug output.
    pub fn debugLabel(): []const u8 {
        return switch (_) {
            Stage.Unconflicted => "       ",
            Stage.Base => "BASE   ",
            Stage.Ours => "OURS   ",
            Stage.Theirs => "THEIRS ",
        };
    }
}

/// Kind of change needed to bring an index `EntryMode` in sync with filesystem metadata.
pub enum ModeChangeKind {
    /// The entry type changed (e.g., symlink -> file or file -> submodule).
    Type,
    /// The executable permission bit of a regular file flipped.
    ExecutableBit,
}

/// A change needed to bring an index `EntryMode` in sync with filesystem metadata.
pub struct ModeChange {
    pub kind: ModeChangeKind,
    pub new_mode: EntryMode = EntryMode.FILE,

    pub static fn typeChange(new_mode: EntryMode): ModeChange {
        return ModeChange{ kind: ModeChangeKind.Type, new_mode: new_mode };
    }

    pub static fn executableBit(): ModeChange {
        return ModeChange{ kind: ModeChangeKind.ExecutableBit, new_mode: EntryMode.FILE };
    }

    /// Apply this change to `mode` and return the updated `EntryMode`.
    pub fn apply(mode: EntryMode): EntryMode {
        if (_.kind == ModeChangeKind.Type) return _.new_mode;
        if (mode.eql(EntryMode.FILE)) return EntryMode.FILE_EXECUTABLE;
        if (mode.eql(EntryMode.FILE_EXECUTABLE)) return EntryMode.FILE;
        return mode;
    }
}

/// Bitflags describing the kind of file stored in a Git index entry.
/// Mirrors `gix_index::entry::Mode`.
pub struct EntryMode {
    pub raw: u32 = 0,

    /// Directory (sparse-checkout cone-mode directory entry): `0o040000`.
    pub const DIR: EntryMode = EntryMode{ raw: 0o040000 };
    /// Regular non-executable file: `0o100644`.
    pub const FILE: EntryMode = EntryMode{ raw: 0o100644 };
    /// Regular executable file: `0o100755`.
    pub const FILE_EXECUTABLE: EntryMode = EntryMode{ raw: 0o100755 };
    /// Symbolic link: `0o120000`.
    pub const SYMLINK: EntryMode = EntryMode{ raw: 0o120000 };
    /// Git submodule commit (gitlink): `0o160000`.
    pub const COMMIT: EntryMode = EntryMode{ raw: 0o160000 };

    /// Mask of all valid mode bits.
    pub const ALL_BITS: u32 = 0o040000 | 0o100644 | 0o100755 | 0o120000 | 0o160000;

    /// Construct from raw bits, returning `null` if unknown bits are set.
    pub static fn fromBits(raw_bits: u32): EntryMode? {
        if ((raw_bits & ~EntryMode.ALL_BITS) != 0) return null;
        return EntryMode{ raw: raw_bits };
    }

    /// Construct from raw bits, truncating any unrecognized bits (matches `bitflags::from_bits_truncate`).
    pub static fn fromBitsTruncate(raw_bits: u32): EntryMode {
        return EntryMode{ raw: raw_bits & EntryMode.ALL_BITS };
    }

    /// Construct from a raw Git tree entry mode (`0o040000`, `0o100644`, `0o100755`, `0o120000`, `0o160000`).
    pub static fn fromTreeModeRaw(raw_mode: u32): EntryMode? {
        if (raw_mode == 0o040000) return EntryMode.DIR;
        if (raw_mode == 0o100644) return EntryMode.FILE;
        if (raw_mode == 0o100755) return EntryMode.FILE_EXECUTABLE;
        if (raw_mode == 0o120000) return EntryMode.SYMLINK;
        if (raw_mode == 0o160000) return EntryMode.COMMIT;
        return null;
    }

    /// Convert to a raw Git tree entry mode (`u16`) if this represents a valid tree mode.
    pub fn toTreeModeRaw(): u16? {
        if (_.raw == 0o040000) return 0o040000;
        if (_.raw == 0o100644) return 0o100644;
        if (_.raw == 0o100755) return 0o100755;
        if (_.raw == 0o120000) return 0o120000;
        if (_.raw == 0o160000) return 0o160000;
        return null;
    }

    /// Return the raw `u32` bit pattern.
    pub fn bits(): u32 {
        return _.raw;
    }

    /// Equality comparison.
    pub fn eql(other: EntryMode): bool {
        return _.raw == other.raw;
    }

    /// Return `true` if this is a sparse directory entry (`Mode::DIR`).
    pub fn isSparse(): bool {
        return _.raw == EntryMode.DIR.raw;
    }

    /// Return `true` if this is a submodule entry (`Mode::COMMIT == Mode::DIR | Mode::SYMLINK`).
    pub fn isSubmodule(): bool {
        return _.raw == (EntryMode.DIR.raw | EntryMode.SYMLINK.raw);
    }

    /// Return `true` if this entry acts as a directory for ignore and sparse-pattern matching.
    pub fn isDirForPatternMatching(): bool {
        return _.isSparse() || _.isSubmodule();
    }

    /// Return `true` if this is a regular file (executable or non-executable).
    pub fn isFile(): bool {
        return _.raw == EntryMode.FILE.raw || _.raw == EntryMode.FILE_EXECUTABLE.raw;
    }

    /// Return `true` if this is an executable regular file.
    pub fn isExecutable(): bool {
        return _.raw == EntryMode.FILE_EXECUTABLE.raw;
    }

    /// Return `true` if this is a symbolic link.
    pub fn isSymlink(): bool {
        return _.raw == EntryMode.SYMLINK.raw;
    }

    /// Compare this mode to filesystem `Metadata` and return the `ModeChange` needed, if any.
    pub fn changeToMatchFs(
        stat: Metadata,
        has_symlinks: bool,
        executable_bit: bool,
    ): ModeChange? {
        return _.changeToMatchFsWithValues(
            stat.isFile(),
            stat.isDir(),
            stat.isSymlink(),
            stat.isExecutable(),
            has_symlinks,
            executable_bit,
        );
    }

    /// Like `changeToMatchFs`, accepting pre-extracted file-type and permission booleans.
    pub fn changeToMatchFsWithValues(
        is_file: bool,
        is_dir: bool,
        is_symlink: bool,
        is_executable: bool,
        has_symlinks: bool,
        executable_bit: bool,
    ): ModeChange? {
        let needs_type_change = false;
        if (_.raw == EntryMode.FILE.raw) {
            if (!is_file) {
                needs_type_change = true;
            } else if (executable_bit && is_executable) {
                return ModeChange.executableBit();
            } else {
                return null;
            }
        } else if (_.raw == EntryMode.FILE_EXECUTABLE.raw) {
            if (is_dir || is_symlink) {
                needs_type_change = true;
            } else if (executable_bit && !is_executable) {
                return ModeChange.executableBit();
            } else {
                return null;
            }
        } else if (_.raw == EntryMode.SYMLINK.raw) {
            if (is_symlink) return null;
            if (has_symlinks && !is_symlink) {
                needs_type_change = true;
            } else if (!has_symlinks && !is_file) {
                needs_type_change = true;
            } else {
                return null;
            }
        } else if (_.raw == EntryMode.COMMIT.raw || _.raw == EntryMode.DIR.raw) {
            if (!is_dir) {
                needs_type_change = true;
            } else {
                return null;
            }
        } else {
            return null;
        }

        if (!needs_type_change) return null;
        const new_mode = if (is_dir)
            EntryMode.COMMIT
        else if (executable_bit && is_executable)
            EntryMode.FILE_EXECUTABLE
        else if (is_symlink)
            EntryMode.SYMLINK
        else
            EntryMode.FILE;
        return ModeChange.typeChange(new_mode);
    }
}

/// On-disk 16-bit flags stored in every Git index entry (`entry::at_rest::Flags`).
pub struct AtRestFlags {
    pub raw: u16 = 0,

    pub const PATH_LEN: u16 = 0x0fff;
    pub const STAGE_MASK: u16 = 0x3000;
    pub const EXTENDED: u16 = 0x4000;
    pub const ASSUME_VALID: u16 = 0x8000;

    pub static fn fromBitsRetain(raw_bits: u16): AtRestFlags {
        return AtRestFlags{ raw: raw_bits };
    }

    pub fn bits(): u16 {
        return _.raw;
    }

    pub fn contains(mask: u16): bool {
        return (_.raw & mask) == mask;
    }

    pub fn toMemory(): Flags {
        return Flags.fromBitsRetain(@as(u32, _.raw));
    }
}

/// On-disk 16-bit extended flags written when `AtRestFlags.EXTENDED` is set (V3/V4).
pub struct AtRestFlagsExtended {
    pub raw: u16 = 0,

    pub const INTENT_TO_ADD: u16 = 1 << (29 - 16);
    pub const SKIP_WORKTREE: u16 = 1 << (30 - 16);
    pub const ALL_BITS: u16 = AtRestFlagsExtended.INTENT_TO_ADD | AtRestFlagsExtended.SKIP_WORKTREE;

    pub static fn fromBits(raw_bits: u16): AtRestFlagsExtended? {
        if ((raw_bits & ~AtRestFlagsExtended.ALL_BITS) != 0) return null;
        return AtRestFlagsExtended{ raw: raw_bits };
    }

    pub static fn fromBitsRetain(raw_bits: u16): AtRestFlagsExtended {
        return AtRestFlagsExtended{ raw: raw_bits };
    }

    pub static fn fromFlags(flags: Flags): AtRestFlagsExtended {
        const masked = flags.raw & (Flags.INTENT_TO_ADD.raw | Flags.SKIP_WORKTREE.raw);
        return AtRestFlagsExtended{ raw: @as(u16, @intCast(masked >> 16)) };
    }

    pub fn bits(): u16 {
        return _.raw;
    }

    pub fn toFlags(): Flags? {
        const wide: u32 = @as(u32, _.raw) << 16;
        return Flags.fromBits(wide);
    }
}

/// In-memory 32-bit flags for an index entry (mirrors `gix_index::entry::Flags`).
pub struct Flags {
    pub raw: u32 = 0,

    /// Mask for path length up to 4095 bytes (`0x0fff`).
    pub const PATH_LEN: Flags = Flags{ raw: 0x0fff };
    /// Mask for 2-bit stage number (`(1 << 12) | (1 << 13)`).
    pub const STAGE_MASK: Flags = Flags{ raw: (1 << 12) | (1 << 13) };
    /// If set, extended 16-bit flags follow on disk (V3/V4).
    pub const EXTENDED: Flags = Flags{ raw: 1 << 14 };
    /// Assume entry matches worktree without `lstat()`.
    pub const ASSUME_VALID: Flags = Flags{ raw: 1 << 15 };
    /// In-memory: entry needs update.
    pub const UPDATE: Flags = Flags{ raw: 1 << 16 };
    /// In-memory: entry marked for removal when writing.
    pub const REMOVE: Flags = Flags{ raw: 1 << 17 };
    /// In-memory: entry known to be up-to-date.
    pub const UPTODATE: Flags = Flags{ raw: 1 << 18 };
    /// In-memory: temporary `unpack_trees` marker.
    pub const ADDED: Flags = Flags{ raw: 1 << 19 };
    /// In-memory: up-to-date object hash exists.
    pub const HASHED: Flags = Flags{ raw: 1 << 20 };
    /// In-memory: valid per fsmonitor.
    pub const FSMONITOR_VALID: Flags = Flags{ raw: 1 << 21 };
    /// In-memory: remove in worktree.
    pub const WORKTREE_REMOVE: Flags = Flags{ raw: 1 << 22 };
    /// In-memory: entry exists in multiple stages due to conflict.
    pub const CONFLICTED: Flags = Flags{ raw: 1 << 23 };
    /// In-memory: entry already turned into a tree.
    pub const UNPACKED: Flags = Flags{ raw: 1 << 24 };
    /// In-memory: temporary `unpack_trees` marker.
    pub const NEW_SKIP_WORKTREE: Flags = Flags{ raw: 1 << 25 };
    /// In-memory: path matched by pathspec.
    pub const PATHSPEC_MATCHED: Flags = Flags{ raw: 1 << 26 };
    /// Split-index: entry is up-to-date in shared base index.
    pub const UPDATE_IN_BASE: Flags = Flags{ raw: 1 << 27 };
    /// Split-index: entry name is present in shared base index.
    pub const STRIP_NAME: Flags = Flags{ raw: 1 << 28 };
    /// Persisted extended flag: `git add --intent-to-add`.
    pub const INTENT_TO_ADD: Flags = Flags{ raw: 1 << 29 };
    /// Persisted extended flag: sparse-checkout `skip-worktree`.
    pub const SKIP_WORKTREE: Flags = Flags{ raw: 1 << 30 };
    /// Reserved for future extension.
    pub const EXTENDED_2: Flags = Flags{ raw: 1 << 31 };

    pub static fn empty(): Flags {
        return Flags{ raw: 0 };
    }

    pub static fn fromBits(raw_bits: u32): Flags? {
        return Flags{ raw: raw_bits };
    }

    pub static fn fromBitsRetain(raw_bits: u32): Flags {
        return Flags{ raw: raw_bits };
    }

    /// Create flags with the given merge `stage_val`.
    pub static fn fromStage(stage_val: Stage): Flags {
        return Flags{ raw: stage_val.toRaw() << 12 };
    }

    pub fn bits(): u32 {
        return _.raw;
    }

    pub fn isEmpty(): bool {
        return _.raw == 0;
    }

    pub fn eql(other: Flags): bool {
        return _.raw == other.raw;
    }

    pub fn contains(other: Flags): bool {
        return (_.raw & other.raw) == other.raw;
    }

    pub fn intersects(other: Flags): bool {
        return (_.raw & other.raw) != 0;
    }

    pub fn bitOr(other: Flags): Flags {
        return Flags{ raw: _.raw | other.raw };
    }

    pub fn bitAnd(other: Flags): Flags {
        return Flags{ raw: _.raw & other.raw };
    }

    pub fn bitNot(): Flags {
        return Flags{ raw: ~_.raw };
    }

    pub fn insert(*_, other: Flags) {
        _.raw |= other.raw;
    }

    pub fn remove(*_, other: Flags) {
        _.raw &= ~other.raw;
    }

    /// Return the raw stage (`0..=3`).
    pub fn stageRaw(): StageRaw {
        return (_.raw & Flags.STAGE_MASK.raw) >> 12;
    }

    /// Return the `Stage` encoded in these flags.
    pub fn stage(): Stage {
        return Stage.fromRaw(_.stageRaw()) ?? Stage.Unconflicted;
    }

    /// Convert to 16-bit on-disk storage flags (stripping `PATH_LEN` and in-memory high bits).
    pub fn toStorage(): AtRestFlags {
        const cleaned = _.raw & ~Flags.PATH_LEN.raw;
        return AtRestFlags.fromBitsRetain(@as(u16, @truncate(cleaned)));
    }
}

/// The timestamp component stored in a Git index `Stat` (32-bit seconds + 32-bit nanoseconds).
pub struct Time {
    /// Seconds elapsed since Unix epoch (truncated to 32 bits as Git does).
    pub secs: u32 = 0,
    /// Nanoseconds within the current second (`0..=999_999_999`).
    pub nsecs: u32 = 0,

    pub static fn zero(): Time {
        return Time{ secs: 0, nsecs: 0 };
    }

    pub static fn new(secs: u32, nsecs: u32): Time {
        return Time{ secs: secs, nsecs: nsecs };
    }

    pub static fn fromFileTime(ft: FileTime): Time {
        const s: u32 = if (ft.secs < 0) 0 else @as(u32, @truncate(@as(u64, @intCast(ft.secs))));
        return Time{ secs: s, nsecs: ft.nsecs };
    }

    pub fn toFileTime(): FileTime {
        return FileTime.fromUnixSecsNanos(@as(i64, _.secs), _.nsecs);
    }

    pub fn eql(other: Time): bool {
        return _.secs == other.secs && _.nsecs == other.nsecs;
    }

    pub fn cmp(other: Time): Ordering {
        if (_.secs < other.secs) return Ordering.Less;
        if (_.secs > other.secs) return Ordering.Greater;
        if (_.nsecs < other.nsecs) return Ordering.Less;
        if (_.nsecs > other.nsecs) return Ordering.Greater;
        return Ordering.Equal;
    }
}

/// Configuration for comparing `Stat` entries (mirrors `gix_index::entry::stat::Options`).
pub struct StatOptions {
    /// Whether to compare `ctime` (`core.trustctime`, default `true`).
    pub trust_ctime: bool = true,
    /// Whether to compare full stat fields (`core.checkStat`, default `true`).
    pub check_stat: bool = true,
    /// Whether to compare nanoseconds (default `false`).
    pub use_nsec: bool = false,
    /// Whether to compare device numbers (`st_dev`, default `false`).
    pub use_stdev: bool = false,

    pub static fn default(): StatOptions {
        return StatOptions{
            trust_ctime: true,
            check_stat: true,
            use_nsec: false,
            use_stdev: false,
        };
    }
}

/// Filesystem stat metadata stored in each Git index entry (mirrors `gix_index::entry::Stat`).
pub struct Stat {
    /// Modification time.
    pub mtime: Time = Time{},
    /// Creation / inode status-change time.
    pub ctime: Time = Time{},
    /// Device number (truncated to `u32`).
    pub dev: u32 = 0,
    /// Inode number (truncated to `u32`).
    pub ino: u32 = 0,
    /// Owner user ID.
    pub uid: u32 = 0,
    /// Owner group ID.
    pub gid: u32 = 0,
    /// File size in bytes (truncated to `u32` as in Git).
    pub size: u32 = 0,

    pub static fn default(): Stat {
        return Stat{
            mtime: Time.zero(),
            ctime: Time.zero(),
            dev: 0,
            ino: 0,
            uid: 0,
            gid: 0,
            size: 0,
        };
    }

    /// Create index `Stat` from `fs::Metadata`.
    pub static fn fromFs(meta: Metadata): Stat {
        const mt = meta.modified() ?? FileTime.zero();
        const ct = meta.created() ?? FileTime.zero();
        return Stat{
            mtime: Time.fromFileTime(mt),
            ctime: Time.fromFileTime(ct),
            dev: @as(u32, @truncate(meta.dev())),
            ino: @as(u32, @truncate(meta.ino())),
            uid: meta.uid(),
            gid: meta.gid(),
            size: @as(u32, @truncate(meta.len())),
        };
    }

    /// Detect whether this stat entry is racy relative to an index `timestamp`.
    pub fn isRacy(timestamp: FileTime, options: StatOptions): bool {
        const ts_secs = timestamp.unixSeconds();
        const mt_secs: i64 = @as(i64, _.mtime.secs);
        if (ts_secs < mt_secs) return true;
        if (ts_secs == mt_secs) {
            if (options.use_nsec && options.check_stat) {
                return timestamp.nanoseconds() <= _.mtime.nsecs;
            }
            return true;
        }
        return false;
    }

    /// Compare two `Stat` values according to `StatOptions`.
    pub fn matches(other: Stat, options: StatOptions): bool {
        if (_.mtime.secs != other.mtime.secs) return false;
        if (options.check_stat && options.use_nsec && _.mtime.nsecs != other.mtime.nsecs) return false;
        if (_.size != other.size) return false;
        if (options.trust_ctime) {
            if (_.ctime.secs != other.ctime.secs) return false;
            if (options.check_stat && options.use_nsec && _.ctime.nsecs != other.ctime.nsecs) return false;
        }
        if (options.check_stat) {
            if (options.use_stdev && _.dev != other.dev) return false;
            return _.ino == other.ino && _.gid == other.gid && _.uid == other.uid;
        }
        return true;
    }

    /// Exact structural equality.
    pub fn eql(other: Stat): bool {
        return _.mtime.eql(other.mtime)
            && _.ctime.eql(other.ctime)
            && _.dev == other.dev
            && _.ino == other.ino
            && _.uid == other.uid
            && _.gid == other.gid
            && _.size == other.size;
    }
}

/// An entry in the Git index, identifying a tracked item in the repository.
/// Mirrors `gix_index::Entry`.
pub struct Entry {
    /// Filesystem stat cache for this entry.
    pub stat: Stat = Stat{},
    /// Object ID (SHA-1 or SHA-256) of the entry's blob/commit/tree.
    pub id: ObjectId = ObjectId{},
    /// In-memory and persisted flags (stage, assume-valid, extended, skip-worktree, etc.).
    pub flags: Flags = Flags{},
    /// File mode (`FILE`, `FILE_EXECUTABLE`, `SYMLINK`, `COMMIT`, `DIR`).
    pub mode: EntryMode = EntryMode.FILE,
    /// Byte range into `State.path_backing` holding the repository-relative path.
    pub path: ByteRange = ByteRange{},

    /// Return this entry's path slice from the given `backing` storage.
    pub fn pathIn(backing: []const u8): []const u8 {
        return _.path.slice(backing);
    }

    /// Return this entry's merge stage (`Stage`).
    pub fn stage(): Stage {
        return _.flags.stage();
    }

    /// Return this entry's merge stage as a raw number (`0..=3`).
    pub fn stageRaw(): StageRaw {
        return _.flags.stageRaw();
    }

    /// Compare two repository-relative paths using Git's index ordering (lexicographical bytes, then length).
    pub static fn cmpFilepaths(a: []const u8, b: []const u8): Ordering {
        return compareBytes(a, b);
    }

    /// Compare this entry with `other` using `backing` for path lookup (by path, then stage).
    pub fn cmpIn(other: Entry, backing: []const u8): Ordering {
        const lhs = _.pathIn(backing);
        const rhs = other.pathIn(backing);
        const path_ord = Entry.cmpFilepaths(lhs, rhs);
        if (path_ord != Ordering.Equal) return path_ord;
        return _.stage().cmp(other.stage());
    }

    /// Serialize this entry (V2/V3 format, without trailing 8-byte alignment padding) to `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8), backing: []const u8): !void {
        const st = _.stat;
        try appendBeU32(alloc, out, st.ctime.secs);
        try appendBeU32(alloc, out, st.ctime.nsecs);
        try appendBeU32(alloc, out, st.mtime.secs);
        try appendBeU32(alloc, out, st.mtime.nsecs);
        try appendBeU32(alloc, out, st.dev);
        try appendBeU32(alloc, out, st.ino);
        try appendBeU32(alloc, out, _.mode.bits());
        try appendBeU32(alloc, out, st.uid);
        try appendBeU32(alloc, out, st.gid);
        try appendBeU32(alloc, out, st.size);
        try out.appendSlice(alloc, _.id.asBytes());

        const path_bytes = _.pathIn(backing);
        const max_path_len: usize = @as(usize, Flags.PATH_LEN.bits());
        const path_len: u16 = if (path_bytes.len >= max_path_len)
            @as(u16, @intCast(max_path_len))
        else
            @as(u16, @intCast(path_bytes.len));
        const stored_flags: u16 = _.flags.toStorage().bits() | path_len;
        try appendBeU16(alloc, out, stored_flags);
        if (_.flags.contains(Flags.EXTENDED)) {
            const ext_flags = AtRestFlagsExtended.fromFlags(_.flags).bits();
            try appendBeU16(alloc, out, ext_flags);
        }
        try out.appendSlice(alloc, path_bytes);
        try out.append(alloc, 0);
    }

    /// Serialize this entry in V4 format (prefix-compressed delta path against `prev_path`, no padding).
    pub fn writeToV4(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        backing: []const u8,
        prev_path: []const u8,
    ): !void {
        const st = _.stat;
        try appendBeU32(alloc, out, st.ctime.secs);
        try appendBeU32(alloc, out, st.ctime.nsecs);
        try appendBeU32(alloc, out, st.mtime.secs);
        try appendBeU32(alloc, out, st.mtime.nsecs);
        try appendBeU32(alloc, out, st.dev);
        try appendBeU32(alloc, out, st.ino);
        try appendBeU32(alloc, out, _.mode.bits());
        try appendBeU32(alloc, out, st.uid);
        try appendBeU32(alloc, out, st.gid);
        try appendBeU32(alloc, out, st.size);
        try out.appendSlice(alloc, _.id.asBytes());

        const path_bytes = _.pathIn(backing);
        const max_path_len: usize = @as(usize, Flags.PATH_LEN.bits());
        const path_len: u16 = if (path_bytes.len >= max_path_len)
            @as(u16, @intCast(max_path_len))
        else
            @as(u16, @intCast(path_bytes.len));
        const stored_flags: u16 = _.flags.toStorage().bits() | path_len;
        try appendBeU16(alloc, out, stored_flags);
        if (_.flags.contains(Flags.EXTENDED)) {
            const ext_flags = AtRestFlagsExtended.fromFlags(_.flags).bits();
            try appendBeU16(alloc, out, ext_flags);
        }

        // Compute longest common prefix with `prev_path`.
        let common: usize = 0;
        const limit = if (prev_path.len < path_bytes.len) prev_path.len else path_bytes.len;
        while (common < limit && prev_path[common] == path_bytes[common]) {
            common += 1;
        }
        const strip_len: u64 = @as(u64, @intCast(prev_path.len - common));
        try encodeVarInt(alloc, out, strip_len);
        try out.appendSlice(alloc, path_bytes[common..]);
        try out.append(alloc, 0);
    }

    /// Append a human-readable debug line for this entry to `out`.
    pub fn formatDebug(alloc: std.mem.Allocator, out: *std.ArrayList(u8), backing: []const u8): !void {
        try out.appendSlice(alloc, _.stage().debugLabel());
        try out.append(alloc, ' ');
        let hex_buf: [64]u8 = @splat(0);
        const hex = _.id.hexToBuf(&hex_buf);
        try out.appendSlice(alloc, hex);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, _.pathIn(backing));
    }
}
