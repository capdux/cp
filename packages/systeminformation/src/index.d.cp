// Type definitions for CP

export enum Platform {
    linux,
    darwin,
    win32,
    freebsd,
    openbsd,
    netbsd,
    sunos,
    unknown
}

export fn currentPlatform(): Platform;
export fn isLinux(): bool;
export fn isDarwin(): bool;
export fn isWindows(): bool;
export fn isFreeBSD(): bool;
export fn isOpenBSD(): bool;
export fn isNetBSD(): bool;
export fn isBSD(): bool;
export fn isSunOS(): bool;
export fn platformName(p: Platform): &[]u8;
export fn currentArchName(): &[]u8;
export fn noop();
export class SmallStr {
    buf: [128]u8,
    len: usize,
    fn empty(): SmallStr;
    fn fromSlice(s: &[]u8): SmallStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, b: u8);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn eqlIgnoreCase(other: &[]u8): bool;
    fn clear(_: auto);
}

export class MedStr {
    buf: [256]u8,
    len: usize,
    fn empty(): MedStr;
    fn fromSlice(s: &[]u8): MedStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, b: u8);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn eqlIgnoreCase(other: &[]u8): bool;
    fn clear(_: auto);
}

export class LongStr {
    buf: [1024]u8,
    len: usize,
    fn empty(): LongStr;
    fn fromSlice(s: &[]u8): LongStr;
    fn set(_: auto, s: &[]u8);
    fn append(_: auto, s: &[]u8);
    fn appendByte(_: auto, b: u8);
    fn slice(): &[]u8;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
    fn clear(_: auto);
}

export fn openReadOnlyFd(path: &[]u8): i32?;
export fn closeFd(fd: i32);
export fn pathExists(path: &[]u8): bool;
export fn readFileIntoBuf(path: &[]u8, out: []u8): (&[]u8)?;
export fn readFileTrimmedBuf(path: &[]u8, out: []u8): (&[]u8)?;
export fn readFileAlloc(allocator: std.mem.Allocator, path: &[]u8, max_bytes: usize): ![]u8;
export fn readLinkIntoBuf(path: &[]u8, out: []u8): (&[]u8)?;
export fn listDirNamesAlloc(allocator: std.mem.Allocator, dir_path: &[]u8): ![][]u8;
export fn freeStringSlice(allocator: std.mem.Allocator, items: [][]u8);
export fn joinPathBuf(base: &[]u8, child: &[]u8, out: []u8): (&[]u8)?;
export fn joinPath3Buf(a: &[]u8, b: &[]u8, c: &[]u8, out: []u8): (&[]u8)?;
export fn nanoSeconds(): i64;
export fn currentTimeMillis(): i64;
export fn currentTimeSeconds(): i64;
export fn readUptimeSeconds(): f64;
export fn asciiLower(c: u8): u8;
export fn asciiUpper(c: u8): u8;
export fn isAsciiSpace(c: u8): bool;
export fn isAsciiDigit(c: u8): bool;
export fn isAsciiHex(c: u8): bool;
export fn isAsciiAlpha(c: u8): bool;
export fn isAsciiAlnum(c: u8): bool;
export fn trimSpaces(s: &[]u8): &[]u8;
export fn stripQuotes(s: &[]u8): &[]u8;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn indexOfIgnoreCase(haystack: &[]u8, needle: &[]u8): usize?;
export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn toLowerBuf(s: &[]u8, out: []u8): &[]u8;
export fn toUpperBuf(s: &[]u8, out: []u8): &[]u8;
export fn toI64(s: &[]u8, fallback: i64): i64;
export fn toInt(s: &[]u8): i32;
export fn toU64(s: &[]u8, fallback: u64): u64;
export fn toU32(s: &[]u8, fallback: u32): u32;
export fn toU16(s: &[]u8, fallback: u16): u16;
export fn toFloat(s: &[]u8, fallback: f64): f64;
export fn parseHexU64(s: &[]u8, fallback: u64): u64;
export fn parseHexU32(s: &[]u8, fallback: u32): u32;
export fn parseHexU16(s: &[]u8, fallback: u16): u16;
export fn parseHumanSize(s: &[]u8): u64;
export fn roundTo(value: f64, decimals: u8): f64;
export fn mathMinF64(a: f64, b: f64): f64;
export fn mathMaxF64(a: f64, b: f64): f64;
export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn sanitizeShellString(s: &[]u8, strict: bool, out: []u8): &[]u8;
export fn cleanString(s: &[]u8, out: []u8): &[]u8;
export fn decodeEscapeSequence(s: &[]u8, out: []u8): &[]u8;
export fn getValue(text: &[]u8, property: &[]u8, separator: u8, trimmed: bool, line_match: bool): &[]u8;
export fn countLines(text: &[]u8, starting_with: &[]u8): usize;
export class KeyValue {
    key: &[]u8,
    value: &[]u8,
}

export fn splitKeyValue(line: &[]u8, sep: u8): KeyValue?;
export fn parseCsvLine(line: &[]u8, delimiter: u8, out: []&[]u8): usize;
export fn parseIniValue(text: &[]u8, section: &[]u8, key: &[]u8): &[]u8;
export class ColumnSpan {
    name: &[]u8,
    start: usize,
    end: usize,
}

export fn detectColumns(header_line: &[]u8, out: []ColumnSpan): usize;
export fn extractColumn(line: &[]u8, col: ColumnSpan, is_last: bool): &[]u8;
export fn splitWhitespace(line: &[]u8, out: []&[]u8): usize;
export class ParsedDateTime {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    valid: bool,
}

export fn parseDateTime(s: &[]u8): ParsedDateTime;
export fn formatIsoDate(dt: ParsedDateTime, out: []u8): &[]u8;
export fn formatIsoDateTime(dt: ParsedDateTime, out: []u8): &[]u8;
export fn isWsl(): bool;
export fn isContainer(): bool;
export fn isRaspberryCpuInfo(cpuinfo: &[]u8): bool;
export fn isRaspberry(): bool;
export class RpiInfo {
    valid: bool,
    model: &[]u8,
    revision: &[]u8,
    processor: &[]u8,
    manufacturer: &[]u8,
    memory_mb: u32,
}

export fn decodeRpiRevision(rev_hex: &[]u8): RpiInfo;
export fn normalizeDmiValue(raw: &[]u8): &[]u8;
export fn formatBytes(bytes: u64, out: []u8): &[]u8;
export class IdNameEntry {
    id: u16,
    name: &[]u8,
}

export class StrPair {
    key: &[]u8,
    value: &[]u8,
}

export class LegacyRpiEntry {
    code: &[]u8,
    model: &[]u8,
    revision: &[]u8,
    memory_mb: u32,
    manufacturer: &[]u8,
}

export fn lookupChassisType(code: u16): &[]u8;
export fn lookupMacosCodename(release: &[]u8): &[]u8;
export fn lookupDistroLogo(distro_id: &[]u8): &[]u8;
export fn lookupWindowsCodepage(cp: u16): &[]u8;
export fn lookupPciVendor(vendor_id: u16): &[]u8;
export fn lookupUsbVendor(vendor_id: u16): &[]u8;
export fn lookupUsbClassName(class_code: u8): &[]u8;
export fn detectVirtualHost(text: &[]u8): &[]u8;
export fn lookupLegacyRpi(code: &[]u8): LegacyRpiEntry?;
export fn lookupMemoryFormFactor(code: u16): &[]u8;
export fn lookupMemoryType(code: u16): &[]u8;
export fn lookupWinMemoryType(code_str: &[]u8): &[]u8;
export fn plistGetValue(xml: &[]u8, target_key: &[]u8): &[]u8;
export fn plistGetBool(xml: &[]u8, target_key: &[]u8): bool;
export fn plistGetI64(xml: &[]u8, target_key: &[]u8, fallback: i64): i64;
export fn semverCompare(v1: &[]u8, v2: &[]u8): i32;
export fn sanitizeContainerId(s: &[]u8, out: []u8): &[]u8;
export fn sanitizeImageId(s: &[]u8, out: []u8): &[]u8;
export fn sanitizeDriveLetter(s: &[]u8): u8;
export fn isProtoKey(key: &[]u8): bool;
export fn hex2bin(hex: &[]u8, out: []u8): &[]u8;
export class SplitNumberParts {
    prefix: &[]u8,
    suffix: &[]u8,
}

