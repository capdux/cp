// Type definitions for CP

export class VsVersion {
    full: &[]u8,
    major: u32,
    minor: u32,
}

export class VsModernSpec {
    major: u32,
    year: u32,
    msbuild_rel: &[]u8,
    toolset: &[]u8,
}

export class VsOlderSpec {
    version: VsVersion,
    year: u32,
    toolset: &[]u8,
}

export class WinSdkParsed {
    version: &[]u8,
    full_version: []u8,
}

export class VsSdkInfo {
    version: &[]u8,
    full_version: &[]u8,
    include_paths: &[]&[]u8,
    lib_paths: &[]&[]u8,
}

export class VsInstallation {
    path: &[]u8,
    version: VsVersion,
    year: u32,
    toolset: &[]u8,
    msbuild: &[]u8,
    cl: &[]u8,
    include_paths: &[]&[]u8,
    lib_paths: &[]&[]u8,
    sdks: &[]VsSdkInfo,
}

export fn modernMSBuildPath(arch: &[]u8): &[]u8;
export fn lookupModernVsSpec(major: u32, arch: &[]u8): VsModernSpec?;
export fn isPackageMSBuild(pkg: &[]u8): bool;
export fn isPackageVCTools(pkg: &[]u8): bool;
export fn isPackageExpress(pkg: &[]u8): bool;
export fn checkRequiredPackages(packages: &[]&[]u8): bool;
export fn parseWinSdkPackage(allocator: std.mem.Allocator, pkg: &[]u8): !WinSdkParsed?;
export fn versionStringCompare(a: &[]u8, b: &[]u8): i32;
export fn parseVsVersionString(ver: &[]u8): VsVersion?;
export fn parseRegQueryOutput(output: &[]u8, value_name: &[]u8): (&[]u8)?;
export fn sortVsInstallations(items: []VsInstallation);
export fn sortSdks(items: []VsSdkInfo);
export fn findVS(allocator: std.mem.Allocator): ![]VsInstallation;
export error BuildCheckError { InvalidType, InvalidSymbolName, InvalidFunctionName, InvalidHeader, InvalidFeature, CompilerNotDetected, MsvsVersionNotFound, OutOfMemory }

export enum LangType {
    c,
    cxx
}

export enum CompilerKind {
    unknown,
    gnu,
    clang,
    msvc
}

export class CompilerVersion {
    major: u32,
    minor: u32,
    patch: u32,
}

export class CompilerProbeResult {
    kind: CompilerKind,
    version: CompilerVersion,
}

export fn parseLangType(s: &[]u8): !LangType;
export fn langFlag(lang: LangType): &[]u8;
export fn isHeaderDecorated(header: &[]u8): bool;
export fn normalizeHeader(allocator: std.mem.Allocator, header: &[]u8): ![]u8;
export fn stripHeaderDecoration(header: &[]u8): &[]u8;
export fn renderHeaders(allocator: std.mem.Allocator, headers: &[]&[]u8): ![]u8;
export fn makeDefine(allocator: std.mem.Allocator, name: &[]u8, rendered: bool): ![]u8;
export fn formatDeclName(symbol_name: &[]u8): &[]u8;
export fn formatDeclUse(allocator: std.mem.Allocator, symbol_name: &[]u8): ![]u8;
export fn buildDeclaredCheckCode(allocator: std.mem.Allocator, headers_list: &[]u8, symbol_name: &[]u8): ![]u8;
export fn buildFunctionCheckCode(allocator: std.mem.Allocator, func_name: &[]u8): ![]u8;
export fn buildHeaderCheckCode(allocator: std.mem.Allocator, headers_list: &[]u8): ![]u8;
export fn buildStrerrorRCharPCode(allocator: std.mem.Allocator, headers_list: &[]u8): ![]u8;
export fn parseGnuClangProbeOutput(stdout: &[]u8): CompilerProbeResult?;
export fn parseMsvcProbeOutput(stdout: &[]u8): CompilerProbeResult?;
export class CompileOutcome {
    ok: bool,
    output: &[]u8,
}

export class BuildCheckConfig {
    compiler_c: (&[]u8)?,
    compiler_cxx: (&[]u8)?,
    cache: bool,
    compile_hook: CompileCallback?,
    forced_kind: CompilerKind,
}

export class CheckOptions {
    headers: (&[]&[]u8)?,
    search_libs: &[]&[]u8,
}

export class StrerrorRResult {
    declared: bool,
    returns_char_ptr: bool,
}

export class BuildEnvironment {
    cc: &[]u8,
    cxx: &[]u8,
    cc_kind: CompilerKind,
    cc_version: CompilerVersion,
    cxx_kind: CompilerKind,
    cxx_version: CompilerVersion,
    cache_enabled: bool,
    compile_hook: CompileCallback?,
    bool_cache: std.ArrayList(BoolCacheItem),
    func_cache: std.ArrayList(FuncCacheItem),
    feature_defines: std.ArrayList([]u8),
    feature_libs: std.ArrayList([]u8),
    strerror_cached: StrerrorRResult?,
    fn init(cfg: BuildCheckConfig): BuildEnvironment;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getBoolCache(lang: LangType, subtype: &[]u8, key: &[]u8): bool?;
    fn setBoolCache(_: auto, allocator: std.mem.Allocator, lang: LangType, subtype: &[]u8, key: &[]u8, value: bool): !void;
    fn hasFuncCache(lang: LangType, key: &[]u8): bool;
    fn setFuncCache(_: auto, allocator: std.mem.Allocator, lang: LangType, key: &[]u8, lib_flag: (&[]u8)?): !void;
    fn tryCompile(_: auto, lang: LangType, code: &[]u8, compiler_params: &[]&[]u8): CompileOutcome;
    fn getDefaultHeaders(_: auto, allocator: std.mem.Allocator, lang: LangType): ![]&[]u8;
    fn checkHeader(_: auto, allocator: std.mem.Allocator, lang: LangType, header: &[]u8): !bool;
    fn checkDeclared(_: auto, allocator: std.mem.Allocator, lang: LangType, symbol_name: &[]u8, opts: CheckOptions): !bool;
    fn checkFunction(_: auto, allocator: std.mem.Allocator, lang: LangType, func_name: &[]u8, opts: CheckOptions): !bool;
    fn checkFeatureStrerrorR(_: auto, allocator: std.mem.Allocator): !StrerrorRResult;
    fn defines(allocator: std.mem.Allocator, lang_filter: LangType?, rendered: bool): ![][]u8;
    fn libs(allocator: std.mem.Allocator, lang_filter: LangType?): ![][]u8;
}

