// Operating system Info record and formatting
// 1:1 port of crates.io/os_info@3.15.0 src/info.rs

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Type } from "./os_type.cp";
import { Version } from "./version.cp";
import { Bitness } from "./bitness.cp";

/// Holds information about the operating system (type, version, edition, codename, bitness, architecture).
pub struct Info {
    os_type: Type,
    version: Version,
    edition: ([]const u8)?,
    codename: ([]const u8)?,
    bitness: Bitness,
    architecture: ([]const u8)?,

    /// Constructs a new `Info` instance with unknown type, version, and bitness.
    pub static fn unknown(): Info {
        return Info {
            os_type: .Unknown,
            version: Version.unknown(),
            edition: null,
            codename: null,
            bitness: .Unknown,
            architecture: null,
        };
    }

    /// Constructs a new `Info` instance with the specified operating system type.
    pub static fn withType(t: Type): Info {
        return Info {
            os_type: t,
            version: Version.unknown(),
            edition: null,
            codename: null,
            bitness: .Unknown,
            architecture: null,
        };
    }

    /// Returns the operating system type.
    pub fn osType(): Type {
        return _.os_type;
    }

    /// Returns the operating system version.
    pub fn getVersion(): Version {
        return _.version;
    }

    /// Returns the optional operating system edition.
    pub fn getEdition(): ([]const u8)? {
        return _.edition;
    }

    /// Returns the optional operating system codename.
    pub fn getCodename(): ([]const u8)? {
        return _.codename;
    }

    /// Returns the operating system bitness.
    pub fn getBitness(): Bitness {
        return _.bitness;
    }

    /// Returns the optional processor architecture.
    pub fn getArchitecture(): ([]const u8)? {
        return _.architecture;
    }

    /// Compares two `Info` structs for exact equality.
    pub fn eql(other: Info): bool {
        if (_.os_type != other.os_type) return false;
        if (!_.version.eql(other.version)) return false;
        if (_.bitness != other.bitness) return false;
        if (!optStrEql(_.edition, other.edition)) return false;
        if (!optStrEql(_.codename, other.codename)) return false;
        if (!optStrEql(_.architecture, other.architecture)) return false;
        return true;
    }

    /// Lexicographic ordering matching `#[derive(PartialOrd, Ord)]` on `os_info::Info`.
    pub fn compare(other: Info): i8 {
        const ta: u16 = @intFromEnum(_.os_type);
        const tb: u16 = @intFromEnum(other.os_type);
        if (ta < tb) return -1;
        if (ta > tb) return 1;
        const vc = _.version.compare(other.version);
        if (vc != 0) return vc;
        const ec = optStrCmp(_.edition, other.edition);
        if (ec != 0) return ec;
        const cc = optStrCmp(_.codename, other.codename);
        if (cc != 0) return cc;
        const ba: u8 = @intFromEnum(_.bitness);
        const bb: u8 = @intFromEnum(other.bitness);
        if (ba < bb) return -1;
        if (ba > bb) return 1;
        return optStrCmp(_.architecture, other.architecture);
    }

    /// Returns a copy with updated `version`.
    pub fn withVersion(ver: Version): Info {
        let copy = _.*;
        copy.version = ver;
        return copy;
    }

    /// Returns a copy with updated `edition`.
    pub fn withEdition(ed: ([]const u8)?): Info {
        let copy = _.*;
        copy.edition = ed;
        return copy;
    }

    /// Returns a copy with updated `codename`.
    pub fn withCodename(cn: ([]const u8)?): Info {
        let copy = _.*;
        copy.codename = cn;
        return copy;
    }

    /// Returns a copy with updated `bitness`.
    pub fn withBitness(bits: Bitness): Info {
        let copy = _.*;
        copy.bitness = bits;
        return copy;
    }

    /// Returns a copy with updated `architecture`.
    pub fn withArchitecture(arch: ([]const u8)?): Info {
        let copy = _.*;
        copy.architecture = arch;
        return copy;
    }

    /// Formats `Info` matching `impl Display for os_info::Info`:
    /// `<os_type>[ <version>][ (<edition>)][ (<codename>)] [<bitness>]`
    pub fn formatTo(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);

        try out.appendSlice(_.os_type.displayName());
        if (!_.version.isUnknown()) {
            try out.appendByte(' ');
            const ver_s = try _.version.formatTo(alloc);
            defer { unsafe { alloc.free(ver_s); } }
            try out.appendSlice(ver_s);
        }
        if (ed := _.edition) {
            try out.appendSlice(" (");
            try out.appendSlice(ed);
            try out.appendByte(')');
        }
        if (cn := _.codename) {
            try out.appendSlice(" (");
            try out.appendSlice(cn);
            try out.appendByte(')');
        }
        try out.appendSlice(" [");
        try out.appendSlice(_.bitness.displayName());
        try out.appendByte(']');

        return try out.toOwnedSlice();
    }

    /// Releases owned heap strings inside this `Info` instance.
    pub fn deinit(alloc: std.mem.Allocator) {
        _.version.deinit(alloc);
        if (ed := _.edition) {
            if (ed.len > 0) unsafe { alloc.free(ed); }
        }
        if (cn := _.codename) {
            if (cn.len > 0) unsafe { alloc.free(cn); }
        }
        if (ar := _.architecture) {
            if (ar.len > 0) unsafe { alloc.free(ar); }
        }
    }

    /// Deep-clones this `Info` instance using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !Info {
        return Info {
            os_type: _.os_type,
            version: try _.version.clone(alloc),
            edition: if (ed := _.edition) try unsafe { alloc.dupe(u8, ed) } else null,
            codename: if (cn := _.codename) try unsafe { alloc.dupe(u8, cn) } else null,
            bitness: _.bitness,
            architecture: if (ar := _.architecture) try unsafe { alloc.dupe(u8, ar) } else null,
        };
    }
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (sa := a) {
        if (sb := b) return std.mem.eql(u8, sa, sb);
        return false;
    }
    return b == null;
}

fn optStrCmp(a: ([]const u8)?, b: ([]const u8)?): i8 {
    if (sa := a) {
        if (sb := b) {
            return switch (std.mem.order(u8, sa, sb)) {
                .lt => -1,
                .eq => 0,
                .gt => 1,
            };
        }
        return 1;
    }
    return if (b != null) -1 else 0;
}
