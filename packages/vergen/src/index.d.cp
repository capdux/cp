// Type definitions for CP

export error VergenError { InvalidSourceDateEpoch, MissingCargoEnv, InvalidRegexFilter, RustcVersionParseFailed, SysinfoUnavailable, OutOfMemory }

export enum VergenKey {
    BuildDate,
    BuildTimestamp,
    BuildTimestampUnix,
    CargoDebug,
    CargoFeatures,
    CargoOptLevel,
    CargoTargetTriple,
    CargoDependencies,
    RustcChannel,
    RustcCommitDate,
    RustcCommitHash,
    RustcHostTriple,
    RustcLlvmVersion,
    RustcSemver,
    SysinfoName,
    SysinfoOsVersion,
    SysinfoUser,
    SysinfoTotalMemory,
    SysinfoCpuVendor,
    SysinfoCpuCoreCount,
    SysinfoCpuName,
    SysinfoCpuBrand,
    SysinfoCpuFrequency
}

export class EnvPair {
    key: &[]u8,
    value: &[]u8,
}

export class EnvStore {
    overrides: std.StringHashMap([]const u8),
    use_process_env: bool,
    fn init(alloc: std.mem.Allocator): EnvStore;
    fn initWithProcessEnv(alloc: std.mem.Allocator): EnvStore;
    fn deinit(_: auto);
    fn set(_: auto, key: &[]u8, val: &[]u8): !void;
    fn remove(_: auto, key: &[]u8): bool;
    fn get(key: &[]u8): (&[]u8)?;
    fn collectWithPrefix(alloc: std.mem.Allocator, prefix: &[]u8): !std.ArrayList(EnvPair);
}

export fn getProcessEnv(key: &[]u8): (&[]u8)?;
export class DefaultConfig {
    idempotent: bool,
    fail_on_error: bool,
    quiet: bool,
    fn default(): DefaultConfig;
    fn isIdempotent(): bool;
    fn shouldFailOnError(): bool;
    fn isQuiet(): bool;
}

