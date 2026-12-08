// Source: npm/systeminformation@5.33.32 (https://github.com/sebhildebrandt/systeminformation, MIT) | Upstream LOC: 20793 -> CP LOC: 17060 (82.0%)
//
// Pure CP port of `systeminformation@5.33.32` — System and OS information library.

export {
    LIB_VERSION,
    Platform,
    currentPlatform,
    isLinux,
    isDarwin,
    isWindows,
    isFreeBSD,
    isOpenBSD,
    isNetBSD,
    isBSD,
    isSunOS,
    platformName,
    currentArchName,
    noop,
    SmallStr,
    MedStr,
    LongStr,
    openReadOnlyFd,
    closeFd,
    pathExists,
    readFileIntoBuf,
    readFileTrimmedBuf,
    readFileAlloc,
    readLinkIntoBuf,
    listDirNamesAlloc,
    freeStringSlice,
    joinPathBuf,
    joinPath3Buf,
    nanoSeconds,
    currentTimeMillis,
    currentTimeSeconds,
    readUptimeSeconds,
    asciiLower,
    asciiUpper,
    isAsciiSpace,
    isAsciiDigit,
    isAsciiHex,
    isAsciiAlpha,
    isAsciiAlnum,
    trimSpaces,
    stripQuotes,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    indexOfIgnoreCase,
    containsIgnoreCase,
    toLowerBuf,
    toUpperBuf,
    toI64,
    toInt,
    toU64,
    toU32,
    toU16,
    toFloat,
    parseHexU64,
    parseHexU32,
    parseHexU16,
    parseHumanSize,
    roundTo,
    mathMinF64,
    mathMaxF64,
    clampF64,
    sanitizeShellString,
    cleanString,
    decodeEscapeSequence,
    getValue,
    countLines,
    KeyValue,
    splitKeyValue,
    parseCsvLine,
    parseIniValue,
    ColumnSpan,
    detectColumns,
    extractColumn,
    splitWhitespace,
    ParsedDateTime,
    parseDateTime,
    formatIsoDate,
    formatIsoDateTime,
    isWsl,
    isContainer,
    isRaspberryCpuInfo,
    isRaspberry,
    RpiInfo,
    decodeRpiRevision,
    normalizeDmiValue,
    formatBytes,
} from "./util.cp";

export {
    IdNameEntry,
    StrPair,
    LegacyRpiEntry,
    CHASSIS_TYPES,
    lookupChassisType,
    MACOS_CODENAMES,
    lookupMacosCodename,
    DISTRO_LOGOS,
    lookupDistroLogo,
    WINDOWS_CODEPAGES,
    lookupWindowsCodepage,
    PCI_VENDORS,
    lookupPciVendor,
    USB_VENDORS,
    lookupUsbVendor,
    lookupUsbClassName,
    VM_SIGNATURES,
    detectVirtualHost,
    LEGACY_RPI_REVISIONS,
    lookupLegacyRpi,
    lookupMemoryFormFactor,
    lookupMemoryType,
    lookupWinMemoryType,
} from "./util_tables.cp";

export {
    plistGetValue,
    plistGetBool,
    plistGetI64,
    semverCompare,
    sanitizeContainerId,
    sanitizeImageId,
    sanitizeDriveLetter,
    isProtoKey,
    hex2bin,
    SplitNumberParts,
    splitByNumber,
    grepLines,
    parseTime12h,
} from "./util_plist.cp";

export {
    SystemData,
    BiosData,
    BaseboardData,
    ChassisData,
    system,
    applyRpiFromCpuInfo,
    detectSystemVirtual,
    bios,
    baseboard,
    chassis,
    parseDmidecodeSystem,
    parseDmidecodeBios,
    parseDmidecodeBaseboard,
    parseDmidecodeChassis,
    parseMacosHardware,
    parseWindowsSystem,
    parseWindowsBios,
} from "./system.cp";

export {
    CpuCacheData,
    CpuData,
    CpuCurrentSpeedData,
    CpuTemperatureData,
    CpuStatTicks,
    CurrentLoadCpuData,
    CurrentLoadData,
    normalizeCpuManufacturer,
    parseSpeedFromBrand,
    parseLinuxCpuInfo,
    cpuCache,
    cpu,
    cpuFlags,
    cpuCurrentSpeed,
    cpuTemperature,
    parseProcStatLine,
    computeCpuLoadFromTicks,
    diffCpuTicks,
    parseProcStatLoad,
    currentLoad,
    fullLoad,
    parseMacosCpuSysctl,
} from "./cpu.cp";

