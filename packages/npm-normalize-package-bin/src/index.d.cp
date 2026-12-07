// Type definitions for CP

export class BinEntry {
    key: &[]u8,
    target: (&[]u8)?,
}

export enum BinFieldKind {
    None,
    String,
    Array,
    Object,
    Invalid
}

export class PackageManifest {
    name: (&[]u8)?,
    bin_kind: BinFieldKind,
    bin_str: (&[]u8)?,
    bin_arr: &[]&[]u8,
    bin_obj: &[]BinEntry,
    fn empty(pkg_name: (&[]u8)?): PackageManifest;
    fn withString(pkg_name: (&[]u8)?, bin_path: &[]u8): PackageManifest;
    fn withArray(pkg_name: (&[]u8)?, bin_paths: &[]&[]u8): PackageManifest;
    fn withObject(pkg_name: (&[]u8)?, entries: &[]BinEntry): PackageManifest;
    fn withInvalid(pkg_name: (&[]u8)?): PackageManifest;
}

export class CleanBinEntry {
    key: &[]u8,
    value: &[]u8,
}

export class NormalizedPackage {
    name: (&[]u8)?,
    bin: ([]CleanBinEntry)?,
    allocator: std.mem.Allocator,
    fn get(key: &[]u8): (&[]u8)?;
    fn count(): usize;
    fn hasBin(): bool;
    fn deinit(_: auto);
}

export fn posixBasename(input: &[]u8): &[]u8;
export fn posixJoinRootSlice(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn sanitizeBinKey(allocator: std.mem.Allocator, bin_key: &[]u8): ![]u8;
export fn sanitizeBinTarget(allocator: std.mem.Allocator, target: &[]u8): ![]u8;
export fn removeBin(allocator: std.mem.Allocator, pkg: PackageManifest): NormalizedPackage;
export fn normalizeObject(allocator: std.mem.Allocator, pkg_name: (&[]u8)?, orig: &[]BinEntry): !NormalizedPackage;
export fn normalizeString(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;
export fn normalizeArray(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;
export fn normalize(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;