export fn splitByNumber(s: &[]u8): SplitNumberParts;
export fn grepLines(allocator: std.mem.Allocator, text: &[]u8, pattern: &[]u8): ![]u8;
export fn parseTime12h(raw: &[]u8, out: []u8): &[]u8;
export class SystemData {
    manufacturer: SmallStr,
    model: SmallStr,
    version: SmallStr,
    serial: SmallStr,
    uuid: SmallStr,
    sku: SmallStr,
    virtual: bool,
    virtual_host: SmallStr,
    raspberry_manufacturer: SmallStr,
    raspberry_processor: SmallStr,
    raspberry_type: SmallStr,
    raspberry_revision: SmallStr,
}

export class BiosData {
    vendor: SmallStr,
    version: SmallStr,
    release_date: SmallStr,
    revision: SmallStr,
    serial: SmallStr,
    language: SmallStr,
    features: MedStr,
}

export class BaseboardData {
    manufacturer: SmallStr,
    model: SmallStr,
    version: SmallStr,
    serial: SmallStr,
    asset_tag: SmallStr,
    mem_max: u64,
    mem_slots: u32,
}

export class ChassisData {
    manufacturer: SmallStr,
    model: SmallStr,
    chassis_type: SmallStr,
    version: SmallStr,
    serial: SmallStr,
    asset_tag: SmallStr,
    sku: SmallStr,
}

export fn system(): SystemData;
export fn applyRpiFromCpuInfo(data: &mut SystemData, cpuinfo: &[]u8);
export fn detectSystemVirtual(data: &mut SystemData);
export fn bios(): BiosData;
export fn baseboard(): BaseboardData;
export fn chassis(): ChassisData;
export fn parseDmidecodeSystem(text: &[]u8): SystemData;
export fn parseDmidecodeBios(text: &[]u8): BiosData;
export fn parseDmidecodeBaseboard(text: &[]u8): BaseboardData;
export fn parseDmidecodeChassis(text: &[]u8): ChassisData;
export fn parseMacosHardware(text: &[]u8): SystemData;
export fn parseWindowsSystem(text: &[]u8): SystemData;
export fn parseWindowsBios(text: &[]u8): BiosData;
export class CpuCacheData {
    l1d: u64,
    l1i: u64,
    l2: u64,
    l3: u64,
}

export class CpuData {
    manufacturer: SmallStr,
    brand: MedStr,
    vendor: SmallStr,
    family: SmallStr,
    model: SmallStr,
    stepping: SmallStr,
    revision: SmallStr,
    voltage: SmallStr,
    speed: f64,
    speed_min: f64,
    speed_max: f64,
    governor: SmallStr,
    cores: u32,
    physical_cores: u32,
    performance_cores: u32,
    efficiency_cores: u32,
    processors: u32,
    socket: SmallStr,
    flags: LongStr,
    virtualization: bool,
    cache: CpuCacheData,
}

export class CpuCurrentSpeedData {
    avg: f64,
    min: f64,
    max: f64,
    cores: [256]f64,
    core_count: usize,
}

export class CpuTemperatureData {
    main: f64,
    cores: [128]f64,
    core_count: usize,
    max: f64,
    socket: [16]f64,
    socket_count: usize,
    chipset: f64,
}

export class CpuStatTicks {
    user: u64,
    nice: u64,
    system: u64,
    idle: u64,
    iowait: u64,
    irq: u64,
    softirq: u64,
    steal: u64,
    guest: u64,
    guest_nice: u64,
    fn total(): u64;
    fn active(): u64;
}

export class CurrentLoadCpuData {
    load: f64,
    load_user: f64,
    load_system: f64,
    load_nice: f64,
    load_idle: f64,
    load_irq: f64,
    load_steal: f64,
    load_guest: f64,
    raw_load: u64,
    raw_load_user: u64,
    raw_load_system: u64,
    raw_load_nice: u64,
    raw_load_idle: u64,
    raw_load_irq: u64,
    raw_load_steal: u64,
    raw_load_guest: u64,
}

export class CurrentLoadData {
    avg_load: f64,
    current_load: f64,
    current_load_user: f64,
    current_load_system: f64,
    current_load_nice: f64,
    current_load_idle: f64,
    current_load_irq: f64,
    current_load_steal: f64,
    current_load_guest: f64,
    raw_current_load: u64,
    raw_current_load_user: u64,
    raw_current_load_system: u64,
    raw_current_load_nice: u64,
    raw_current_load_idle: u64,
    raw_current_load_irq: u64,
    raw_current_load_steal: u64,
    raw_current_load_guest: u64,
    cpus: [256]CurrentLoadCpuData,
    cpu_count: usize,
}

export fn normalizeCpuManufacturer(raw_vendor: &[]u8, model_name: &[]u8): &[]u8;
export fn parseSpeedFromBrand(brand: &[]u8): f64;
export fn parseLinuxCpuInfo(text: &[]u8): CpuData;
export fn cpuCache(): CpuCacheData;
export fn cpu(allocator: std.mem.Allocator): CpuData;
export fn cpuFlags(allocator: std.mem.Allocator): LongStr;
export fn cpuCurrentSpeed(allocator: std.mem.Allocator): CpuCurrentSpeedData;
export fn cpuTemperature(): CpuTemperatureData;
export fn parseProcStatLine(line: &[]u8): CpuStatTicks?;
export fn computeCpuLoadFromTicks(ticks: CpuStatTicks): CurrentLoadCpuData;
export fn diffCpuTicks(prev: CpuStatTicks, curr: CpuStatTicks): CpuStatTicks;
export fn parseProcStatLoad(stat_text: &[]u8, loadavg_text: &[]u8): CurrentLoadData;
export fn currentLoad(allocator: std.mem.Allocator): CurrentLoadData;
export fn fullLoad(allocator: std.mem.Allocator): f64;
export fn parseMacosCpuSysctl(text: &[]u8): CpuData;
export class CpuArchEntry {
    family: u16,
    model: u16,
    codename: &[]u8,
    socket: &[]u8,
}

export class ArmPartEntry {
    implementer: u16,
    part: u16,
    name: &[]u8,
}

export fn lookupIntelMicroarch(family: u16, model: u16): CpuArchEntry?;
export fn lookupAmdMicroarch(family: u16, model: u16): CpuArchEntry?;
export fn lookupArmCpuPart(implementer: u16, part: u16): &[]u8;
export class CpuFeatureSummary {
    sse: bool,
    sse2: bool,
    sse3: bool,
    ssse3: bool,
    sse4_1: bool,
    sse4_2: bool,
    avx: bool,
    avx2: bool,
    avx512f: bool,
    fma: bool,
    aes: bool,
    sha: bool,
    bmi1: bool,
    bmi2: bool,
    vmx: bool,
    svm: bool,
    neon: bool,
    sve: bool,
    sve2: bool,
    crc32: bool,
    pmull: bool,
    flag_count: u32,
}

export fn decodeCpuFlags(flags_str: &[]u8): CpuFeatureSummary;
export fn parseLscpuOutput(text: &[]u8): CpuData;
export fn parseLmSensorsOutput(text: &[]u8): CpuTemperatureData;
export fn parseWindowsCpu(text: &[]u8): CpuData;
export class AmdFreqEntry {
    pattern: &[]u8,
    speed_ghz: f64,
}

export class CpuSocketEntry {
    id: u16,
    name: &[]u8,
}

export fn getAmdSpeed(brand: &[]u8): f64;
export fn lookupCpuSocketById(id: u16): &[]u8;
export class MemData {
    total: u64,
    free: u64,
    used: u64,
    active: u64,
    available: u64,
    buffers: u64,
    cached: u64,
    slab: u64,
    buffcache: u64,
    reclaimable: u64,
    swaptotal: u64,
    swapused: u64,
    swapfree: u64,
    writeback: u64,
    dirty: u64,
}