export {
    CpuArchEntry,
    INTEL_MICROARCHS,
    AMD_MICROARCHS,
    ArmPartEntry,
    ARM_CPU_PARTS,
    lookupIntelMicroarch,
    lookupAmdMicroarch,
    lookupArmCpuPart,
    CpuFeatureSummary,
    decodeCpuFlags,
    parseLscpuOutput,
    parseLmSensorsOutput,
    parseWindowsCpu,
} from "./cpu_tables.cp";

export {
    AmdFreqEntry,
    CpuSocketEntry,
    AMD_BASE_FREQUENCIES,
    CPU_SOCKET_TYPES,
    getAmdSpeed,
    lookupCpuSocketById,
} from "./amd_cpu_db.cp";

export {
    MemData,
    MemLayoutData,
    parseLinuxMeminfo,
    mem,
    parseMacosVmStat,
    parseWindowsMem,
    parseDmidecodeMemLayout,
    parseWindowsMemLayout,
    memLayout,
} from "./memory.cp";

export {
    OsData,
    UuidData,
    VersionsData,
    TimeData,
    UnameInfo,
    readUname,
    parseOsRelease,
    parseMacosSwVers,
    parseWindowsOsInfo,
    osInfo,
    uuid,
    versions,
    parseVersionString,
    shell,
    time,
} from "./osinfo.cp";

export {
    WindowsBuildEntry,
    WINDOWS_BUILDS,
    lookupWindowsBuild,
    parseLsbRelease,
    parseRedhatRelease,
    parseSimpleDistroVersion,
    KernelVersionInfo,
    parseProcVersion,
    getKernelBootParam,
    applyToolVersion,
} from "./osinfo_parsers.cp";

export {
    FsSizeData,
    FsOpenFilesData,
    BlockDevicesData,
    FsStatsData,
    DisksIoData,
    DiskLayoutData,
    MountEntry,
    parseLinuxFileNr,
    fsOpenFiles,
    parseProcMounts,
    parseDfOutput,
    fsSize,
    DiskStatRow,
    isWholeDiskName,
    parseDiskStatLine,
    parseProcDiskStatsFs,
    parseProcDiskStatsIo,
    fsStats,
    disksIO,
    blockDevices,
    diskLayout,
    parseSmartctlInfo,
} from "./filesystem.cp";

export {
    parseLsblkPairs,
    BlkidEntry,
    parseBlkidOutput,
    MdRaidArray,
    parseProcMdstat,
    ZpoolInfo,
    parseZpoolList,
    parseMacosDiskutilInfo,
    parseWindowsVolumes,
} from "./filesystem_parsers.cp";

export {
    computeFsStatsRates,
    computeDisksIoRates,
    FstabEntry,
    parseFstab,
    NvmeSmartLog,
    parseNvmeSmartLog,
    PartitionInfo,
    parsePartedMachine,
    LvmVolumeInfo,
    parseLvsOutput,
    IostatDeviceRow,
    parseIostatDx,
} from "./filesystem_ext.cp";

export {
    NetworkInterfacesData,
    NetworkStatsData,
    NetworkConnectionsData,
    decodeProcHexIpv4,
    decodeProcHexIpv6,
    decodeLinuxTcpState,
    cidrToIpv4Mask,
    isVirtualInterfaceName,
    DefaultRouteInfo,
    parseProcNetRoute,
    networkInterfaceDefault,
    networkGatewayDefault,
    networkInterfaces,
    parseProcNetDev,
    networkStats,
    parseProcNetSockets,
    networkConnections,
} from "./network.cp";

export {
    Ipv4Addr,
    parseIpv4,
    ipv4NetworkAddress,
    OuiEntry,
    MAC_OUI_VENDORS,
    lookupMacVendor,
    parseIpAddrOneline,
    EthtoolInfo,
    parseEthtoolOutput,
    parseIfconfigOutput,
    parseSsOutput,
} from "./network_parsers.cp";

export {
    Ipv6Addr,
    parseIpv6,
    formatIpv6Full,
    ArpEntry,
    parseProcNetArp,
    readArpTable,
    DnsConfig,
    parseResolvConf,
    readDnsConfig,
    parseWindowsIpconfig,
    computeNetworkRates,
} from "./network_ext.cp";

export {
    ProcessesProcessData,
    ProcessesData,
    ProcessLoadData,
    ServicesData,
    normalizeProcState,
    parseProcPidStat,
    applyProcCmdline,
    applyProcStatus,
    processes,
    processLoad,
    services,
    parseSystemctlServices,
    parsePsOutput,
} from "./processes.cp";

