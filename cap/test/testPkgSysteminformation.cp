// cap/test/testPkgSysteminformation.cp — Comprehensive unit & live Linux integration tests for `systeminformation`
const std = @import("std");
import { expect } from "cap:test";
import {
    version,
    isLinux,
    toInt,
    toU64,
    toFloat,
    parseHumanSize,
    sanitizeShellString,
    cleanString,
    decodeEscapeSequence,
    parseCsvLine,
    parseIniValue,
    parseDateTime,
    formatIsoDate,
    decodeRpiRevision,
    formatBytes,
    plistGetValue,
    plistGetBool,
    semverCompare,
    sanitizeContainerId,
    sanitizeDriveLetter,
    isProtoKey,
    hex2bin,
    parseTime12h,
    system,
    bios,
    baseboard,
    chassis,
    parseDmidecodeSystem,
    parseDmidecodeBios,
    parseDmidecodeBaseboard,
    parseDmidecodeChassis,
    parseMacosHardware,
    parseWindowsSystem,
    parseFullDmidecode,
    cpu,
    cpuFlags,
    cpuCurrentSpeed,
    currentLoad,
    parseLinuxCpuInfo,
    parseProcStatLine,
    computeCpuLoadFromTicks,
    diffCpuTicks,
    parseMacosCpuSysctl,
    lookupIntelMicroarch,
    lookupAmdMicroarch,
    lookupArmCpuPart,
    decodeCpuFlags,
    parseLscpuOutput,
    parseLmSensorsOutput,
    parseWindowsCpu,
    getAmdSpeed,
    lookupCpuSocketById,
    CpuLoadTracker,
    mem,
    parseLinuxMeminfo,
    parseMacosVmStat,
    parseWindowsMem,
    parseDmidecodeMemLayout,
    osInfo,
    uuid,
    time,
    parseOsRelease,
    parseMacosSwVers,
    parseWindowsOsInfo,
    parseVersionString,
    lookupWindowsBuild,
    parseProcVersion,
    getKernelBootParam,
    applyToolVersion,
    VersionsData,
    lookupDistroRelease,
    fsOpenFiles,
    fsSize,
    fsStats,
    disksIO,
    parseLinuxFileNr,
    parseDfOutput,
    parseProcDiskStatsFs,
    parseProcDiskStatsIo,
    parseLsblkPairs,
    parseBlkidOutput,
    parseProcMdstat,
    parseNvmeSmartLog,
    parsePartedMachine,
    parseFstab,
    computeFsStatsRates,
    computeDisksIoRates,
    networkInterfaces,
    networkStats,
    networkConnections,
    decodeProcHexIpv4,
    decodeLinuxTcpState,
    cidrToIpv4Mask,
    parseProcNetRoute,
    parseProcNetDev,
    parseProcNetSockets,
    parseIpv4,
    parseIpv6,
    formatIpv6Full,
    lookupMacVendor,
    parseIpAddrOneline,
    parseEthtoolOutput,
    parseIfconfigOutput,
    parseSsOutput,
    parseResolvConf,
    computeNetworkRates,
    processes,
    parseProcPidStat,
    parseProcPidIo,
    parseProcPidStatm,
    extractContainerIdFromCgroup,
    parseSystemctlServices,
    parsePsOutput,
    parseLaunchctlList,
    parseSysvServiceStatus,
    parseWindowsTasklistCsv,
    parseProcLimits,
    parseEdid,
    lookupPnpMonitorVendor,
    lookupPciGpu,
    parseNvidiaSmiCsv,
    parseNvidiaSmiXmlGpu,
    parseXrandrOutput,
    getGpuVendorFromModel,
    getMetalVersion,
    computeDisplayPpi,
    parseMacosBattery,
    parseWindowsBattery,
    parseUpowerBattery,
    parseFreebsdAcpiconf,
    parseProcAsoundCards,
    parseAplayList,
    parsePactlShortSinks,
    bluetoothVendorCount,
    lookupBluetoothVendor,
    lookupBluetoothVendorHex,
    parseBluetoothctlInfo,
    parseLsusbOutput,
    lookupCommonUsbDevice,
    decodeUsbSpeedSpec,
    computePcieBandwidthGBps,
    parseCupsPrintersConf,
    parseLpstatOutput,
    wifiFrequencyToChannel,
    wifiChannelToFrequency,
    wifiDbmToQuality,
    parseProcNetWireless,
    parseNmcliWifi,
    parseIwDevLink,
    parseNetshWifiConnection,
    buildDockerHttpGet,
    decodeChunkedBody,
    parseDockerHttpResponse,
    parseDockerInfoJson,
    parseDockerContainersJson,
    parseDockerImagesJson,
    computeDockerCpuPercent,
    parseDockerContainerStatsJson,
    parseDockerVolumesJson,
    parseDockerTopJson,
    parseDockerContainerInspectJson,
    parseUrl,
    parseHttpStatusCode,
    parsePingLatencyMs,
    evaluateChecksite,
    parseWhoOutput,
    parseQuserOutput,
    parseVboxListVms,
    parseVboxShowVmInfo,
    getStaticData,
    getDynamicData,
    formatSystemSummary,
    getSelectedJson,
    getAppleModel,
    appleModelCount,
    lookupRpiRevision,
    classifyCloudFromDmi,
    cloudProviderName,
    classifyHwmonDriver,
    readLoadAvg,
    readKernelSysInfo,
    readVmStat,
    parseBsdCpuSysctl,
    parseFreebsdMemSysctl,
    parseWindowsPhysicalDisks,
    parseWindowsNetAdapters,
} from "systeminformation";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Version, utilities, sanitizers, plist, semver
    {
        expect(std.mem.eql(u8, version(), "5.33.32"));
        expect(toInt("  -42px") == -42);
        expect(toU64("16384 kB", 0) == 16384);
        expect(toFloat("3.14 GHz", 0.0) > 3.13 and toFloat("3.14 GHz", 0.0) < 3.15);
        expect(parseHumanSize("16 GiB") == 16 * 1024 * 1024 * 1024);
        expect(parseHumanSize("512 MB") == 512 * 1000 * 1000);

        let sbuf: [64]u8 = undefined;
        expect(std.mem.eql(u8, sanitizeShellString("eth0; rm -rf /", true, &sbuf), "eth0rm-rf"));
        expect(std.mem.eql(u8, cleanString("  hello\t\t  world \n", &sbuf), "hello world"));
        expect(std.mem.eql(u8, decodeEscapeSequence("/mnt/my\\040drive", &sbuf), "/mnt/my drive"));

        let cols: [4][]const u8 = undefined;
        const nc = parseCsvLine("\"alpha,beta\",42,\"gamma\"", ',', &cols);
        expect(nc == 3);
        expect(std.mem.eql(u8, cols[0], "alpha,beta"));
        expect(std.mem.eql(u8, cols[1], "42"));

        const ini_val = parseIniValue("[server]\nhost = \"127.0.0.1\"\nport = 8080\n", "server", "host");
        expect(std.mem.eql(u8, ini_val, "127.0.0.1"));

        const dt = parseDateTime("20250412153000.000000+000");
        expect(dt.valid and dt.year == 2025 and dt.month == 4 and dt.day == 12);
        let dbuf: [16]u8 = undefined;
        expect(std.mem.eql(u8, formatIsoDate(dt, &dbuf), "2025-04-12"));

        expect(semverCompare("5.33.32", "5.33.10") == 1);
        expect(semverCompare("v5.33.32", "5.33.32") == 0);
        expect(semverCompare("4.9.0", "5.0.0") == -1);
        expect(sanitizeDriveLetter("c:\\windows") == 'C');
        expect(isProtoKey("__proto__") and !isProtoKey("hostname"));
        expect(std.mem.eql(u8, hex2bin("0xA5", &sbuf), "10100101"));
        expect(std.mem.eql(u8, parseTime12h("2:35:10 PM", &sbuf), "14:35:10"));

        const plist = "<plist><dict><key>ProductVersion</key><string>15.3</string><key>Enabled</key><true/></dict></plist>";
        expect(std.mem.eql(u8, plistGetValue(plist, "ProductVersion"), "15.3"));
        expect(plistGetBool(plist, "Enabled"));

        let fbuf: [32]u8 = undefined;
        expect(std.mem.eql(u8, formatBytes(1024 * 1024, &fbuf), "1.00 MiB"));
        expect(std.mem.eql(u8, sanitizeContainerId("abc123;rm", &sbuf), "abc123rm"));
    }

    // 2. Live Linux system collectors (osInfo, time, mem, cpu, load, fs, network, processes, JSON)
    {
        const os_d = osInfo();
        expect(os_d.platform.eql("linux"));
        expect(!os_d.kernel.isEmpty());
        expect(!os_d.hostname.isEmpty());

        const t_d = time();
        expect(t_d.current > 1_600_000_000_000);
        expect(t_d.uptime >= 0.0);

        const m_d = mem();
        expect(m_d.total > 0);
        expect(m_d.used <= m_d.total);
        expect(m_d.available <= m_d.total);

        const c_d = cpu(allocator);
        expect(c_d.cores >= 1);
        expect(c_d.physical_cores >= 1);
        const flags = cpuFlags(allocator);
        expect(!flags.isEmpty());

        const ld = currentLoad(allocator);
        expect(ld.cpu_count >= 1);
        expect(ld.current_load >= 0.0 and ld.current_load <= 100.0);

        const fof = fsOpenFiles();
        expect(fof.max > 0);

        const fss = fsSize(allocator)?;
        defer allocator.free(fss);
        expect(fss.len > 0);

        const nets = networkInterfaces(allocator)?;
        defer allocator.free(nets);
        expect(nets.len > 0);
        let saw_lo = false;
        for (n of nets) {
            if (n.iface.eql("lo") and n.internal) saw_lo = true;
        }
        expect(saw_lo);

        const nstats = networkStats(allocator, "")?;
        defer allocator.free(nstats);
        expect(nstats.len > 0);

        let procs = processes(allocator)?;
        defer procs.deinit(allocator);
        expect(procs.all > 0 and procs.list.len > 0);

        const la = readLoadAvg();
        expect(la.total_entities > 0);
        const ksys = readKernelSysInfo();
        expect(!ksys.osrelease.isEmpty());
        const vm = readVmStat();
        expect(vm.pgfault > 0);

        let st_data = getStaticData(allocator)?;
        defer st_data.deinit(allocator);
        let dyn_data = getDynamicData(allocator, "", "")?;
        defer dyn_data.deinit(allocator);

        const summary = formatSystemSummary(allocator, st_data, dyn_data)?;
        defer allocator.free(summary);
        expect(std.mem.indexOf(u8, summary, "systeminformation v5.33.32") != null);

        const json = getSelectedJson(allocator, "os, cpu, mem, time")?;
        defer allocator.free(json);
        expect(std.mem.indexOf(u8, json, "\"os\":") != null);
        expect(std.mem.indexOf(u8, json, "\"cpu\":") != null);
        expect(std.mem.indexOf(u8, json, "\"mem\":") != null);
        expect(std.mem.indexOf(u8, json, "\"time\":") != null);
    }

    // 3. System / DMI / Apple / RPi / Cloud parsers
    {
        const dmi_dump =
            "Handle 0x0000, DMI type 0, 26 bytes\nBIOS Information\n\tVendor: American Megatrends Inc.\n\tVersion: 2.10\n\tRelease Date: 03/15/2024\n" ++
            "Handle 0x0001, DMI type 1, 27 bytes\nSystem Information\n\tManufacturer: QEMU\n\tProduct Name: Standard PC (Q35)\n\tUUID: 1234-5678\n" ++
            "Handle 0x0002, DMI type 2, 15 bytes\nBase Board Information\n\tManufacturer: ASUS\n\tProduct Name: ROG STRIX\n\tNumber Of Devices: 4\n\tMaximum Capacity: 128 GB\n" ++
            "Handle 0x0003, DMI type 3, 22 bytes\nChassis Information\n\tManufacturer: Fractal\n\tType: Tower\n";
        const bundle = parseFullDmidecode(dmi_dump);
        expect(bundle.bios.vendor.eql("American Megatrends Inc."));
        expect(bundle.bios.release_date.eql("2024-03-15"));
        expect(bundle.system.virtual and bundle.system.virtual_host.eql("QEMU/KVM"));
        expect(bundle.baseboard.mem_slots == 4);
        expect(bundle.chassis.chassis_type.eql("Tower"));

        const mac = parseMacosHardware("Model Name: MacBook Pro\nModel Identifier: Mac16,1\nSerial Number (system): C02XYZ\nHardware UUID: AAA-BBB\n");
        expect(mac.manufacturer.eql("Apple Inc.") and mac.model.eql("Mac16,1"));

        expect(appleModelCount() >= 150);
        const am = getAppleModel("MacBookPro18,1") orelse return error.TestFailed;
        expect(std.mem.eql(u8, am.name, "MacBook Pro"));

        const rpi = lookupRpiRevision("d04170") orelse return error.TestFailed;
        expect(rpi.memory_mb == 8192 and std.mem.eql(u8, rpi.processor, "BCM2712"));
        const rpi_dec = decodeRpiRevision("d04170");
        expect(rpi_dec.valid and rpi_dec.memory_mb == 8192);

        const cp = classifyCloudFromDmi("Amazon EC2", "c7g.xlarge", "", "ec2-12345");
        expect(std.mem.eql(u8, cloudProviderName(cp), "AWS"));
    }

    // 4. CPU tables, AMD speeds, load tracker, lm-sensors, BSD/Windows CPU
    {
        expect(getAmdSpeed("AMD Ryzen 9 7950X 16-Core Processor") > 4.0);
        expect(std.mem.eql(u8, lookupCpuSocketById(63), "AM4"));
        const intel_arch = lookupIntelMicroarch(6, 183) orelse return error.TestFailed;
        expect(std.mem.eql(u8, intel_arch.socket, "LGA1700"));
        const amd_arch = lookupAmdMicroarch(25, 97) orelse return error.TestFailed;
        expect(std.mem.eql(u8, amd_arch.socket, "AM5"));
        expect(std.mem.eql(u8, lookupArmCpuPart(0x41, 0xd49), "ARM Neoverse N2"));

        const feats = decodeCpuFlags("sse sse2 avx avx2 aes vmx");
        expect(feats.avx2 and feats.aes and feats.vmx and feats.flag_count == 6);

        let tracker = CpuLoadTracker.init();
        const t1 = parseProcStatLine("cpu 100 0 50 850 0 0 0 0") orelse return error.TestFailed;
        const t2 = parseProcStatLine("cpu 150 0 100 950 0 0 0 0") orelse return error.TestFailed;
        * = tracker.update(t1);
        const delta_load = tracker.update(t2);
        expect(delta_load.load > 49.0 and delta_load.load < 51.0);

        const temps = parseLmSensorsOutput("Package id 0:  +52.0°C\nCore 0:        +48.0°C\nCore 1:        +50.0°C\n");
        expect(temps.main == 52.0 and temps.core_count == 2);

        const bsd_cpu = parseBsdCpuSysctl("hw.model: AMD EPYC 7763\nhw.ncpu: 64\nhw.clockrate: 2450\n");
        expect(bsd_cpu.cores == 64 and bsd_cpu.speed > 2.4);
    }

    // 5. Memory, OS, Filesystem, Network, Processes parsers
    {
        const m_lin = parseLinuxMeminfo("MemTotal: 16384000 kB\nMemFree: 4096000 kB\nMemAvailable: 10240000 kB\nBuffers: 512000 kB\nCached: 4096000 kB\nSlab: 512000 kB\nSReclaimable: 256000 kB\nSwapTotal: 2048000 kB\nSwapFree: 1024000 kB\n");
        expect(m_lin.total == 16384000 * 1024 and m_lin.swapused == 1024000 * 1024);

        const m_mac = parseMacosVmStat("Pages free: 1000.\nPages active: 2000.\nPages wired down: 500.\n", 64 * 1024 * 1024, 4096);
        expect(m_mac.free == 1000 * 4096 and m_mac.active == 2500 * 4096);

        const m_bsd = parseFreebsdMemSysctl("hw.physmem: 8589934592\nhw.pagesize: 4096\nvm.stats.vm.v_free_count: 100000\n");
        expect(m_bsd.total == 8589934592 and m_bsd.free == 100000 * 4096);

        const wb = lookupWindowsBuild(26100) orelse return error.TestFailed;
        expect(std.mem.eql(u8, wb.release, "24H2"));
        const dr = lookupDistroRelease("ubuntu", "24.04") orelse return error.TestFailed;
        expect(dr.lts and std.mem.eql(u8, dr.codename, "Noble Numbat"));

        let vers = VersionsData{};
        applyToolVersion(&vers, "git", "git version 2.45.2");
        expect(vers.git.eql("2.45.2"));

        const fnr = parseLinuxFileNr("1280\t0\t1048576");
        expect(fnr.allocated == 1280 and fnr.max == 1048576);

        const df_list = parseDfOutput(allocator, "Filesystem Type 1024-blocks Used Available Capacity Mounted on\n/dev/nvme0n1p2 ext4 100000 40000 60000 40% /\n")?;
        defer allocator.free(df_list);
        expect(df_list.len == 1 and df_list[0].mount.eql("/") and df_list[0].use_pct == 40.0);

        const md_list = parseProcMdstat(allocator, "md0 : active raid1 sda1[0] sdb1[1]\n      1048576 blocks [2/2] [UU]\n")?;
        defer allocator.free(md_list);
        expect(md_list.len == 1 and !md_list[0].degraded);

        const nvme = parseNvmeSmartLog("temperature : 38 C\navailable_spare : 100%\npercentage_used : 3%\npower_on_hours : 1,234\n");
        expect(nvme.temperature_c == 38.0 and nvme.power_on_hours == 1234);

        let ip4_buf: [32]u8 = undefined;
        expect(std.mem.eql(u8, decodeProcHexIpv4("0100007F", &ip4_buf), "127.0.0.1"));
        expect(std.mem.eql(u8, decodeLinuxTcpState("0A"), "LISTEN"));
        expect(std.mem.eql(u8, cidrToIpv4Mask(24, &ip4_buf), "255.255.255.0"));

        const v4 = parseIpv4("192.168.1.42");
        expect(v4.valid and v4.isPrivate() and !v4.isLoopback());
        const v6 = parseIpv6("fe80::1%eth0");
        expect(v6.valid and v6.isLinkLocal());
        expect(std.mem.eql(u8, lookupMacVendor("52:54:00:12:34:56"), "QEMU/KVM"));

        const dns = parseResolvConf("nameserver 1.1.1.1\nnameserver 8.8.8.8\nsearch corp.local\n");
        expect(dns.nameserver_count == 2 and dns.nameservers[0].eql("1.1.1.1"));

        const pstat = parseProcPidStat("1234 (nginx) S 1 1234 1234 0 -1 4194304 0 0 0 0 10 5 0 0 20 0 4 0 100 1048576 256") orelse return error.TestFailed;
        expect(pstat.pid == 1234 and pstat.name.eql("nginx") and pstat.threads == 4);
        const pio = parseProcPidIo("rchar: 5000\nwchar: 2000\nread_bytes: 4096\nwrite_bytes: 0\n");
        expect(pio.rchar == 5000 and pio.read_bytes == 4096);
    }

    // 6. Graphics, EDID binary parser, Bluetooth SIG table, USB, Printer, Wi-Fi, Docker, Internet, Users, VBox
    {
        // Construct a valid 128-byte EDID v1.4 block for Dell 1920x1080@60Hz
        let edid_raw: [128]u8 = std.mem.zeroes([128]u8);
        edid_raw[1] = 0xff;
        edid_raw[2] = 0xff;
        edid_raw[3] = 0xff;
        edid_raw[4] = 0xff;
        edid_raw[5] = 0xff;
        edid_raw[6] = 0xff;
        // PnP ID "DEL" -> D=4, E=5, L=12 => (4<<10)|(5<<5)|12 = 0x10ac
        edid_raw[8] = 0x10;
        edid_raw[9] = 0xac;
        edid_raw[17] = 34; // 1990 + 34 = 2024
        edid_raw[18] = 1;
        edid_raw[19] = 4;
        edid_raw[21] = 60; // 60 cm
        edid_raw[22] = 34; // 34 cm
        // Detailed timing #1 at offset 54: 1920x1080 @ 60Hz (pixel clock 148.5 MHz = 14850 * 10kHz)
        edid_raw[54] = 0x02;
        edid_raw[55] = 0x3a;
        edid_raw[56] = 0x80; // h_active low = 0x80 (1920 = 0x780)
        edid_raw[57] = 0x18; // h_blank low = 0x18 (280 = 0x118)
        edid_raw[58] = 0x71; // h_active high=7, h_blank high=1
        edid_raw[59] = 0x38; // v_active low = 0x38 (1080 = 0x438)
        edid_raw[60] = 0x2d; // v_blank low = 45
        edid_raw[61] = 0x40; // v_active high=4, v_blank high=0
        // Compute checksum byte 127
        let sum: u32 = 0;
        let i: usize = 0;
        while (i < 127) : (i += 1) sum += edid_raw[i];
        edid_raw[127] = @intCast((256 - (sum & 0xff)) & 0xff);

        const edid = parseEdid(&edid_raw);
        expect(edid.valid);
        expect(std.mem.eql(u8, &edid.manufacturer_id, "DEL"));
        expect(edid.preferred_res_x == 1920 and edid.preferred_res_y == 1080);
        expect(edid.preferred_refresh_hz == 60.0);
        expect(std.mem.eql(u8, lookupPnpMonitorVendor("DEL"), "Dell Inc."));
        expect(computeDisplayPpi(1920, 1080, 60, 34) > 80.0);

        const gpu_entry = lookupPciGpu(0x10de, 0x2684) orelse return error.TestFailed;
        expect(std.mem.eql(u8, gpu_entry.model, "GeForce RTX 4090"));
        expect(std.mem.eql(u8, getGpuVendorFromModel("NVIDIA GeForce RTX 4090"), "NVIDIA"));
        expect(std.mem.eql(u8, getMetalVersion("spdisplays_metal3"), "Metal 3"));

        const nvsmi = parseNvidiaSmiCsv(allocator, "NVIDIA H100, 0000:01:00.0, 550.54, 81920, 45, 30, 62, 210.5, 1980, 2619\n")?;
        defer allocator.free(nvsmi);
        expect(nvsmi.len == 1 and nvsmi[0].vram == 81920 and nvsmi[0].temperature_gpu == 62.0);

        expect(bluetoothVendorCount() == 1134);
        expect(std.mem.eql(u8, lookupBluetoothVendor(0x004c), "Apple, Inc."));
        expect(std.mem.eql(u8, lookupBluetoothVendorHex("0x0006"), "Microsoft"));

        const usb_dev = lookupCommonUsbDevice(0x046d, 0xc52b) orelse return error.TestFailed;
        expect(std.mem.eql(u8, usb_dev.name, "Unifying Receiver"));
        expect(computePcieBandwidthGBps(4, 16) > 31.0);
        expect(std.mem.indexOf(u8, decodeUsbSpeedSpec(10000), "10 Gbps") != null);

        expect(wifiFrequencyToChannel(5180) == 36);
        expect(wifiChannelToFrequency(6) == 2437);
        expect(wifiDbmToQuality(-50) == 100 and wifiDbmToQuality(-100) == 0);

        // Docker HTTP chunked + JSON parsers
        let req_buf: [256]u8 = undefined;
        const req = buildDockerHttpGet("/info", &req_buf);
        expect(std.mem.startsWith(u8, req, "GET /info HTTP/1.1\r\n"));

        const raw_http = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Type: application/json\r\n\r\n15\r\n{\"Containers\":3,\"NCPU\r\n5\r\n\":16}\r\n0\r\n\r\n";
        let resp = parseDockerHttpResponse(allocator, raw_http)?;
        defer resp.deinit(allocator);
        expect(resp.status_code == 200 and resp.is_chunked);
        const dinfo = parseDockerInfoJson(resp.body);
        expect(dinfo.containers == 3 and dinfo.ncpu == 16);
        expect(computeDockerCpuPercent(200, 100, 1000, 500, 4) == 80.0);

        const dtop = parseDockerTopJson(allocator, "{\"Titles\":[\"UID\",\"PID\",\"PPID\",\"CMD\"],\"Processes\":[[\"root\",\"42\",\"1\",\"nginx\"]]}")?;
        defer allocator.free(dtop);
        expect(dtop.len == 1 and dtop[0].pid_host == 42 and dtop[0].command.eql("nginx"));

        // Internet, Users, VirtualBox, Battery, Audio, Printer, hwmon
        const purl = parseUrl("https://api.example.com:8443/v1/health");
        expect(purl.valid and purl.port == 8443 and purl.host.eql("api.example.com"));
        expect(parseHttpStatusCode("HTTP/1.1 204 No Content") == 204);
        expect(parsePingLatencyMs("64 bytes from 8.8.8.8: icmp_seq=1 ttl=117 time=12.4 ms") == 12.4);

        const who_list = parseWhoOutput(allocator, "root pts/0 2026-12-08 10:00 (10.0.0.5)\n")?;
        defer allocator.free(who_list);
        expect(who_list.len == 1 and who_list[0].user.eql("root") and who_list[0].ip.eql("10.0.0.5"));

        const vms = parseVboxListVms(allocator, "\"Ubuntu 24.04\" {11111111-2222-3333-4444-555555555555}\n")?;
        defer allocator.free(vms);
        expect(vms.len == 1 and vms[0].name.eql("Ubuntu 24.04"));

        const bat = parseUpowerBattery("present: yes\nstate: charging\npercentage: 82%\nvoltage: 12.4 V\n");
        expect(bat.has_battery and bat.is_charging and bat.percent == 82.0);
        expect(std.mem.eql(u8, classifyHwmonDriver("coretemp"), "cpu"));

        const printers = parseLpstatOutput(allocator, "system default destination: HP_LaserJet\nprinter HP_LaserJet is idle.\n")?;
        defer allocator.free(printers);
        expect(printers.len == 1 and printers[0].is_default and printers[0].status.eql("idle"));
    }
}