export class MemLayoutData {
    size: u64,
    bank: SmallStr,
    mem_type: SmallStr,
    ecc: bool,
    clock_speed: u32,
    form_factor: SmallStr,
    manufacturer: SmallStr,
    part_num: SmallStr,
    serial_num: SmallStr,
    voltage_configured: f64,
    voltage_min: f64,
    voltage_max: f64,
}

export fn parseLinuxMeminfo(text: &[]u8): MemData;
export fn mem(): MemData;
export fn parseMacosVmStat(vm_stat_text: &[]u8, total_bytes: u64, page_size: u64): MemData;
export fn parseWindowsMem(text: &[]u8): MemData;
export fn parseDmidecodeMemLayout(allocator: std.mem.Allocator, text: &[]u8): ![]MemLayoutData;
export fn parseWindowsMemLayout(allocator: std.mem.Allocator, text: &[]u8): ![]MemLayoutData;
export fn memLayout(allocator: std.mem.Allocator): ![]MemLayoutData;
export class OsData {
    platform: SmallStr,
    distro: SmallStr,
    release: SmallStr,
    codename: SmallStr,
    kernel: SmallStr,
    arch: SmallStr,
    hostname: SmallStr,
    fqdn: SmallStr,
    codepage: SmallStr,
    logofile: SmallStr,
    serial: SmallStr,
    build: SmallStr,
    servicepack: SmallStr,
    uefi: bool,
    hypervisor: bool,
    remote_session: bool,
    wsl: bool,
    container: bool,
}

export class UuidData {
    os: SmallStr,
    hardware: SmallStr,
    macs: MedStr,
}

export class VersionsData {
    kernel: SmallStr,
    openssl: SmallStr,
    system_openssh: SmallStr,
    system_openssl_lib: SmallStr,
    node: SmallStr,
    v8: SmallStr,
    npm: SmallStr,
    yarn: SmallStr,
    pm2: SmallStr,
    gulp: SmallStr,
    grunt: SmallStr,
    git: SmallStr,
    tsc: SmallStr,
    mysql: SmallStr,
    redis: SmallStr,
    mongodb: SmallStr,
    apache: SmallStr,
    nginx: SmallStr,
    php: SmallStr,
    docker: SmallStr,
    postfix: SmallStr,
    postgresql: SmallStr,
    perl: SmallStr,
    python: SmallStr,
    python3: SmallStr,
    pip: SmallStr,
    pip3: SmallStr,
    java: SmallStr,
    gcc: SmallStr,
    virtualbox: SmallStr,
    bash: SmallStr,
    zsh: SmallStr,
    fish: SmallStr,
    powershell: SmallStr,
    dotnet: SmallStr,
    zig: SmallStr,
    cp: SmallStr,
}

export class TimeData {
    current: i64,
    uptime: f64,
    timezone: SmallStr,
    timezone_name: SmallStr,
}

export class UnameInfo {
    sysname: SmallStr,
    nodename: SmallStr,
    release: SmallStr,
    version: SmallStr,
    machine: SmallStr,
}

export fn readUname(): UnameInfo;
export fn parseOsRelease(text: &[]u8, out: &mut OsData);
export fn parseMacosSwVers(text: &[]u8): OsData;
export fn parseWindowsOsInfo(text: &[]u8): OsData;
export fn osInfo(): OsData;
export fn uuid(): UuidData;
export fn versions(): VersionsData;
export fn parseVersionString(text: &[]u8, out: []u8): &[]u8;
export fn shell(): SmallStr;
export fn time(): TimeData;
export class WindowsBuildEntry {
    build: u32,
    release: &[]u8,
    name: &[]u8,
}

export fn lookupWindowsBuild(build_num: u32): WindowsBuildEntry?;
export fn parseLsbRelease(text: &[]u8, out: &mut OsData);
export fn parseRedhatRelease(text: &[]u8, out: &mut OsData);
export fn parseSimpleDistroVersion(distro_name: &[]u8, text: &[]u8, out: &mut OsData);
export class KernelVersionInfo {
    release: SmallStr,
    compiler: MedStr,
    smp: bool,
    preempt: bool,
}

export fn parseProcVersion(text: &[]u8): KernelVersionInfo;
export fn getKernelBootParam(cmdline: &[]u8, key: &[]u8): &[]u8;
export fn applyToolVersion(v: &mut VersionsData, tool: &[]u8, raw_output: &[]u8);
export class FsSizeData {
    fs: MedStr,
    fs_type: SmallStr,
    size: u64,
    used: u64,
    available: u64,
    use_pct: f64,
    mount: MedStr,
    rw: bool,
}

export class FsOpenFilesData {
    max: u64,
    allocated: u64,
    available: u64,
}

export class BlockDevicesData {
    name: SmallStr,
    dev_type: SmallStr,
    fs_type: SmallStr,
    mount: MedStr,
    size: u64,
    physical: SmallStr,
    uuid: SmallStr,
    label: SmallStr,
    model: SmallStr,
    serial: SmallStr,
    removable: bool,
    protocol: SmallStr,
    group: SmallStr,
    device: MedStr,
}

export class FsStatsData {
    rx: u64,
    wx: u64,
    tx: u64,
    rx_sec: f64,
    wx_sec: f64,
    tx_sec: f64,
    ms: i64,
}

export class DisksIoData {
    r_io: u64,
    w_io: u64,
    t_io: u64,
    r_io_sec: f64,
    w_io_sec: f64,
    t_io_sec: f64,
    r_wait_time: u64,
    w_wait_time: u64,
    t_wait_time: u64,
    r_wait_percent: f64,
    w_wait_percent: f64,
    t_wait_percent: f64,
    ms: i64,
}

export class DiskLayoutData {
    device: SmallStr,
    disk_type: SmallStr,
    name: MedStr,
    vendor: SmallStr,
    size: u64,
    bytes_per_sector: u32,
    total_cylinders: u64,
    total_heads: u32,
    total_sectors: u64,
    total_tracks: u64,
    tracks_per_cylinder: u32,
    sectors_per_track: u32,
    firmware_revision: SmallStr,
    serial_num: SmallStr,
    interface_type: SmallStr,
    smart_status: SmallStr,
    temperature: f64,
}

export class MountEntry {
    device: MedStr,
    mount_point: MedStr,
    fs_type: SmallStr,
    options: MedStr,
    rw: bool,
}

export fn parseLinuxFileNr(text: &[]u8): FsOpenFilesData;
export fn fsOpenFiles(): FsOpenFilesData;
export fn parseProcMounts(allocator: std.mem.Allocator, text: &[]u8, include_virtual: bool): ![]MountEntry;
export fn parseDfOutput(allocator: std.mem.Allocator, text: &[]u8): ![]FsSizeData;
export fn fsSize(allocator: std.mem.Allocator): ![]FsSizeData;
export class DiskStatRow {
    major: u32,
    minor: u32,
    name: SmallStr,
    reads_completed: u64,
    reads_merged: u64,
    sectors_read: u64,
    read_time_ms: u64,
    writes_completed: u64,
    writes_merged: u64,
    sectors_written: u64,
    write_time_ms: u64,
    ios_in_progress: u64,
    io_time_ms: u64,
    weighted_io_time_ms: u64,
}

export fn isWholeDiskName(name: &[]u8): bool;
export fn parseDiskStatLine(line: &[]u8): DiskStatRow?;
export fn parseProcDiskStatsFs(text: &[]u8): FsStatsData;
export fn parseProcDiskStatsIo(text: &[]u8): DisksIoData;
export fn fsStats(allocator: std.mem.Allocator): FsStatsData;
export fn disksIO(allocator: std.mem.Allocator): DisksIoData;
export fn blockDevices(allocator: std.mem.Allocator): ![]BlockDevicesData;
export fn diskLayout(allocator: std.mem.Allocator): ![]DiskLayoutData;
export fn parseSmartctlInfo(text: &[]u8, disk: &mut DiskLayoutData);
export fn parseLsblkPairs(allocator: std.mem.Allocator, text: &[]u8): ![]BlockDevicesData;
export class BlkidEntry {
    device: MedStr,
    uuid: SmallStr,
    partuuid: SmallStr,
    fs_type: SmallStr,
    label: SmallStr,
}