export {
    ProcIoStats,
    parseProcPidIo,
    ProcStatmInfo,
    parseProcPidStatm,
    extractContainerIdFromCgroup,
    parseLaunchctlList,
    parseSysvServiceStatus,
    parseWindowsTasklistCsv,
    findChildPids,
    sumProcessRssByName,
} from "./processes_parsers.cp";

export {
    GraphicsControllerData,
    GraphicsDisplayData,
    GraphicsData,
    EdidInfo,
    parseEdid,
    lookupMonitorVendor,
    graphics,
    parseLspciGraphics,
    parseWindowsVideoController,
} from "./graphics.cp";

export {
    PciGpuEntry,
    PCI_GPU_DEVICES,
    lookupPciGpu,
    parseNvidiaSmiCsv,
    parseXrandrOutput,
    parseMacosDisplaysController,
} from "./graphics_tables.cp";

export {
    lookupVideoOutputType,
    getGpuVendorFromModel,
    getGpuVendorFromId,
    getMetalVersion,
    parseNvidiaSmiXmlGpu,
} from "./graphics_ext.cp";

export {
    PnpMonitorVendor,
    DisplayPreset,
    PNP_MONITOR_VENDORS,
    lookupPnpMonitorVendor,
    DISPLAY_PRESETS,
    lookupDisplayPreset,
    computeDisplayDiagonalInches,
    computeDisplayPpi,
} from "./edid_pnp_db.cp";

export {
    BatteryData,
    battery,
    parseMacosBattery,
    parseWindowsBattery,
} from "./battery.cp";

export {
    AudioData,
    inferAudioManufacturer,
    parseProcAsoundCards,
    audio,
    parseWindowsAudio,
} from "./audio.cp";

export {
    BluetoothVendorEntry,
    BLUETOOTH_VENDORS,
    bluetoothVendorCount,
    lookupBluetoothVendor,
    lookupBluetoothVendorHex,
} from "./bluetoothVendors.cp";

export {
    BluetoothDeviceData,
    bluetoothDevices,
    parseBluetoothctlInfo,
    parseMacosBluetoothDevice,
} from "./bluetooth.cp";

export {
    UsbData,
    usb,
    parseLsusbOutput,
} from "./usb.cp";

export {
    UsbDeviceEntry,
    COMMON_USB_DEVICES,
    lookupCommonUsbDevice,
    decodeUsbSpeedSpec,
    computePcieBandwidthGBps,
    parsePcieGenFromSpeed,
} from "./usb_pci_db.cp";

export {
    PrinterData,
    parseCupsPrintersConf,
    parseLpstatOutput,
    parseWindowsPrinters,
    printer,
} from "./printer.cp";

export {
    WifiNetworkData,
    WifiInterfaceData,
    WifiConnectionData,
    wifiFrequencyToChannel,
    wifiChannelToFrequency,
    wifiDbmToQuality,
    wifiQualityToDbm,
    parseProcNetWireless,
    wifiInterfaces,
    wifiConnections,
    wifiNetworks,
    parseNmcliWifi,
    parseNetshWifiConnection,
} from "./wifi.cp";

export {
    DEFAULT_DOCKER_SOCKET,
    DockerHttpResponse,
    DockerSocket,
    buildDockerHttpGet,
    decodeChunkedBody,
    parseDockerHttpResponse,
    endpointInfo,
    endpointImages,
    endpointContainers,
    endpointVolumes,
    endpointContainerStats,
    endpointContainerTop,
} from "./dockerSocket.cp";

export {
    DockerInfoData,
    DockerImageData,
    DockerContainerData,
    DockerContainerStatsData,
    DockerContainerProcessData,
    DockerVolumeData,
    jsonGetString,
    jsonGetU64,
    jsonGetI64,
    jsonGetBool,
    parseDockerInfoJson,
    parseDockerContainersJson,
    parseDockerImagesJson,
    computeDockerCpuPercent,
    parseDockerContainerStatsJson,
    parseDockerVolumesJson,
    dockerAvailable,
} from "./docker.cp";

export {
    DockerContainerInspect,
    DockerNetworkData,
    parseDockerContainerInspectJson,
    parseDockerTopJson,
    normalizeDockerState,
} from "./docker_ext.cp";

export {
    InetChecksiteData,
    ParsedUrl,
    parseUrl,
    parseHttpStatusCode,
    parsePingLatencyMs,
    evaluateChecksite,
    sanitizePingHost,
} from "./internet.cp";

