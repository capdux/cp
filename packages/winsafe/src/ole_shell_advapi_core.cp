// winsafe::ole, winsafe::oleaut, winsafe::advapi, winsafe::shell — HRESULT, GUID, PROPERTYKEY, VARIANT, HKEY
// Ported from crates.io/winsafe@0.0.29/src/{ole,oleaut,advapi,shell}/
const std = @import("std");
import { WinSafeError } from "./kernel_core.cp";

pub struct WinHResult {
    pub code: i32,

    pub static fn ok(): WinHResult { return WinHResult { code: 0 }; }
    pub static fn fromRaw(code: i32): WinHResult { return WinHResult { code: code }; }
    pub fn isOk(): bool { return _.code >= 0; }
    pub fn isErr(): bool { return _.code < 0; }
    pub fn facility(): u16 {
        const raw: u32 = @bitCast(_.code);
        return @truncate((raw >> 16) & 0x1FFF);
    }
    pub fn statusCode(): u16 {
        const raw: u32 = @bitCast(_.code);
        return @truncate(raw & 0xFFFF);
    }
}

pub struct WinGuid {
    pub data1: u32,
    pub data2: u16,
    pub data3: u16,
    pub data4: [8]u8,

    pub static fn init(d1: u32, d2: u16, d3: u16, d4: [8]u8): WinGuid {
        return WinGuid { data1: d1, data2: d2, data3: d3, data4: d4 };
    }

    pub fn eql(other: WinGuid): bool {
        if (_.data1 != other.data1 or _.data2 != other.data2 or _.data3 != other.data3) return false;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.data4[i] != other.data4[i]) return false;
        }
        return true;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            allocator,
            "{x:0>8}-{x:0>4}-{x:0>4}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}",
            .{
                _.data1, _.data2, _.data3,
                _.data4[0], _.data4[1], _.data4[2], _.data4[3],
                _.data4[4], _.data4[5], _.data4[6], _.data4[7],
            },
        );
    }
}

pub struct PROPERTYKEY {
    pub fmtid: WinGuid,
    pub pid: u32,
}

pub enum VariantKind: u16 {
    Empty = 0,
    I4 = 3,
    R8 = 5,
    Bstr = 8,
    Bool = 11,
    I8 = 20,
}

/// Safe Win32 COM `VARIANT` wrapper (`winsafe::VARIANT`).
pub struct VARIANT {
    pub kind: VariantKind,
    pub i4_val: i32,
    pub i8_val: i64,
    pub r8_val: f64,
    pub bool_val: bool,
    pub str_val: ([]u8)?,

    pub static fn empty(): VARIANT {
        return VARIANT { kind: VariantKind.Empty, i4_val: 0, i8_val: 0, r8_val: 0.0, bool_val: false, str_val: null };
    }

    pub static fn fromI4(v: i32): VARIANT {
        return VARIANT { kind: VariantKind.I4, i4_val: v, i8_val: 0, r8_val: 0.0, bool_val: false, str_val: null };
    }

    pub static fn fromBool(v: bool): VARIANT {
        return VARIANT { kind: VariantKind.Bool, i4_val: 0, i8_val: 0, r8_val: 0.0, bool_val: v, str_val: null };
    }

    pub static fn fromStr(allocator: std.mem.Allocator, s: []const u8): !VARIANT {
        return VARIANT {
            kind: VariantKind.Bstr,
            i4_val: 0,
            i8_val: 0,
            r8_val: 0.0,
            bool_val: false,
            str_val: try unsafe { allocator.dupe(u8, s) },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.str_val) {
            unsafe { allocator.free(s); }
            _.str_val = null;
        }
    }

    pub fn asStr(): ([]const u8)? {
        if (_.kind != VariantKind.Bstr) return null;
        return _.str_val;
    }
}

pub enum RegValKind: u32 {
    None = 0,
    Sz = 1,
    ExpandSz = 2,
    Binary = 3,
    Dword = 4,
    Qword = 11,
}

pub struct RegEntry {
    pub name: []u8,
    pub kind: RegValKind,
    pub dword_val: u32,
    pub qword_val: u64,
    pub str_val: ([]u8)?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (s := _.str_val) unsafe { allocator.free(s); }
    }
}

/// Safe Win32 Registry Key (`winsafe::HKEY`) with in-memory value store.
pub struct HKEY {
    pub path: []u8,
    pub entries: std.ArrayList(RegEntry),

    pub static fn open(allocator: std.mem.Allocator, path: []const u8): !HKEY {
        return HKEY {
            path: try unsafe { allocator.dupe(u8, path) },
            entries: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        for (*e of _.entries.items) e.deinit(allocator);
        _.entries.deinit(allocator);
    }

    pub fn setDword(*_, allocator: std.mem.Allocator, name: []const u8, val: u32): !void {
        for (*e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name)) {
                e.kind = RegValKind.Dword;
                e.dword_val = val;
                return;
            }
        }
        try _.entries.append(allocator, RegEntry {
            name: try unsafe { allocator.dupe(u8, name) },
            kind: RegValKind.Dword,
            dword_val: val,
            qword_val: 0,
            str_val: null,
        });
    }

    pub fn setSz(*_, allocator: std.mem.Allocator, name: []const u8, val: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, val) };
        errdefer { unsafe { allocator.free(dup); } }
        for (*e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name)) {
                if (old := e.str_val) unsafe { allocator.free(old); }
                e.kind = RegValKind.Sz;
                e.str_val = dup;
                return;
            }
        }
        try _.entries.append(allocator, RegEntry {
            name: try unsafe { allocator.dupe(u8, name) },
            kind: RegValKind.Sz,
            dword_val: 0,
            qword_val: 0,
            str_val: dup,
        });
    }

    pub fn getDword(name: []const u8): u32? {
        for (e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name) and e.kind == RegValKind.Dword) {
                return e.dword_val;
            }
        }
        return null;
    }

    pub fn getSz(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name) and e.kind == RegValKind.Sz) {
                return e.str_val;
            }
        }
        return null;
    }

    pub fn valueCount(): usize {
        return _.entries.items.len;
    }
}