export fn parseBlkidOutput(allocator: std.mem.Allocator, text: &[]u8): ![]BlkidEntry;
export class MdRaidArray {
    name: SmallStr,
    state: SmallStr,
    level: SmallStr,
    blocks_kb: u64,
    active_devices: u32,
    total_devices: u32,
    degraded: bool,
}

export fn parseProcMdstat(allocator: std.mem.Allocator, text: &[]u8): ![]MdRaidArray;
export class ZpoolInfo {
    name: SmallStr,
    size: u64,
    alloc: u64,
    free: u64,
    capacity_pct: u32,
    health: SmallStr,
}

export fn parseZpoolList(allocator: std.mem.Allocator, text: &[]u8): ![]ZpoolInfo;
export fn parseMacosDiskutilInfo(text: &[]u8): DiskLayoutData;
export fn parseWindowsVolumes(allocator: std.mem.Allocator, text: &[]u8): ![]FsSizeData;
export fn computeFsStatsRates(prev: FsStatsData, curr: FsStatsData): FsStatsData;
export fn computeDisksIoRates(prev: DisksIoData, curr: DisksIoData): DisksIoData;
export class FstabEntry {
    spec: MedStr,
    mount_point: MedStr,
    fs_type: SmallStr,
    options: MedStr,
    dump: u32,
    pass: u32,
}

export fn parseFstab(allocator: std.mem.Allocator, text: &[]u8): ![]FstabEntry;
export class NvmeSmartLog {
    critical_warning: u32,
    temperature_c: f64,
    available_spare_pct: u32,
    percentage_used: u32,
    data_units_read: u64,
    data_units_written: u64,
    power_cycles: u64,
    power_on_hours: u64,
    unsafe_shutdowns: u64,
    media_errors: u64,
}

export fn parseNvmeSmartLog(text: &[]u8): NvmeSmartLog;
export class PartitionInfo {
    number: u32,
    start: SmallStr,
    end: SmallStr,
    size: SmallStr,
    fs_type: SmallStr,
    name: SmallStr,
    flags: SmallStr,
}

export fn parsePartedMachine(allocator: std.mem.Allocator, text: &[]u8): ![]PartitionInfo;
export class LvmVolumeInfo {
    lv_name: SmallStr,
    vg_name: SmallStr,
    attr: SmallStr,
    size_bytes: u64,
}

export fn parseLvsOutput(allocator: std.mem.Allocator, text: &[]u8): ![]LvmVolumeInfo;
export class IostatDeviceRow {
    device: SmallStr,
    reads_per_sec: f64,
    writes_per_sec: f64,
    rkbs: f64,
    wkbs: f64,
    util_pct: f64,
}

export fn parseIostatDx(allocator: std.mem.Allocator, text: &[]u8): ![]IostatDeviceRow;
export class NetworkInterfacesData {
    iface: SmallStr,
    iface_name: SmallStr,
    is_default: bool,
    ip4: SmallStr,
    ip4subnet: SmallStr,
    ip6: SmallStr,
    ip6subnet: SmallStr,
    mac: SmallStr,
    internal: bool,
    virtual: bool,
    operstate: SmallStr,
    iface_type: SmallStr,
    duplex: SmallStr,
    mtu: u32,
    speed: i32,
    dhcp: bool,
    dns_suffix: SmallStr,
    ieee8021x_auth: SmallStr,
    ieee8021x_state: SmallStr,
    carrier_changes: u32,
}

export class NetworkStatsData {
    iface: SmallStr,
    operstate: SmallStr,
    rx_bytes: u64,
    rx_dropped: u64,
    rx_errors: u64,
    tx_bytes: u64,
    tx_dropped: u64,
    tx_errors: u64,
    rx_sec: f64,
    tx_sec: f64,
    ms: i64,
}

export class NetworkConnectionsData {
    protocol: SmallStr,
    local_address: SmallStr,
    local_port: u16,
    peer_address: SmallStr,
    peer_port: u16,
    state: SmallStr,
    pid: u32,
    process: SmallStr,
    inode: u64,
}

export fn decodeProcHexIpv4(hex: &[]u8, out: []u8): &[]u8;
export fn decodeProcHexIpv6(hex: &[]u8, out: []u8): &[]u8;
export fn decodeLinuxTcpState(state_hex: &[]u8): &[]u8;
export fn cidrToIpv4Mask(prefix: u8, out: []u8): &[]u8;
export fn isVirtualInterfaceName(name: &[]u8): bool;
export class DefaultRouteInfo {
    iface: SmallStr,
    gateway: SmallStr,
}

export fn parseProcNetRoute(text: &[]u8): DefaultRouteInfo;
export fn networkInterfaceDefault(): SmallStr;
export fn networkGatewayDefault(): SmallStr;
export fn networkInterfaces(allocator: std.mem.Allocator): ![]NetworkInterfacesData;
export fn parseProcNetDev(allocator: std.mem.Allocator, text: &[]u8, filter_iface: &[]u8): ![]NetworkStatsData;
export fn networkStats(allocator: std.mem.Allocator, iface: &[]u8): ![]NetworkStatsData;
export fn parseProcNetSockets(allocator: std.mem.Allocator, text: &[]u8, protocol: &[]u8, is_ipv6: bool): ![]NetworkConnectionsData;
export fn networkConnections(allocator: std.mem.Allocator): ![]NetworkConnectionsData;
export class Ipv4Addr {
    octets: [4]u8,
    valid: bool,
    fn toU32(): u32;
    fn isLoopback(): bool;
    fn isPrivate(): bool;
    fn isLinkLocal(): bool;
    fn isMulticast(): bool;
    fn isCgnat(): bool;
}

export fn parseIpv4(s: &[]u8): Ipv4Addr;
export fn ipv4NetworkAddress(ip: Ipv4Addr, mask: Ipv4Addr): Ipv4Addr;
export class OuiEntry {
    prefix: &[]u8,
    vendor: &[]u8,
}