export class RustcEnvEntry {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CargoRustcEnvMap {
    entries: std.ArrayList(RustcEnvEntry),
    fn init(): CargoRustcEnvMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn put(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn len(): usize;
}

export class CargoWarning {
    messages: std.ArrayList([]u8),
    fn init(): CargoWarning;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn len(): usize;
}

export class CargoRerunIfChanged {
    paths: std.ArrayList([]u8),
    envs: std.ArrayList([]u8),
    fn init(): CargoRerunIfChanged;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addPath(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn addEnv(_: auto, alloc: std.mem.Allocator, env_name: &[]u8): !void;
}

export fn addMapEntry(alloc: std.mem.Allocator, key: VergenKey, value: &[]u8, map: &mut CargoRustcEnvMap): !void;
export fn addDefaultMapEntry(alloc: std.mem.Allocator, key: VergenKey, map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning): !void;
export fn addUnavailableMapEntry(alloc: std.mem.Allocator, key: VergenKey, map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning): !void;
export class CustomEntry {
    key: &[]u8,
    value: &[]u8,
}

export class AddCustomEntries {
    items: &[]CustomEntry,
    fn fromSlice(items: &[]CustomEntry): AddCustomEntries;
}

export class Emitter {
    config: DefaultConfig,
    env_map: CargoRustcEnvMap,
    warnings: CargoWarning,
    rerun: CargoRerunIfChanged,
    disable_buildrs: bool,
    env_store: EnvStore,
    fn new(alloc: std.mem.Allocator): Emitter;
    fn default(alloc: std.mem.Allocator): Emitter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn idempotent(_: auto): &mut Emitter;
    fn failOnError(_: auto): &mut Emitter;
    fn quiet(_: auto): &mut Emitter;
    fn disableBuildrs(_: auto): &mut Emitter;
    fn withEnv(_: auto, key: &[]u8, val: &[]u8): !&mut Emitter;
    fn effectiveIdempotent(): bool;
    fn effectiveFailOnError(): bool;
    fn addBuild(_: auto, alloc: std.mem.Allocator, build: Build): !&mut Emitter;
    fn addCargo(_: auto, alloc: std.mem.Allocator, cargo: Cargo): !&mut Emitter;
    fn addRustc(_: auto, alloc: std.mem.Allocator, rustc: Rustc): !&mut Emitter;
    fn addSysinfo(_: auto, alloc: std.mem.Allocator, si: Sysinfo): !&mut Emitter;
    fn addCustomEntries(_: auto, alloc: std.mem.Allocator, custom: AddCustomEntries): !&mut Emitter;
    fn get(key: &[]u8): (&[]u8)?;
    fn emitToBuffer(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class CivilDateTime {
    year: i64,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
}

export fn unixSecondsToCivil(epoch_secs: i64): CivilDateTime;
export fn formatIsoDate(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8;
export fn formatIsoTimestamp(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8;
export fn formatUnixTimestamp(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8;
export fn currentUnixSeconds(): i64;
export class BuildBuilder {
    all_flag: bool,
    opt_build_date: bool?,
    opt_build_timestamp: bool?,
    opt_build_timestamp_unix: bool?,
    opt_use_local: bool,
    fn init(): BuildBuilder;
    fn all(_: auto): &mut BuildBuilder;
    fn buildDate(_: auto, enable: bool): &mut BuildBuilder;
    fn buildTimestamp(_: auto, enable: bool): &mut BuildBuilder;
    fn buildTimestampUnix(_: auto, enable: bool): &mut BuildBuilder;
    fn useLocal(_: auto, enable: bool): &mut BuildBuilder;
    fn build(): Build;
}

export class Build {
    all: bool,
    build_date: bool,
    build_timestamp: bool,
    build_timestamp_unix: bool,
    use_local: bool,
    fn builder(): BuildBuilder;
    fn allBuild(): Build;
    fn allBuilder(): BuildBuilder;
    fn any(): bool;
    fn addEntries(alloc: std.mem.Allocator, config: DefaultConfig, env_store: &EnvStore, env_map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning, rerun: &mut CargoRerunIfChanged): !void;
    fn addAllDefaults(alloc: std.mem.Allocator, env_map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning): !void;
}

export enum DependencyKind {
    Normal,
    Development,
    Build,
    Unknown
}

export class DependencyEntry {
    name: &[]u8,
    version: &[]u8,
    kind: DependencyKind,
}

export class CargoBuilder {
    all_flag: bool,
    opt_debug: bool?,
    opt_features: bool?,
    opt_opt_level: bool?,
    opt_target_triple: bool?,
    opt_dependencies: bool?,
    opt_name_filter: (&[]u8)?,
    opt_dep_kind_filter: DependencyKind?,
    opt_dep_entries: &[]DependencyEntry,
    fn init(): CargoBuilder;
    fn all(_: auto): &mut CargoBuilder;
    fn debug(_: auto, enable: bool): &mut CargoBuilder;
    fn features(_: auto, enable: bool): &mut CargoBuilder;
    fn optLevel(_: auto, enable: bool): &mut CargoBuilder;
    fn targetTriple(_: auto, enable: bool): &mut CargoBuilder;
    fn dependencies(_: auto, enable: bool): &mut CargoBuilder;
    fn nameFilter(_: auto, pattern: &[]u8): &mut CargoBuilder;
    fn depKindFilter(_: auto, kind: DependencyKind): &mut CargoBuilder;
    fn withDependencyEntries(_: auto, entries: &[]DependencyEntry): &mut CargoBuilder;
    fn build(): Cargo;
}

export class Cargo {
    all: bool,
    debug: bool,
    features: bool,
    opt_level: bool,
    target_triple: bool,
    dependencies: bool,
    name_filter: (&[]u8)?,
    dep_kind_filter: DependencyKind?,
    dep_entries: &[]DependencyEntry,
    fn builder(): CargoBuilder;
    fn allCargo(): Cargo;
    fn allBuilder(): CargoBuilder;
    fn any(): bool;
    fn addEntries(alloc: std.mem.Allocator, config: DefaultConfig, env_store: &EnvStore, env_map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning, rerun: &mut CargoRerunIfChanged): !void;
}

export fn collectCargoFeatures(alloc: std.mem.Allocator, env_store: &EnvStore): ![]u8;
export fn formatDependencies(alloc: std.mem.Allocator, entries: &[]DependencyEntry, name_filter: (&[]u8)?, dep_kind_filter: DependencyKind?): ![]u8;
export enum Channel {
    Dev,
    Nightly,
    Beta,
    Stable
}

export class VersionMeta {
    semver: &[]u8,
    commit_hash: (&[]u8)?,
    commit_date: (&[]u8)?,
    host: &[]u8,
    channel: Channel,
    llvm_version: (&[]u8)?,
}

export fn parseRustcVersionVerbose(text: &[]u8): !VersionMeta;
export class RustcBuilder {
    all_flag: bool,
    opt_channel: bool?,
    opt_commit_date: bool?,
    opt_commit_hash: bool?,
    opt_host_triple: bool?,
    opt_llvm_version: bool?,
    opt_semver: bool?,
    opt_version_text: (&[]u8)?,
    fn init(): RustcBuilder;
    fn all(_: auto): &mut RustcBuilder;
    fn channel(_: auto, enable: bool): &mut RustcBuilder;
    fn commitDate(_: auto, enable: bool): &mut RustcBuilder;
    fn commitHash(_: auto, enable: bool): &mut RustcBuilder;
    fn hostTriple(_: auto, enable: bool): &mut RustcBuilder;
    fn llvmVersion(_: auto, enable: bool): &mut RustcBuilder;
    fn semver(_: auto, enable: bool): &mut RustcBuilder;
    fn withVersionText(_: auto, text: &[]u8): &mut RustcBuilder;
    fn build(): Rustc;
}

export class Rustc {
    all: bool,
    channel: bool,
    commit_date: bool,
    commit_hash: bool,
    host_triple: bool,
    llvm_version: bool,
    semver: bool,
    version_text: (&[]u8)?,
    fn builder(): RustcBuilder;
    fn allRustc(): Rustc;
    fn allBuilder(): RustcBuilder;
    fn any(): bool;
    fn addEntries(alloc: std.mem.Allocator, config: DefaultConfig, env_store: &EnvStore, env_map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning, rerun: &mut CargoRerunIfChanged): !void;
    fn addAllDefaults(alloc: std.mem.Allocator, env_map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning): !void;
}

export class CpuRefreshKind {
    cpu_usage: bool,
    frequency: bool,
    fn nothing(): CpuRefreshKind;
    fn everything(): CpuRefreshKind;
    fn withCpuUsage(): CpuRefreshKind;
    fn withoutCpuUsage(): CpuRefreshKind;
    fn withFrequency(): CpuRefreshKind;
    fn withoutFrequency(): CpuRefreshKind;
}

export class MemoryRefreshKind {
    ram: bool,
    swap: bool,
    fn nothing(): MemoryRefreshKind;
    fn everything(): MemoryRefreshKind;
    fn withRam(): MemoryRefreshKind;
    fn withSwap(): MemoryRefreshKind;
}

export class ProcessRefreshKind {
    user: bool,
    memory: bool,
    fn nothing(): ProcessRefreshKind;
    fn everything(): ProcessRefreshKind;
}

export class RefreshKind {
    cpu: CpuRefreshKind,
    memory: MemoryRefreshKind,
    processes: ProcessRefreshKind,
    fn nothing(): RefreshKind;
    fn everything(): RefreshKind;
    fn withCpu(cpu: CpuRefreshKind): RefreshKind;
    fn withMemory(memory: MemoryRefreshKind): RefreshKind;
    fn withProcesses(processes: ProcessRefreshKind): RefreshKind;
}

export fn formatTotalMemory(alloc: std.mem.Allocator, total_bytes: u64): ![]u8;
export class SystemSnapshot {
    os_name: (&[]u8)?,
    os_version: (&[]u8)?,
    user: (&[]u8)?,
    total_memory_bytes: u64?,
    cpu_vendor: (&[]u8)?,
    cpu_core_count: usize?,
    cpu_name: (&[]u8)?,
    cpu_brand: (&[]u8)?,
    cpu_frequency_mhz: u64?,
    fn fromHostDefaults(env_store: &EnvStore): SystemSnapshot;
}

export class SysinfoBuilder {
    all_flag: bool,
    opt_refresh_kind: RefreshKind?,
    opt_name: bool?,
    opt_os_version: bool?,
    opt_user: bool?,
    opt_memory: bool?,
    opt_cpu_vendor: bool?,
    opt_cpu_core_count: bool?,
    opt_cpu_name: bool?,
    opt_cpu_brand: bool?,
    opt_cpu_frequency: bool?,
    opt_snapshot: SystemSnapshot?,
    fn init(): SysinfoBuilder;
    fn all(_: auto): &mut SysinfoBuilder;
    fn refreshKind(_: auto, rk: RefreshKind): &mut SysinfoBuilder;
    fn name(_: auto, enable: bool): &mut SysinfoBuilder;
    fn osVersion(_: auto, enable: bool): &mut SysinfoBuilder;
    fn user(_: auto, enable: bool): &mut SysinfoBuilder;
    fn memory(_: auto, enable: bool): &mut SysinfoBuilder;
    fn cpuVendor(_: auto, enable: bool): &mut SysinfoBuilder;
    fn cpuCoreCount(_: auto, enable: bool): &mut SysinfoBuilder;
    fn cpuName(_: auto, enable: bool): &mut SysinfoBuilder;
    fn cpuBrand(_: auto, enable: bool): &mut SysinfoBuilder;
    fn cpuFrequency(_: auto, enable: bool): &mut SysinfoBuilder;
    fn withSnapshot(_: auto, snap: SystemSnapshot): &mut SysinfoBuilder;
    fn build(): Sysinfo;
}

export class Sysinfo {
    all: bool,
    refresh_kind: RefreshKind?,
    name: bool,
    os_version: bool,
    user: bool,
    memory: bool,
    cpu_vendor: bool,
    cpu_core_count: bool,
    cpu_name: bool,
    cpu_brand: bool,
    cpu_frequency: bool,
    snapshot: SystemSnapshot?,
    fn builder(): SysinfoBuilder;
    fn allSysinfo(): Sysinfo;
    fn allBuilder(): SysinfoBuilder;
    fn any(): bool;
    fn addEntries(alloc: std.mem.Allocator, config: DefaultConfig, env_store: &EnvStore, env_map: &mut CargoRustcEnvMap, warnings: &mut CargoWarning, rerun: &mut CargoRerunIfChanged): !void;
}

