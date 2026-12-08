// goblin/src/mach/mod.cp — High-level Mach-O 32/64-bit & Fat binary parser

import { GoblinError } from "../error.cp";
import { Ctx, BE, preadU32 } from "../container.cp";
import { ParseOptions } from "../options.cp";
import { MachHeader, MH_MAGIC, MH_CIGAM, MH_MAGIC_64, MH_CIGAM_64 } from "./header.cp";
import { LoadCommand, CommandVariant, DyldInfoCommand } from "./load_command.cp";
import { MachSegment } from "./segment.cp";
import { MachSymbols } from "./symbols.cp";
import { MultiArch, FAT_MAGIC, FAT_MAGIC_64 } from "./fat.cp";
import { MachExport, parseExports } from "./exports.cp";
import { MachImport, parseBindOpcodes } from "./imports.cp";

/// A parsed single-architecture Mach-O binary.
pub struct MachO {
    pub header: MachHeader;
    pub load_commands: std.ArrayListUnmanaged(LoadCommand);
    pub segments: std.ArrayListUnmanaged(MachSegment);
    pub symbols: MachSymbols?;
    pub libs: std.ArrayListUnmanaged([]const u8);
    pub rpaths: std.ArrayListUnmanaged([]const u8);
    pub name: ([]const u8)?;
    pub is_64: bool;
    pub little_endian: bool;
    pub entry: u64;
    pub dyld_info: DyldInfoCommand?;
    pub exports_trie_off: u32;
    pub exports_trie_size: u32;
    pub uuid: ([16]u8)?;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !MachO {
        return MachO.parseWithOpts(allocator, bytes, offset, ParseOptions.defaultOptions());
    }

