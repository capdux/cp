// Type definitions for CP

import { Crc, CrcReader, SliceReader, ReaderError, crc32Update } from "./crc_reader.cp";
export error GzError { InvalidHeader, CorruptChecksum, UnexpectedEof, InteriorNulByte }

export enum FileSystemType {
    Fat,
    Amiga,
    Vms,
    Unix,
    Vcms,
    AtariTos,
    Hpfs,
    Macintosh,
    Zsystem,
    Cpm,
    Tops20OrNTFS,
    NTFS,
    SmsQdos,
    Riscos,
    Vfat,
    Mvs,
    Beos,
    TandemNsk,
    Theos,
    Apple,
    Unknown
}

export enum ExtraFlags {
    Default,
    MaximumCompression,
    FastestCompression
}

export fn defaultHostOs(): FileSystemType;
export class GzBuilder {
    extra_bytes: (&[]u8)?,
    filename_bytes: (&[]u8)?,
    comment_bytes: (&[]u8)?,
    mtime_val: u32,
    os_val: FileSystemType?,
    xfl_val: ExtraFlags,
    fn new(): GzBuilder;
    fn mtime(_: auto, mtime_sec: u32): &mut GzBuilder;
    fn extra(_: auto, data: &[]u8): &mut GzBuilder;
    fn filename(_: auto, name: &[]u8): !&mut GzBuilder;
    fn comment(_: auto, text: &[]u8): !&mut GzBuilder;
    fn os(_: auto, fs_type: FileSystemType): &mut GzBuilder;
    fn xfl(_: auto, flags: ExtraFlags): &mut GzBuilder;
    fn intoHeaderXfl(_: auto, alloc: std.mem.Allocator, lvl: ExtraFlags): ![]u8;
    fn intoHeader(alloc: std.mem.Allocator): ![]u8;
    fn intoHeaderWithChecksum(alloc: std.mem.Allocator): ![]u8;
    fn intoHeaderInner(alloc: std.mem.Allocator, use_crc: bool): ![]u8;
}

export class GzHeader {
    alloc: std.mem.Allocator,
    extra_buf: ([]u8)?,
    filename_buf: ([]u8)?,
    comment_buf: ([]u8)?,
    mtime_val: u32,
    os_val: u8,
    xfl_val: u8,
    fn deinit(_: auto);
    fn filename(): (&[]u8)?;
    fn extra(): (&[]u8)?;
    fn comment(): (&[]u8)?;
    fn mtime(): u32;
    fn mtimeAsDatetime(): u64?;
    fn os(): u8;
    fn xfl(): u8;
    fn eql(other: GzHeader): bool;
    fn toDisplayString(alloc: std.mem.Allocator): ![]u8;
}

export fn optSliceEql(a: (&[]u8)?, b: (&[]u8)?): bool;
export fn readLeU16(r: auto): !u16;
export fn readGzHeader(alloc: std.mem.Allocator, r: auto): !GzHeader;
export fn readGzHeaderFromSlice(alloc: std.mem.Allocator, data: &[]u8): !GzHeader;
