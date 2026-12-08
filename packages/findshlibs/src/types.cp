// Core address newtypes, SharedLibraryId, and IterationControl for findshlibs.
const std = @import("std");
const builtin = @import("builtin");

/// Whether the current target OS has a native shared-library enumeration backend.
pub const TARGET_SUPPORTED: bool = switch (builtin.os.tag) {
    .linux, .macos, .ios, .windows => true,
    else => false,
};

/// Stated virtual memory address (SVMA): address as stated in the object's symbol/segment table
/// before loader relocation bias is applied.
pub const Svma = struct {
    value: usize,

    pub static fn default(): Svma { return Svma { value: 0 }; }
    pub static fn from(x: usize): Svma { return Svma { value: x }; }
    pub fn toUsize(): usize { return _.value; }
    pub fn eql(other: Svma): bool { return _.value == other.value; }
    pub fn lessThan(other: Svma): bool { return _.value < other.value; }
    pub fn addBias(bias: Bias): Avma { return Avma { value: _.value +% bias.value }; }

    pub fn hash(): u64 {
        let h = std.hash.Wyhash.init(0);
        h.update(std.mem.asBytes(&_.value));
        return h.final();
    }

    pub fn formatHex(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(buf, "0x{x}", .{_.value});
    }
};

/// Actual virtual memory address (AVMA): address in a running process after the loader maps
/// the object and applies relocation bias.
pub const Avma = struct {
    value: usize,

    pub static fn default(): Avma { return Avma { value: 0 }; }
    pub static fn from(x: usize): Avma { return Avma { value: x }; }
    pub fn toUsize(): usize { return _.value; }
    pub fn eql(other: Avma): bool { return _.value == other.value; }
    pub fn lessThan(other: Avma): bool { return _.value < other.value; }
    pub fn subBias(bias: Bias): Svma { return Svma { value: _.value -% bias.value }; }

    pub fn hash(): u64 {
        let h = std.hash.Wyhash.init(0);
        h.update(std.mem.asBytes(&_.value));
        return h.final();
    }

    pub fn formatHex(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(buf, "0x{x}", .{_.value});
    }
};

/// Virtual memory bias (`AVMA - SVMA`), always an integral number of pages.
pub const Bias = struct {
    value: usize,

    pub static fn default(): Bias { return Bias { value: 0 }; }
    pub static fn from(x: usize): Bias { return Bias { value: x }; }
    pub fn toUsize(): usize { return _.value; }
    pub fn eql(other: Bias): bool { return _.value == other.value; }
    pub fn lessThan(other: Bias): bool { return _.value < other.value; }

    pub fn hash(): u64 {
        let h = std.hash.Wyhash.init(0);
        h.update(std.mem.asBytes(&_.value));
        return h.final();
    }

    pub fn formatHex(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(buf, "0x{x}", .{_.value});
    }
};

/// Control whether iteration over shared libraries should continue or stop.
pub const IterationControl = enum {
    /// Stop iteration immediately.
    Break,
    /// Continue iterating over remaining shared libraries.
    Continue,
};

/// PE image timestamp and SizeOfImage pair.
pub const PeSignatureData = struct {
    timestamp: u32,
    size_of_image: u32,
};

/// Windows PDB 7.0 GUID and age pair.
pub const PdbSignatureData = struct {
    guid: [16]u8,
    age: u32,
};