export {
    UserData,
    parseLinuxUtmpBytes,
    users,
    parseWhoOutput,
    parseQuserOutput,
} from "./users.cp";

export {
    VboxInfoData,
    parseVboxListVms,
    parseVboxShowVmInfo,
    vboxInfo,
} from "./virtualbox.cp";

export {
    version,
    StaticData,
    DynamicData,
    AllData,
    getStaticData,
    getDynamicData,
    getAllData,
    ValueSelector,
    parseSelectorSpec,
    formatSystemSummary,
} from "./cli.cp";

export {
    JsonWriter,
    writeSystemJson,
    systemToJson,
    writeBiosJson,
    biosToJson,
    writeBaseboardJson,
    writeChassisJson,
    writeCpuCacheJson,
    writeCpuJson,
    cpuToJson,
    writeCurrentLoadJson,
    writeMemJson,
    memToJson,
    writeOsJson,
    osToJson,
    writeTimeJson,
    writeUuidJson,
    writeBatteryJson,
    writeFsSizeListJson,
    writeNetInterfacesListJson,
    writeDockerInfoJson,
    getSelectedJson,
} from "./json_format.cp";

export {
    AppleModelEntry,
    APPLE_MODELS,
    lookupAppleModel,
    parseMacosMemoryLayout,
    parseMacosAudioDevices,
    parseMacosPrinters,
    parseMacosAirportScan,
} from "./apple_models.cp";

export {
    AppleModelSpec,
    APPLE_MODEL_IDS,
    getAppleModel,
    appleModelCount,
} from "./apple_models_db.cp";

export {
    PciClassEntry,
    PciDeviceEntry,
    lookupPciBaseClass,
    PCI_SUBCLASSES,
    lookupPciSubclass,
    COMMON_PCI_DEVICES,
    lookupCommonPciDevice,
} from "./pci_ids.cp";

export {
    parseIwDevLink,
    parseIwDevScan,
    parseAplayList,
    parsePactlShortSinks,
    parseUpowerBattery,
    parseDockerPsTsv,
    parseDockerStatsTsv,
} from "./hardware_parsers.cp";

export {
    CpuLoadTracker,
    ProcLimitsInfo,
    parseProcLimits,
    parseSystemctlShow,
    parseWindowsScQuery,
    parseGlxinfoSummary,
    EdidTimingMode,
    decodeEdidStandardTimings,
} from "./telemetry_ext.cp";

export {
    DistroReleaseEntry,
    DISTRO_RELEASES,
    lookupDistroRelease,
    TimedatectlInfo,
    parseTimedatectl,
    HostnamectlInfo,
    parseHostnamectl,
    SmbiosBundle,
    parseFullDmidecode,
} from "./distro_db.cp";

export {
    parseBsdCpuSysctl,
    parseFreebsdCpuTemp,
    parseFreebsdMemSysctl,
    applyFreebsdSwapinfo,
    parseFreebsdAcpiconf,
    parseOpenbsdApm,
    parseFreebsdGeomDisks,
    parseBsdNetstatStats,
    parseBsdUname,
} from "./bsd_parsers.cp";

export {
    parseWindowsBaseboard,
    parseWindowsChassis,
    parseWindowsPhysicalDisks,
    parseWindowsNetAdapters,
    parseWindowsTcpConnections,
    parseWindowsUsbPnp,
    parseWindowsBluetoothPnp,
} from "./windows_parsers.cp";

export {
    CloudProvider,
    ContainerRuntime,
    EnvironmentFingerprint,
    cloudProviderName,
    containerRuntimeName,
    classifyCloudFromDmi,
    classifyContainerRuntime,
    detectEnvironment,
} from "./cloud_detect.cp";

export {
    HwmonTempReading,
    HwmonFanReading,
    HwmonPowerReading,
    HwmonVoltageReading,
    HwmonSnapshot,
    classifyHwmonDriver,
    readHwmonSensors,
} from "./sensors_hwmon.cp";

export {
    LoadAvgInfo,
    KernelSysInfo,
    VmStatSummary,
    ProcStatGlobal,
    parseProcLoadavg,
    readLoadAvg,
    parseProcVmstat,
    readVmStat,
    parseProcStatGlobal,
    readKernelSysInfo,
} from "./system_ext.cp";

export {
    RpiRevisionSpec,
    RPI_REVISIONS,
    lookupRpiRevision,
    getRpiGpuName,
} from "./rpi_db.cp";