    pub static fn parseWithOpts(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        opts: ParseOptions,
    ): !MachO {
        const context = try MachHeader.parseCtx(bytes, offset);
        const header = try MachHeader.parse(bytes, offset);
        const permissive = opts.isPermissive();

        let load_commands = std.ArrayListUnmanaged(LoadCommand).empty;
        errdefer load_commands.deinit(allocator);
        let segments = std.ArrayListUnmanaged(MachSegment).empty;
        errdefer segments.deinit(allocator);
        let libs = std.ArrayListUnmanaged([]const u8).empty;
        errdefer libs.deinit(allocator);
        let rpaths = std.ArrayListUnmanaged([]const u8).empty;
        errdefer rpaths.deinit(allocator);

        // Index 0 is always "self" for dylib ordinal lookup
        libs.append(allocator, "self") catch return GoblinError.OutOfMemory;

        let symbols: MachSymbols? = null;
        errdefer {
            if (symbols != null) {
                symbols.?.deinit();
            }
        }
        let dylib_name: ([]const u8)? = null;
        let entry: u64 = 0;
        let dyld_info: DyldInfoCommand? = null;
        let exports_trie_off: u32 = 0;
        let exports_trie_size: u32 = 0;
        let uuid: ([16]u8)? = null;

        let cur: usize = offset + MachHeader.size(context);
        let i: u32 = 0;
        while (i < header.ncmds) {
            const lc = LoadCommand.parse(bytes, *cur, context.le) catch |e| {
                if (permissive) break;
                return e;
            };
            load_commands.append(allocator, lc) catch return GoblinError.OutOfMemory;

            switch (lc.command) {
                CommandVariant.Segment32 => |seg32| {
                    segments.append(allocator, MachSegment.from32(seg32, lc.offset, context)) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.Segment64 => |seg64| {
                    segments.append(allocator, MachSegment.from64(seg64, lc.offset, context)) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.Symtab => |symtab| {
                    if (symtab.nsyms > 0) {
                        symbols = MachSymbols.parse(
                            allocator,
                            bytes,
                            offset + @as(usize, symtab.symoff),
                            @as(usize, symtab.nsyms),
                            offset + @as(usize, symtab.stroff),
                            @as(usize, symtab.strsize),
                            context,
                        ) catch null;
                    }
                },
                CommandVariant.LoadDylib => |d| {
                    const s = lc.readString(bytes, d.dylib.name) catch "";
                    libs.append(allocator, s) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.LoadWeakDylib => |d| {
                    const s = lc.readString(bytes, d.dylib.name) catch "";
                    libs.append(allocator, s) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.ReexportDylib => |d| {
                    const s = lc.readString(bytes, d.dylib.name) catch "";
                    libs.append(allocator, s) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.LoadUpwardDylib => |d| {
                    const s = lc.readString(bytes, d.dylib.name) catch "";
                    libs.append(allocator, s) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.LazyLoadDylib => |d| {
                    const s = lc.readString(bytes, d.dylib.name) catch "";
                    libs.append(allocator, s) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.IdDylib => |d| {
                    dylib_name = lc.readString(bytes, d.dylib.name) catch null;
                },
                CommandVariant.Rpath => |rp| {
                    const s = lc.readString(bytes, rp.path) catch "";
                    rpaths.append(allocator, s) catch return GoblinError.OutOfMemory;
                },
                CommandVariant.Main => |ep| {
                    entry = ep.entryoff;
                },
                CommandVariant.DyldInfo => |di| {
                    dyld_info = di;
                    exports_trie_off = di.export_off;
                    exports_trie_size = di.export_size;
                },
                CommandVariant.DyldInfoOnly => |di| {
                    dyld_info = di;
                    exports_trie_off = di.export_off;
                    exports_trie_size = di.export_size;
                },
                CommandVariant.DyldExportsTrie => |ld| {
                    exports_trie_off = ld.dataoff;
                    exports_trie_size = ld.datasize;
                },
                CommandVariant.Uuid => |u| {
                    uuid = u.uuid;
                },
                else => {},
            }
            i += 1;
        }

        return MachO{
            header: header,
            load_commands: load_commands,
            segments: segments,
            symbols: symbols,
            libs: libs,
            rpaths: rpaths,
            name: dylib_name,
            is_64: context.isBig(),
            little_endian: context.isLittleEndian(),
            entry: entry,
            dyld_info: dyld_info,
            exports_trie_off: exports_trie_off,
            exports_trie_size: exports_trie_size,
            uuid: uuid,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.load_commands.deinit(_.allocator);
        _.segments.deinit(_.allocator);
        if (_.symbols != null) {
            _.symbols.?.deinit();
        }
        _.libs.deinit(_.allocator);
        _.rpaths.deinit(_.allocator);
    }

    pub fn exports(allocator: std.mem.Allocator, bytes: []const u8): !std.ArrayListUnmanaged(MachExport) {
        return parseExports(allocator, bytes, @as(usize, _.exports_trie_off), @as(usize, _.exports_trie_size));
    }

    pub fn imports(allocator: std.mem.Allocator, bytes: []const u8): !std.ArrayListUnmanaged(MachImport) {
        if (di := _.dyld_info) {
            let all = try parseBindOpcodes(
                allocator,
                bytes,
                @as(usize, di.bind_off),
                @as(usize, di.bind_size),
                _.segments.items,
                _.libs.items,
                false,
                _.is_64,
            );
            errdefer all.deinit(allocator);
            if (di.lazy_bind_size > 0) {
                let lazy = try parseBindOpcodes(
                    allocator,
                    bytes,
                    @as(usize, di.lazy_bind_off),
                    @as(usize, di.lazy_bind_size),
                    _.segments.items,
                    _.libs.items,
                    true,
                    _.is_64,
                );
                defer lazy.deinit(allocator);
                all.appendSlice(allocator, lazy.items) catch return GoblinError.OutOfMemory;
            }
            return all;
        }
        return std.ArrayListUnmanaged(MachImport).empty;
    }
}

/// Either a Fat multi-architecture container or a single Mach-O binary.
pub union(enum) Mach {
    Fat: MultiArch,
    Binary: MachO,

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !Mach {
        const magic = try preadU32(bytes, 0, BE);
        switch (magic) {
            FAT_MAGIC, FAT_MAGIC_64 => {
                const fat = try MultiArch.parse(allocator, bytes);
                return Mach{ Fat: fat };
            },
            MH_MAGIC, MH_CIGAM, MH_MAGIC_64, MH_CIGAM_64 => {
                const bin = try MachO.parse(allocator, bytes, 0);
                return Mach{ Binary: bin };
            },
            else => return GoblinError.BadMagic,
        }
    }

    pub fn deinit(*_) {
        switch (_.*) {
            Mach.Fat => |*f| f.deinit(),
            Mach.Binary => |*b| b.deinit(),
        }
    }
}