export fn lookupMacVendor(mac: &[]u8): &[]u8;
export fn parseIpAddrOneline(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkInterfacesData;
export class EthtoolInfo {
    speed_mbps: i32,
    duplex: SmallStr,
    link_detected: bool,
    auto_negotiation: bool,
    port: SmallStr,
}

export fn parseEthtoolOutput(text: &[]u8): EthtoolInfo;
export fn parseIfconfigOutput(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkInterfacesData;
export fn parseSsOutput(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkConnectionsData;
export class Ipv6Addr {
    groups: [8]u16,
    valid: bool,
    fn isLoopback(): bool;
    fn isUnspecified(): bool;
    fn isLinkLocal(): bool;
    fn isUniqueLocal(): bool;
    fn isMulticast(): bool;
    fn isGlobalUnicast(): bool;
}

export fn parseIpv6(raw: &[]u8): Ipv6Addr;
export fn formatIpv6Full(addr: Ipv6Addr, out: []u8): &[]u8;
export class ArpEntry {
    ip: SmallStr,
    hw_type: SmallStr,
    flags: SmallStr,
    mac: SmallStr,
    iface: SmallStr,
}

export fn parseProcNetArp(allocator: std.mem.Allocator, text: &[]u8): ![]ArpEntry;
export fn readArpTable(allocator: std.mem.Allocator): ![]ArpEntry;
export class DnsConfig {
    nameservers: [8]SmallStr,
    nameserver_count: usize,
    search_domains: MedStr,
    domain: SmallStr,
}

export fn parseResolvConf(text: &[]u8): DnsConfig;
export fn readDnsConfig(): DnsConfig;
export fn parseWindowsIpconfig(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkInterfacesData;
export fn computeNetworkRates(prev: NetworkStatsData, curr: NetworkStatsData): NetworkStatsData;
export class ProcessesProcessData {
    pid: u32,
    parent_pid: u32,
    name: SmallStr,
    cpu: f64,
    cpuu: f64,
    cpus: f64,
    mem: f64,
    priority: i32,
    mem_vsz: u64,
    mem_rss: u64,
    nice: i32,
    started: SmallStr,
    state: SmallStr,
    tty: SmallStr,
    user: SmallStr,
    command: MedStr,
    params: MedStr,
    path: MedStr,
    threads: u32,
}

export class ProcessesData {
    all: u32,
    running: u32,
    blocked: u32,
    sleeping: u32,
    unknown: u32,
    list: []ProcessesProcessData,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ProcessLoadData {
    proc: SmallStr,
    pid: u32,
    pids: [64]u32,
    pid_count: usize,
    cpu: f64,
    mem: f64,
}

export class ServicesData {
    name: SmallStr,
    running: bool,
    startmode: SmallStr,
    pids: [16]u32,
    pid_count: usize,
    cpu: f64,
    mem: f64,
}

export fn normalizeProcState(code: u8): &[]u8;
export fn parseProcPidStat(stat_line: &[]u8): ProcessesProcessData?;
export fn applyProcCmdline(proc: &mut ProcessesProcessData, cmdline_raw: &[]u8);
export fn applyProcStatus(proc: &mut ProcessesProcessData, status_text: &[]u8);
export fn processes(allocator: std.mem.Allocator): !ProcessesData;
export fn processLoad(allocator: std.mem.Allocator, proc_names: &[]u8): ![]ProcessLoadData;
export fn services(allocator: std.mem.Allocator, srv_names: &[]u8): ![]ServicesData;
export fn parseSystemctlServices(allocator: std.mem.Allocator, text: &[]u8): ![]ServicesData;
export fn parsePsOutput(allocator: std.mem.Allocator, text: &[]u8): ![]ProcessesProcessData;
export class ProcIoStats {
    rchar: u64,
    wchar: u64,
    syscr: u64,
    syscw: u64,
    read_bytes: u64,
    write_bytes: u64,
    cancelled_write_bytes: u64,
}

export fn parseProcPidIo(text: &[]u8): ProcIoStats;
export class ProcStatmInfo {
    size_pages: u64,
    resident_pages: u64,
    shared_pages: u64,
    text_pages: u64,
    data_pages: u64,
}

export fn parseProcPidStatm(text: &[]u8): ProcStatmInfo;
export fn extractContainerIdFromCgroup(text: &[]u8, out: []u8): &[]u8;
export fn parseLaunchctlList(allocator: std.mem.Allocator, text: &[]u8): ![]ServicesData;
export fn parseSysvServiceStatus(allocator: std.mem.Allocator, text: &[]u8): ![]ServicesData;
export fn parseWindowsTasklistCsv(allocator: std.mem.Allocator, text: &[]u8): ![]ProcessesProcessData;
export fn findChildPids(allocator: std.mem.Allocator, list: &[]ProcessesProcessData, parent_pid: u32): ![]u32;
export fn sumProcessRssByName(list: &[]ProcessesProcessData, name_substr: &[]u8): u64;
export class GraphicsControllerData {
    vendor: SmallStr,
    vendor_id: SmallStr,
    model: MedStr,
    bus: SmallStr,
    bus_address: SmallStr,
    vram: u64,
    vram_dynamic: bool,
    sub_device_id: SmallStr,
    driver_version: SmallStr,
    pci_bus: SmallStr,
    device_id: SmallStr,
    name: MedStr,
    utilization_gpu: f64,
    utilization_memory: f64,
    temperature_gpu: f64,
    power_draw: f64,
    clock_core: u32,
    clock_memory: u32,
}

export class GraphicsDisplayData {
    vendor: SmallStr,
    vendor_id: SmallStr,
    model: SmallStr,
    device_name: SmallStr,
    main: bool,
    builtin_display: bool,
    connection: SmallStr,
    size_x: u32,
    size_y: u32,
    pixel_depth: u32,
    resolution_x: u32,
    resolution_y: u32,
    current_res_x: u32,
    current_res_y: u32,
    position_x: i32,
    position_y: i32,
    current_refresh_rate: f64,
    serial: SmallStr,
}

export class GraphicsData {
    controllers: []GraphicsControllerData,
    displays: []GraphicsDisplayData,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class EdidInfo {
    valid: bool,
    manufacturer_id: [3]u8,
    product_code: u16,
    serial_number: u32,
    manufacture_week: u8,
    manufacture_year: u16,
    edid_version: u8,
    edid_revision: u8,
    size_cm_x: u32,
    size_cm_y: u32,
    preferred_res_x: u32,
    preferred_res_y: u32,
    preferred_refresh_hz: f64,
    monitor_name: SmallStr,
    monitor_serial: SmallStr,
}

export fn parseEdid(raw: &[]u8): EdidInfo;
export fn lookupMonitorVendor(pnp_id: &[]u8): &[]u8;
export fn graphics(allocator: std.mem.Allocator): !GraphicsData;
export fn parseLspciGraphics(allocator: std.mem.Allocator, text: &[]u8): ![]GraphicsControllerData;
export fn parseWindowsVideoController(text: &[]u8): GraphicsControllerData;
export class PciGpuEntry {
    vendor_id: u16,
    device_id: u16,
    model: &[]u8,
    default_vram_mb: u32,
}

export fn lookupPciGpu(vendor_id: u16, device_id: u16): PciGpuEntry?;
export fn parseNvidiaSmiCsv(allocator: std.mem.Allocator, text: &[]u8): ![]GraphicsControllerData;
export fn parseXrandrOutput(allocator: std.mem.Allocator, text: &[]u8): ![]GraphicsDisplayData;
export fn parseMacosDisplaysController(text: &[]u8): GraphicsControllerData;
export fn lookupVideoOutputType(code: i32): &[]u8;
export fn getGpuVendorFromModel(model: &[]u8): &[]u8;
export fn getGpuVendorFromId(id_hex: &[]u8): &[]u8;
export fn getMetalVersion(id: &[]u8): &[]u8;
export fn parseNvidiaSmiXmlGpu(gpu_xml: &[]u8): GraphicsControllerData;
export class PnpMonitorVendor {
    id: &[]u8,
    name: &[]u8,
}

export class DisplayPreset {
    width: u32,
    height: u32,
    name: &[]u8,
    aspect: &[]u8,
}

export fn lookupPnpMonitorVendor(pnp_id: &[]u8): &[]u8;
export fn lookupDisplayPreset(width: u32, height: u32): DisplayPreset?;
export fn computeDisplayDiagonalInches(cm_x: u32, cm_y: u32): f64;
export fn computeDisplayPpi(res_x: u32, res_y: u32, cm_x: u32, cm_y: u32): f64;
export class BatteryData {
    has_battery: bool,
    cycle_count: u32,
    is_charging: bool,
    designed_capacity: u64,
    max_capacity: u64,
    current_capacity: u64,
    voltage: f64,
    capacity_unit: SmallStr,
    percent: f64,
    time_remaining: i32,
    ac_connected: bool,
    bat_type: SmallStr,
    model: SmallStr,
    manufacturer: SmallStr,
    serial: SmallStr,
}

export fn battery(allocator: std.mem.Allocator): BatteryData;
export fn parseMacosBattery(text: &[]u8): BatteryData;
export fn parseWindowsBattery(text: &[]u8): BatteryData;
export class AudioData {
    id: SmallStr,
    name: MedStr,
    manufacturer: SmallStr,
    revision: SmallStr,
    driver: SmallStr,
    is_default: bool,
    channel: SmallStr,
    audio_type: SmallStr,
    in_capable: bool,
    out_capable: bool,
    status: SmallStr,
}

export fn inferAudioManufacturer(name: &[]u8): &[]u8;
export fn parseProcAsoundCards(allocator: std.mem.Allocator, text: &[]u8): ![]AudioData;
export fn audio(allocator: std.mem.Allocator): ![]AudioData;
export fn parseWindowsAudio(allocator: std.mem.Allocator, text: &[]u8): ![]AudioData;
export class BluetoothVendorEntry {
    id: u16,
    name: &[]u8,
}

export fn bluetoothVendorCount(): usize;
export fn lookupBluetoothVendor(company_id: u16): &[]u8;
export fn lookupBluetoothVendorHex(hex_str: &[]u8): &[]u8;
export class BluetoothDeviceData {
    device: SmallStr,
    name: MedStr,
    manufacturer: SmallStr,
    mac_device: SmallStr,
    mac_host: SmallStr,
    battery_percent: i32,
    dev_type: SmallStr,
    connected: bool,
}

export fn bluetoothDevices(allocator: std.mem.Allocator): ![]BluetoothDeviceData;
export fn parseBluetoothctlInfo(text: &[]u8): BluetoothDeviceData;
export fn parseMacosBluetoothDevice(text: &[]u8): BluetoothDeviceData;
export class UsbData {
    bus: u32,
    device_id: u32,
    id: SmallStr,
    name: MedStr,
    usb_type: SmallStr,
    removable: bool,
    vendor: SmallStr,
    manufacturer: SmallStr,
    max_power: SmallStr,
    serial_number: SmallStr,
}

export fn usb(allocator: std.mem.Allocator): ![]UsbData;
export fn parseLsusbOutput(allocator: std.mem.Allocator, text: &[]u8): ![]UsbData;
export class UsbDeviceEntry {
    vendor_id: u16,
    product_id: u16,
    category: &[]u8,
    name: &[]u8,
}

export fn lookupCommonUsbDevice(vendor_id: u16, product_id: u16): UsbDeviceEntry?;
export fn decodeUsbSpeedSpec(mbps: u32): &[]u8;
export fn computePcieBandwidthGBps(gen: u8, lanes: u8): f64;
export fn parsePcieGenFromSpeed(speed_str: &[]u8): u8;
export class PrinterData {
    id: SmallStr,
    name: MedStr,
    model: MedStr,
    uri: MedStr,
    uuid: SmallStr,
    status: SmallStr,
    local: bool,
    is_default: bool,
    shared: bool,
}

export fn parseCupsPrintersConf(allocator: std.mem.Allocator, text: &[]u8): ![]PrinterData;
export fn parseLpstatOutput(allocator: std.mem.Allocator, text: &[]u8): ![]PrinterData;
export fn parseWindowsPrinters(allocator: std.mem.Allocator, text: &[]u8): ![]PrinterData;
export fn printer(allocator: std.mem.Allocator): ![]PrinterData;
export class WifiNetworkData {
    ssid: SmallStr,
    bssid: SmallStr,
    mode: SmallStr,
    channel: u32,
    frequency: u32,
    signal_level: i32,
    quality: u32,
    security: SmallStr,
    wpa_flags: SmallStr,
    rsn_flags: SmallStr,
}

export class WifiInterfaceData {
    id: SmallStr,
    iface: SmallStr,
    model: SmallStr,
    vendor: SmallStr,
    mac: SmallStr,
}

export class WifiConnectionData {
    id: SmallStr,
    iface: SmallStr,
    model: SmallStr,
    ssid: SmallStr,
    bssid: SmallStr,
    mode: SmallStr,
    channel: u32,
    frequency: u32,
    wifi_type: SmallStr,
    security: SmallStr,
    signal_level: i32,
    quality: u32,
    tx_rate: f64,
}

export fn wifiFrequencyToChannel(freq_mhz: u32): u32;
export fn wifiChannelToFrequency(channel: u32): u32;
export fn wifiDbmToQuality(dbm: i32): u32;
export fn wifiQualityToDbm(quality: u32): i32;
export fn parseProcNetWireless(allocator: std.mem.Allocator, text: &[]u8): ![]WifiConnectionData;
export fn wifiInterfaces(allocator: std.mem.Allocator): ![]WifiInterfaceData;
export fn wifiConnections(allocator: std.mem.Allocator): ![]WifiConnectionData;
export fn wifiNetworks(allocator: std.mem.Allocator): ![]WifiNetworkData;
export fn parseNmcliWifi(allocator: std.mem.Allocator, text: &[]u8): ![]WifiNetworkData;
export fn parseNetshWifiConnection(text: &[]u8): WifiConnectionData;
export class DockerHttpResponse {
    status_code: u16,
    content_type: SmallStr,
    is_chunked: bool,
    content_length: usize,
    body: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DockerSocket {
    socket_path: MedStr,
    fn init(custom_path: &[]u8): DockerSocket;
    fn isAvailable(): bool;
}

export fn buildDockerHttpGet(endpoint: &[]u8, out: []u8): &[]u8;
export fn decodeChunkedBody(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn parseDockerHttpResponse(allocator: std.mem.Allocator, raw: &[]u8): !DockerHttpResponse;
export fn endpointInfo(): &[]u8;
export fn endpointImages(all: bool): &[]u8;
export fn endpointContainers(all: bool): &[]u8;
export fn endpointVolumes(): &[]u8;
export fn endpointContainerStats(container_id: &[]u8, out: []u8): &[]u8;
export fn endpointContainerTop(container_id: &[]u8, out: []u8): &[]u8;
export class DockerInfoData {
    id: SmallStr,
    containers: u32,
    containers_running: u32,
    containers_paused: u32,
    containers_stopped: u32,
    images: u32,
    driver: SmallStr,
    memory_limit: bool,
    swap_limit: bool,
    kernel_memory: bool,
    cpu_cfs_period: bool,
    cpu_cfs_quota: bool,
    cpu_shares: bool,
    cpu_set: bool,
    ipv4_forwarding: bool,
    oom_kill_disable: bool,
    ngoroutines: u32,
    ncpu: u32,
    mem_total: u64,
    operating_system: SmallStr,
    os_type: SmallStr,
    architecture: SmallStr,
    server_version: SmallStr,
    name: SmallStr,
    docker_root_dir: MedStr,
}

export class DockerImageData {
    id: SmallStr,
    container: SmallStr,
    comment: MedStr,
    os: SmallStr,
    architecture: SmallStr,
    parent: SmallStr,
    repo_tag: MedStr,
    created: i64,
    size: u64,
    shared_size: i64,
    virtual_size: u64,
}

export class DockerContainerData {
    id: SmallStr,
    name: SmallStr,
    image: MedStr,
    image_id: SmallStr,
    command: MedStr,
    created: i64,
    state: SmallStr,
    status: SmallStr,
    restart_count: u32,
    platform: SmallStr,
}

export class DockerContainerStatsData {
    id: SmallStr,
    mem_usage: u64,
    mem_limit: u64,
    mem_percent: f64,
    cpu_percent: f64,
    pids: u32,
    net_rx: u64,
    net_tx: u64,
    block_read: u64,
    block_write: u64,
}

export class DockerContainerProcessData {
    pid_host: u32,
    ppid: u32,
    user: SmallStr,
    command: MedStr,
}

export class DockerVolumeData {
    name: MedStr,
    driver: SmallStr,
    mountpoint: MedStr,
    created: SmallStr,
    scope: SmallStr,
}

export fn jsonGetString(json: &[]u8, key: &[]u8): &[]u8;
export fn jsonGetU64(json: &[]u8, key: &[]u8): u64;
export fn jsonGetI64(json: &[]u8, key: &[]u8): i64;
export fn jsonGetBool(json: &[]u8, key: &[]u8): bool;
export fn parseDockerInfoJson(json: &[]u8): DockerInfoData;
export fn parseDockerContainersJson(allocator: std.mem.Allocator, json: &[]u8): ![]DockerContainerData;
export fn parseDockerImagesJson(allocator: std.mem.Allocator, json: &[]u8): ![]DockerImageData;
export fn computeDockerCpuPercent(cpu_total: u64, precpu_total: u64, system_cpu: u64, presystem_cpu: u64, online_cpus: u32): f64;
export fn parseDockerContainerStatsJson(id: &[]u8, json: &[]u8): DockerContainerStatsData;
export fn parseDockerVolumesJson(allocator: std.mem.Allocator, json: &[]u8): ![]DockerVolumeData;
export fn dockerAvailable(): bool;
export class DockerContainerInspect {
    id: SmallStr,
    name: SmallStr,
    platform: SmallStr,
    driver: SmallStr,
    restart_count: u32,
    running: bool,
    paused: bool,
    restarting: bool,
    oom_killed: bool,
    pid: u32,
    exit_code: i32,
    started_at: SmallStr,
    finished_at: SmallStr,
    ip_address: SmallStr,
    mac_address: SmallStr,
}

export class DockerNetworkData {
    id: SmallStr,
    name: SmallStr,
    driver: SmallStr,
    scope: SmallStr,
    internal: bool,
    ipv6_enabled: bool,
}

export fn parseDockerContainerInspectJson(json: &[]u8): DockerContainerInspect;
export fn parseDockerTopJson(allocator: std.mem.Allocator, json: &[]u8): ![]DockerContainerProcessData;
export fn normalizeDockerState(raw: &[]u8): &[]u8;
export class InetChecksiteData {
    url: MedStr,
    ok: bool,
    status: u16,
    ms: f64,
}

export class ParsedUrl {
    valid: bool,
    scheme: SmallStr,
    host: SmallStr,
    port: u16,
    path: MedStr,
}

export fn parseUrl(raw_url: &[]u8): ParsedUrl;
export fn parseHttpStatusCode(status_line: &[]u8): u16;
export fn parsePingLatencyMs(ping_output: &[]u8): f64;
export fn evaluateChecksite(url: &[]u8, status_line: &[]u8, elapsed_ms: f64): InetChecksiteData;
export fn sanitizePingHost(host: &[]u8, out: []u8): &[]u8;
export class UserData {
    user: SmallStr,
    tty: SmallStr,
    date: SmallStr,
    time: SmallStr,
    ip: SmallStr,
    command: SmallStr,
}

export fn parseLinuxUtmpBytes(allocator: std.mem.Allocator, raw: &[]u8): ![]UserData;
export fn users(allocator: std.mem.Allocator): ![]UserData;
export fn parseWhoOutput(allocator: std.mem.Allocator, text: &[]u8): ![]UserData;
export fn parseQuserOutput(allocator: std.mem.Allocator, text: &[]u8): ![]UserData;
export class VboxInfoData {
    id: SmallStr,
    name: MedStr,
    running: bool,
    started: SmallStr,
    running_since: i64,
    stopped: bool,
    stopped_since: i64,
    guest_os: SmallStr,
    hardware_uuid: SmallStr,
    memory: u32,
    vram: u32,
    cpus: u32,
    cpu_exep_cap: u32,
    is_default: bool,
}

export fn parseVboxListVms(allocator: std.mem.Allocator, text: &[]u8): ![]VboxInfoData;
export fn parseVboxShowVmInfo(text: &[]u8): VboxInfoData;
export fn vboxInfo(allocator: std.mem.Allocator): ![]VboxInfoData;
export fn version(): &[]u8;
export class StaticData {
    version: &[]u8,
    system: SystemData,
    bios: BiosData,
    baseboard: BaseboardData,
    chassis: ChassisData,
    os: OsData,
    uuid: UuidData,
    versions: VersionsData,
    cpu: CpuData,
    graphics: GraphicsData,
    net: []NetworkInterfacesData,
    mem_layout: []MemLayoutData,
    disk_layout: []DiskLayoutData,
    audio: []AudioData,
    bluetooth: []BluetoothDeviceData,
    usb: []UsbData,
    printer: []PrinterData,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DynamicData {
    time: TimeData,
    cpu_current_speed: CpuCurrentSpeedData,
    temp: CpuTemperatureData,
    current_load: CurrentLoadData,
    mem: MemData,
    battery: BatteryData,
    fs_size: []FsSizeData,
    fs_stats: FsStatsData,
    disks_io: DisksIoData,
    network_stats: []NetworkStatsData,
    network_connections: []NetworkConnectionsData,
    processes: ProcessesData,
    services: []ServicesData,
    users: []UserData,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AllData {
    static_data: StaticData,
    dynamic_data: DynamicData,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn getStaticData(allocator: std.mem.Allocator): !StaticData;
export fn getDynamicData(allocator: std.mem.Allocator, srv: &[]u8, iface: &[]u8): !DynamicData;
export fn getAllData(allocator: std.mem.Allocator, srv: &[]u8, iface: &[]u8): !AllData;
export class ValueSelector {
    want_system: bool,
    want_bios: bool,
    want_baseboard: bool,
    want_chassis: bool,
    want_os: bool,
    want_uuid: bool,
    want_cpu: bool,
    want_mem: bool,
    want_battery: bool,
    want_graphics: bool,
    want_network: bool,
    want_fs: bool,
    want_processes: bool,
    want_users: bool,
    want_time: bool,
}

export fn parseSelectorSpec(spec: &[]u8): ValueSelector;
export fn formatSystemSummary(allocator: std.mem.Allocator, s: StaticData, d: DynamicData): ![]u8;
export class JsonWriter {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): JsonWriter;
    fn deinit(_: auto);
    fn toOwnedSlice(_: auto): ![]u8;
    fn raw(_: auto, s: &[]u8): !void;
    fn writeEscapedString(_: auto, s: &[]u8): !void;
    fn fieldStr(_: auto, key: &[]u8, val: &[]u8, comma: bool): !void;
    fn fieldBool(_: auto, key: &[]u8, val: bool, comma: bool): !void;
    fn fieldU64(_: auto, key: &[]u8, val: u64, comma: bool): !void;
    fn fieldI64(_: auto, key: &[]u8, val: i64, comma: bool): !void;
    fn fieldF64(_: auto, key: &[]u8, val: f64, comma: bool): !void;
}

export fn writeSystemJson(w: &mut JsonWriter, s: SystemData): !void;
export fn systemToJson(allocator: std.mem.Allocator, s: SystemData): ![]u8;
export fn writeBiosJson(w: &mut JsonWriter, b: BiosData): !void;
export fn biosToJson(allocator: std.mem.Allocator, b: BiosData): ![]u8;
export fn writeBaseboardJson(w: &mut JsonWriter, b: BaseboardData): !void;
export fn writeChassisJson(w: &mut JsonWriter, c: ChassisData): !void;
export fn writeCpuCacheJson(w: &mut JsonWriter, c: CpuCacheData): !void;
export fn writeCpuJson(w: &mut JsonWriter, c: CpuData): !void;
export fn cpuToJson(allocator: std.mem.Allocator, c: CpuData): ![]u8;
export fn writeCurrentLoadJson(w: &mut JsonWriter, l: CurrentLoadData): !void;
export fn writeMemJson(w: &mut JsonWriter, m: MemData): !void;
export fn memToJson(allocator: std.mem.Allocator, m: MemData): ![]u8;
export fn writeOsJson(w: &mut JsonWriter, o: OsData): !void;
export fn osToJson(allocator: std.mem.Allocator, o: OsData): ![]u8;
export fn writeTimeJson(w: &mut JsonWriter, t: TimeData): !void;
export fn writeUuidJson(w: &mut JsonWriter, u: UuidData): !void;
export fn writeBatteryJson(w: &mut JsonWriter, b: BatteryData): !void;
export fn writeFsSizeListJson(w: &mut JsonWriter, list: &[]FsSizeData): !void;
export fn writeNetInterfacesListJson(w: &mut JsonWriter, list: &[]NetworkInterfacesData): !void;
export fn writeDockerInfoJson(w: &mut JsonWriter, d: DockerInfoData): !void;
export fn getSelectedJson(allocator: std.mem.Allocator, spec: &[]u8): ![]u8;
export class AppleModelEntry {
    identifier: &[]u8,
    marketing_name: &[]u8,
    family: &[]u8,
    year: u16,
    apple_silicon: bool,
}

export fn lookupAppleModel(identifier: &[]u8): AppleModelEntry?;
export fn parseMacosMemoryLayout(allocator: std.mem.Allocator, text: &[]u8): ![]MemLayoutData;
export fn parseMacosAudioDevices(allocator: std.mem.Allocator, text: &[]u8): ![]AudioData;
export fn parseMacosPrinters(allocator: std.mem.Allocator, text: &[]u8): ![]PrinterData;
export fn parseMacosAirportScan(allocator: std.mem.Allocator, text: &[]u8): ![]WifiNetworkData;
export class AppleModelSpec {
    key: &[]u8,
    name: &[]u8,
    size: &[]u8,
    processor: &[]u8,
    year: &[]u8,
    additional: &[]u8,
}

export fn getAppleModel(key: &[]u8): AppleModelSpec?;
export fn appleModelCount(): usize;
export class PciClassEntry {
    base_class: u8,
    sub_class: u8,
    name: &[]u8,
}

export class PciDeviceEntry {
    vendor_id: u16,
    device_id: u16,
    category: &[]u8,
    name: &[]u8,
}

export fn lookupPciBaseClass(base_class: u8): &[]u8;
export fn lookupPciSubclass(base_class: u8, sub_class: u8): &[]u8;
export fn lookupCommonPciDevice(vendor_id: u16, device_id: u16): PciDeviceEntry?;
export fn parseIwDevLink(iface: &[]u8, text: &[]u8): WifiConnectionData;
export fn parseIwDevScan(allocator: std.mem.Allocator, text: &[]u8): ![]WifiNetworkData;
export fn parseAplayList(allocator: std.mem.Allocator, text: &[]u8): ![]AudioData;
export fn parsePactlShortSinks(allocator: std.mem.Allocator, text: &[]u8): ![]AudioData;
export fn parseUpowerBattery(text: &[]u8): BatteryData;
export fn parseDockerPsTsv(allocator: std.mem.Allocator, text: &[]u8): ![]DockerContainerData;
export fn parseDockerStatsTsv(allocator: std.mem.Allocator, text: &[]u8): ![]DockerContainerStatsData;
export class CpuLoadTracker {
    has_prev: bool,
    prev_total: CpuStatTicks,
    fn init(): CpuLoadTracker;
    fn update(_: auto, current: CpuStatTicks): CurrentLoadCpuData;
}

export class ProcLimitsInfo {
    max_open_files_soft: u64,
    max_open_files_hard: u64,
    max_processes_soft: u64,
    max_processes_hard: u64,
    max_stack_soft: u64,
    max_locked_memory_soft: u64,
}

export fn parseProcLimits(text: &[]u8): ProcLimitsInfo;
export fn parseSystemctlShow(text: &[]u8): ServicesData;
export fn parseWindowsScQuery(text: &[]u8): ServicesData;
export fn parseGlxinfoSummary(text: &[]u8): GraphicsControllerData;
export class EdidTimingMode {
    width: u32,
    height: u32,
    refresh_hz: u32,
}

export fn decodeEdidStandardTimings(raw: &[]u8, out: []EdidTimingMode): usize;
export class DistroReleaseEntry {
    distro: &[]u8,
    release: &[]u8,
    codename: &[]u8,
    lts: bool,
}

export fn lookupDistroRelease(distro: &[]u8, release: &[]u8): DistroReleaseEntry?;
export class TimedatectlInfo {
    timezone: SmallStr,
    ntp_synchronized: bool,
    ntp_service_active: bool,
    rtc_in_local_tz: bool,
}

export fn parseTimedatectl(text: &[]u8): TimedatectlInfo;
export class HostnamectlInfo {
    static_hostname: SmallStr,
    chassis: SmallStr,
    machine_id: SmallStr,
    boot_id: SmallStr,
    virtualization: SmallStr,
    operating_system: MedStr,
    kernel: SmallStr,
    architecture: SmallStr,
}

export fn parseHostnamectl(text: &[]u8): HostnamectlInfo;
export class SmbiosBundle {
    bios: BiosData,
    system: SystemData,
    baseboard: BaseboardData,
    chassis: ChassisData,
}

export fn parseFullDmidecode(text: &[]u8): SmbiosBundle;
export fn parseBsdCpuSysctl(text: &[]u8): CpuData;
export fn parseFreebsdCpuTemp(text: &[]u8): CpuTemperatureData;
export fn parseFreebsdMemSysctl(text: &[]u8): MemData;
export fn applyFreebsdSwapinfo(text: &[]u8, m: &mut MemData);
export fn parseFreebsdAcpiconf(text: &[]u8): BatteryData;
export fn parseOpenbsdApm(text: &[]u8): BatteryData;
export fn parseFreebsdGeomDisks(allocator: std.mem.Allocator, text: &[]u8): ![]DiskLayoutData;
export fn parseBsdNetstatStats(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkStatsData;
export fn parseBsdUname(text: &[]u8): OsData;
export fn parseWindowsBaseboard(text: &[]u8): BaseboardData;
export fn parseWindowsChassis(text: &[]u8): ChassisData;
export fn parseWindowsPhysicalDisks(allocator: std.mem.Allocator, text: &[]u8): ![]DiskLayoutData;
export fn parseWindowsNetAdapters(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkInterfacesData;
export fn parseWindowsTcpConnections(allocator: std.mem.Allocator, text: &[]u8): ![]NetworkConnectionsData;
export fn parseWindowsUsbPnp(allocator: std.mem.Allocator, text: &[]u8): ![]UsbData;
export fn parseWindowsBluetoothPnp(allocator: std.mem.Allocator, text: &[]u8): ![]BluetoothDeviceData;
export enum CloudProvider {
    none,
    aws,
    gcp,
    azure,
    digitalocean,
    hetzner,
    oracle,
    alibaba,
    vultr,
    linode,
    ovh,
    scaleway,
    openstack
}

export enum ContainerRuntime {
    none,
    docker,
    podman,
    containerd,
    kubernetes,
    lxc,
    wsl
}

export class EnvironmentFingerprint {
    is_virtual: bool,
    is_container: bool,
    is_wsl: bool,
    hypervisor: SmallStr,
    cloud: CloudProvider,
    container_runtime: ContainerRuntime,
}

export fn cloudProviderName(c: CloudProvider): &[]u8;
export fn containerRuntimeName(r: ContainerRuntime): &[]u8;
export fn classifyCloudFromDmi(vendor: &[]u8, model: &[]u8, bios_vendor: &[]u8, serial: &[]u8): CloudProvider;
export fn classifyContainerRuntime(cgroup_text: &[]u8, has_dockerenv: bool, has_containerenv: bool): ContainerRuntime;
export fn detectEnvironment(): EnvironmentFingerprint;
export class HwmonTempReading {
    chip: SmallStr,
    label: SmallStr,
    input_c: f64,
    max_c: f64,
    crit_c: f64,
}

export class HwmonFanReading {
    chip: SmallStr,
    label: SmallStr,
    rpm: u32,
}

export class HwmonPowerReading {
    chip: SmallStr,
    label: SmallStr,
    watts: f64,
}

export class HwmonVoltageReading {
    chip: SmallStr,
    label: SmallStr,
    volts: f64,
}

export class HwmonSnapshot {
    temps: []HwmonTempReading,
    fans: []HwmonFanReading,
    powers: []HwmonPowerReading,
    voltages: []HwmonVoltageReading,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn classifyHwmonDriver(driver: &[]u8): &[]u8;
export fn readHwmonSensors(allocator: std.mem.Allocator): !HwmonSnapshot;
export class LoadAvgInfo {
    load_1m: f64,
    load_5m: f64,
    load_15m: f64,
    running_entities: u32,
    total_entities: u32,
    last_pid: u32,
}

export class KernelSysInfo {
    boot_id: SmallStr,
    osrelease: SmallStr,
    hostname: SmallStr,
    pid_max: u64,
    threads_max: u64,
    entropy_avail: u32,
}

export class VmStatSummary {
    pgpgin: u64,
    pgpgout: u64,
    pswpin: u64,
    pswpout: u64,
    pgfault: u64,
    pgmajfault: u64,
    oom_kill: u64,
}

export class ProcStatGlobal {
    context_switches: u64,
    boot_time_epoch: u64,
    processes_created: u64,
    procs_running: u32,
    procs_blocked: u32,
    interrupts_total: u64,
}

export fn parseProcLoadavg(text: &[]u8): LoadAvgInfo;
export fn readLoadAvg(): LoadAvgInfo;
export fn parseProcVmstat(text: &[]u8): VmStatSummary;
export fn readVmStat(): VmStatSummary;
export fn parseProcStatGlobal(text: &[]u8): ProcStatGlobal;
export fn readKernelSysInfo(): KernelSysInfo;
export class RpiRevisionSpec {
    code: &[]u8,
    model: &[]u8,
    revision: &[]u8,
    memory_mb: u32,
    manufacturer: &[]u8,
    processor: &[]u8,
    gpu: &[]u8,
}

export fn lookupRpiRevision(rev_code: &[]u8): RpiRevisionSpec?;
export fn getRpiGpuName(cpuinfo: &[]u8): &[]u8;