/// Unique code/debug identifier for a shared library across platforms.
pub const SharedLibraryId = union(enum) {
    /// A 16-byte Mach-O UUID (macOS / iOS).
    Uuid: [16]u8,
    /// A GNU `.note.gnu.build-id` byte slice (Linux / ELF).
    GnuBuildId: []const u8,
    /// PE timestamp and SizeOfImage (Windows executable/DLL).
    PeSignature: PeSignatureData,
    /// PDB GUID and age (Windows debug file).
    PdbSignature: PdbSignatureData,

    pub static fn uuid(bytes: [16]u8): SharedLibraryId {
        return SharedLibraryId { .Uuid = bytes };
    }

    pub static fn gnuBuildId(bytes: []const u8): SharedLibraryId {
        return SharedLibraryId { .GnuBuildId = bytes };
    }

    pub static fn peSignature(timestamp: u32, size_of_image: u32): SharedLibraryId {
        return SharedLibraryId {
            .PeSignature = PeSignatureData { timestamp: timestamp, size_of_image: size_of_image },
        };
    }

    pub static fn pdbSignature(guid: [16]u8, age: u32): SharedLibraryId {
        return SharedLibraryId {
            .PdbSignature = PdbSignatureData { guid: guid, age: age },
        };
    }

    /// Returns the raw byte slice of the ID (empty for `PeSignature`).
    pub fn asBytes(): []const u8 {
        return switch (_) {
            .Uuid => &_.Uuid,
            .GnuBuildId => _.GnuBuildId,
            .PeSignature => "",
            .PdbSignature => &_.PdbSignature.guid,
        };
    }

    /// Returns the variant name matching Rust `Debug` formatting.
    pub fn kindName(): []const u8 {
        return switch (_) {
            .Uuid => "Uuid",
            .GnuBuildId => "GnuBuildId",
            .PeSignature => "PeSignature",
            .PdbSignature => "PdbSignature",
        };
    }

    /// Compares two `SharedLibraryId` values for equality.
    pub fn eql(other: SharedLibraryId): bool {
        return switch (_) {
            .Uuid => switch (other) {
                .Uuid => std.mem.eql(u8, &_.Uuid, &other.Uuid),
                else => false,
            },
            .GnuBuildId => switch (other) {
                .GnuBuildId => std.mem.eql(u8, _.GnuBuildId, other.GnuBuildId),
                else => false,
            },
            .PeSignature => switch (other) {
                .PeSignature => _.PeSignature.timestamp == other.PeSignature.timestamp and
                    _.PeSignature.size_of_image == other.PeSignature.size_of_image,
                else => false,
            },
            .PdbSignature => switch (other) {
                .PdbSignature => std.mem.eql(u8, &_.PdbSignature.guid, &other.PdbSignature.guid) and
                    _.PdbSignature.age == other.PdbSignature.age,
                else => false,
            },
        };
    }

    /// Formats the ID identically to upstream Rust `fmt::Display for SharedLibraryId`.
    pub fn format(buf: []u8): ![]const u8 {
        let pos: usize = 0;
        switch (_) {
            .Uuid => {
                let idx: usize = 0;
                while (idx < 16) {
                    if (idx == 4 or idx == 6 or idx == 8 or idx == 10) {
                        if (pos >= buf.len) return error.NoSpaceLeft;
                        buf[pos] = '-';
                        pos += 1;
                    }
                    const written = std.fmt.bufPrint(buf[pos..], "{x:0>2}", .{_.Uuid[idx]})?;
                    pos += written.len;
                    idx += 1;
                }
            },
            .GnuBuildId => {
                for (b in _.GnuBuildId) {
                    const written = std.fmt.bufPrint(buf[pos..], "{x:0>2}", .{b})?;
                    pos += written.len;
                }
            },
            .PeSignature => {
                const written = std.fmt.bufPrint(
                    buf[pos..],
                    "{X:0>8}{x}",
                    .{ _.PeSignature.timestamp, _.PeSignature.size_of_image },
                )?;
                pos += written.len;
            },
            .PdbSignature => {
                let idx: usize = 0;
                while (idx < 16) {
                    if (idx == 4 or idx == 6 or idx == 8 or idx == 10) {
                        if (pos >= buf.len) return error.NoSpaceLeft;
                        buf[pos] = '-';
                        pos += 1;
                    }
                    const written = std.fmt.bufPrint(buf[pos..], "{X:0>2}", .{_.PdbSignature.guid[idx]})?;
                    pos += written.len;
                    idx += 1;
                }
                const age_written = std.fmt.bufPrint(buf[pos..], "{x}", .{_.PdbSignature.age})?;
                pos += age_written.len;
            },
        }
        return buf[0..pos];
    }

    /// Formats the ID matching upstream Rust `fmt::Debug for SharedLibraryId`.
    pub fn formatDebug(buf: []u8): ![]const u8 {
        let inner_buf: [256]u8 = undefined;
        const inner = _.format(&inner_buf)?;
        return std.fmt.bufPrint(buf, "{s}(\"{s}\")", .{ _.kindName(), inner });
    }
};
