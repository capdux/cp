// Tests for procfs (crates.io/procfs@0.18.0)
const std = @import("std");
import {
    KernelVersion, KernelBuildInfo, SemaphoreLimits, SysRq, DropCache, DEntryState, FileState,
    BinFmtEntry, BINFMT_FLAG_F, BINFMT_FLAG_C, BINFMT_FLAG_O,
    LoadAverage, Uptime, KernelStats, CpuInfo, Meminfo, parseVmstat, parseKernelCmdline,
    parseModules, parseMounts, parsePartitions, parseSwaps, parseDiskstats, parseLocks,
    CpuPressure, DualPressure, parseCgroups, parseCrypto, parseIomem, Devices, parseFilesystems,
    PhysicalPageFlags, KPF_LOCKED, KPF_DIRTY,
    IpAddrV4, IpAddrV6, TcpState, UdpState, parseTcpTable, parseUdpTable, parseUnixTable,
    parseDevStatus, parseArpTable, parseRouteTable, parseSnmpPaired, parseSnmp6, parseWireless,
    Stat, StatM, Status, Io, parseLimits, Schedstat, parseProcessCgroups,
    parseMaps, MM_PERM_READ, MM_PERM_EXECUTE, SmapsRollup, FDTarget, parseMountInfo,
    PageInfo, parseEnviron, parseCmdlineNull, Process, allProcesses,
    parseKeys, parseKeyUsers, parseShmSegments, parseBuddyInfo, parseSoftirqs,
    bootTimeSecs, ticksPerSecond, pageSize, currentSystemInfo,
} from "procfs";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. KernelVersion, KernelBuildInfo, sys/kernel, sys/vm, sys/fs fixtures
    const kv1 = try KernelVersion.parse("6.8.0-45-generic");
    const kv2 = KernelVersion.init(6, 8, 0);
    if (!kv1.eql(kv2)) return error.KernelVersionEqFailed;
    if (!KernelVersion.fromU32(kv1.toU32()).eql(kv1)) return error.KernelVersionPackFailed;
    if (KernelVersion.init(5, 15, 0).compare(kv1) != -1) return error.KernelVersionCmpFailed;

    const kbi = try KernelBuildInfo.parse(alloc, "#21~1 SMP PREEMPT Thu Sep 30 15:29:01 UTC 2021");
    defer kbi.deinit(alloc);
    if (!kbi.smp() || !kbi.preempt() || kbi.preemptrt()) return error.BuildInfoFlagsFailed;
    if ((try kbi.versionNumber()) != 21) return error.BuildInfoVersionNumFailed;

    const sem = try SemaphoreLimits.parse("32000\t1024000000\t500\t32000");
    if (sem.semmsl != 32000 || sem.semmns != 1024000000 || sem.semopm != 500 || sem.semmni != 32000) return error.SemParseFailed;

    const srq = try SysRq.parse("176");
    if (srq.toNumber() != 176) return error.SysRqParseFailed;
    if ((try DropCache.parse("3")) != .All) return error.DropCacheFailed;

    const dentry = try DEntryState.parse("120000 85000 45 0 0 0");
    if (dentry.nr_dentry != 120000 || dentry.age_limit_secs != 45 || dentry.want_pages) return error.DEntryFailed;

    const fstate = try FileState.parse("1024\t0\t9223372036854775807");
    if (fstate.allocated != 1024 || fstate.free != 0) return error.FileStateFailed;

    const binfmt_txt =
        \\enabled
        \\interpreter /usr/bin/qemu-riscv64-static
        \\flags: OCF
        \\offset 12
        \\magic 7f454c46
        \\mask ffffffff
    ;
    const bf = try BinFmtEntry.parse(alloc, "qemu-riscv64", binfmt_txt);
    defer bf.deinit(alloc);
    if (!bf.enabled || bf.flags != (BINFMT_FLAG_O | BINFMT_FLAG_C | BINFMT_FLAG_F)) return error.BinFmtFailed;

    // 2. Top-level /proc/* fixtures
    const la = try LoadAverage.parse("0.42 1.15 2.30 2/512 9876\n");
    if (la.cur != 2 || la.max != 512 || la.latest_pid != 9876) return error.LoadAvgFailed;

    const up = try Uptime.parse("12345.67 98765.43\n");
    if (up.uptimeSecs() != 12345) return error.UptimeFailed;

    const stat_txt =
        \\cpu  100 10 50 1000 20 1 2 0 0 0
        \\cpu0 60 5 25 500 10 1 1 0 0 0
        \\cpu1 40 5 25 500 10 0 1 0 0 0
        \\ctxt 99999
        \\btime 1700000000
        \\processes 4200
        \\procs_running 3
        \\procs_blocked 0
    ;
    const kstat = try KernelStats.parse(alloc, stat_txt);
    defer kstat.deinit(alloc);
    if (kstat.btime != 1700000000 || kstat.cpu_time.len != 2 || kstat.total.user != 100) return error.KernelStatsFailed;

    const cpuinfo_txt =
        \\processor	: 0
        \\vendor_id	: GenuineIntel
        \\model name	: Intel Xeon Test
        \\physical id	: 0
        \\flags		: fpu sse avx2
        \\
        \\processor	: 1
        \\vendor_id	: GenuineIntel
        \\model name	: Intel Xeon Test
        \\physical id	: 0
        \\flags		: fpu sse avx2
    ;
    const cinfo = try CpuInfo.parse(alloc, cpuinfo_txt);
    defer cinfo.deinit(alloc);
    if (cinfo.numCores() != 2 || !std.mem.eql(u8, cinfo.vendorId(0).?, "GenuineIntel")) return error.CpuInfoFailed;

    const meminfo_txt =
        \\MemTotal:       16384000 kB
        \\MemFree:         4096000 kB
        \\MemAvailable:    8192000 kB
        \\Buffers:          512000 kB
        \\Cached:          2048000 kB
        \\SwapTotal:       2097152 kB
        \\SwapFree:        2097152 kB
    ;
    const mem = try Meminfo.parse(meminfo_txt);
    if (mem.mem_total != 16384000 * 1024 || mem.mem_available.? != 8192000 * 1024) return error.MeminfoFailed;

    const vm_entries = try parseVmstat(alloc, "nr_free_pages 12345\nnr_dirty 67\n");
    defer { for (i of 0..vm_entries.len) vm_entries[i].deinit(alloc); alloc.free(vm_entries); }
    if (vm_entries.len != 2 || vm_entries[0].value != 12345) return error.VmstatFailed;

    const cmd = try parseKernelCmdline(alloc, "BOOT_IMAGE=/vmlinuz root=/dev/sda1 ro quiet\n");
    defer { for (i of 0..cmd.len) alloc.free(cmd[i]); alloc.free(cmd); }
    if (cmd.len != 4) return error.CmdlineFailed;

    const mods = try parseModules(alloc, "ext4 1048576 2 - Live 0xffffffffc0100000\n");
    defer { for (i of 0..mods.len) mods[i].deinit(alloc); alloc.free(mods); }
    if (mods.len != 1 || mods[0].size != 1048576) return error.ModulesFailed;

    const mnts = try parseMounts(alloc, "/dev/sda1 / ext4 rw,relatime 0 0\nproc /proc proc rw 0 0\n");
    defer { for (i of 0..mnts.len) mnts[i].deinit(alloc); alloc.free(mnts); }
    if (mnts.len != 2 || !std.mem.eql(u8, mnts[0].fs_vfstype, "ext4")) return error.MountsFailed;

    const parts = try parsePartitions(alloc, "major minor #blocks name\n\n   8 0 10485760 sda\n");
    defer { for (i of 0..parts.len) parts[i].deinit(alloc); alloc.free(parts); }
    if (parts.len != 1 || parts[0].blocks != 10485760) return error.PartitionsFailed;

    const swps = try parseSwaps(alloc, "Filename Type Size Used Priority\n/swapfile file 2097148 0 -2\n");
    defer { for (i of 0..swps.len) swps[i].deinit(alloc); alloc.free(swps); }
    if (swps.len != 1 || swps[0].priority != -2) return error.SwapsFailed;

    const dstats = try parseDiskstats(alloc, "   8 0 sda 100 2 300 40 50 6 700 80 0 90 100\n");
    defer { for (i of 0..dstats.len) dstats[i].deinit(alloc); alloc.free(dstats); }
    if (dstats.len != 1 || dstats[0].reads != 100 || dstats[0].writes != 50) return error.DiskstatsFailed;

    const lcks = try parseLocks(alloc, "1: POSIX  ADVISORY  WRITE 1234 08:01:56789 0 EOF\n");
    defer { for (i of 0..lcks.len) lcks[i].deinit(alloc); alloc.free(lcks); }
    if (lcks.len != 1 || lcks[0].pid.? != 1234 || lcks[0].inode != 56789) return error.LocksFailed;

    const cpsi = try CpuPressure.parse("some avg10=1.25 avg60=0.50 avg300=0.10 total=987654\n");
    if (cpsi.some.total != 987654) return error.CpuPressureFailed;
    const mpsi = try DualPressure.parse("some avg10=0.10 avg60=0.20 avg300=0.30 total=100\nfull avg10=0.05 avg60=0.10 avg300=0.15 total=50\n");
    if (mpsi.full.total != 50) return error.MemPressureFailed;

    const cgs = try parseCgroups(alloc, "#subsys_name hierarchy num_cgroups enabled\nmemory 4 128 1\n");
    defer { for (i of 0..cgs.len) cgs[i].deinit(alloc); alloc.free(cgs); }
    if (cgs.len != 1 || !cgs[0].enabled) return error.CgroupsFailed;

    const cr = try parseCrypto(alloc, "name : sha256\ndriver : sha256-avx2\nmodule : kernel\npriority : 300\nrefcnt : 1\nselftest : passed\ninternal : no\ntype : shash\n");
    defer { for (i of 0..cr.len) cr[i].deinit(alloc); alloc.free(cr); }
    if (cr.len != 1 || cr[0].priority != 300) return error.CryptoFailed;

    const iom = try parseIomem(alloc, "00000000-00000fff : Reserved\n  00000100-000001ff : Sub\n");
    defer { for (i of 0..iom.len) iom[i].deinit(alloc); alloc.free(iom); }
    if (iom.len != 2 || iom[1].depth != 1) return error.IomemFailed;

    const devs = try Devices.parse(alloc, "Character devices:\n  1 mem\n\nBlock devices:\n  8 sd\n");
    defer devs.deinit(alloc);
    if (devs.char_devices.len != 1 || devs.block_devices.len != 1) return error.DevicesFailed;

    const fss = try parseFilesystems(alloc, "nodev\tproc\n\text4\n");
    defer { for (i of 0..fss.len) fss[i].deinit(alloc); alloc.free(fss); }
    if (fss.len != 2 || !fss[0].nodev || fss[1].nodev) return error.FilesystemsFailed;

    const kpf = PhysicalPageFlags.parseInfo(KPF_LOCKED | KPF_DIRTY);
    if (!kpf.hasFlag(KPF_LOCKED) || !kpf.hasFlag(KPF_DIRTY)) return error.KpfFailed;

    // 3. /proc/net/* fixtures
    const v4 = try IpAddrV4.fromProcHex("0100007F", true);
    const v4_s = try v4.formatTo(alloc);
    defer alloc.free(v4_s);
    if (!std.mem.eql(u8, v4_s, "127.0.0.1")) return error.Ipv4HexFailed;

    const v6 = try IpAddrV6.fromProcHex("00000000000000000000000001000000", true);
    if (!v6.isLoopback()) return error.Ipv6LoopbackFailed;

    const tcp_txt =
        \\  sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode
        \\   0: 0100007F:0050 00000000:0000 0A 00000000:00000000 00:00000000 00000000     0        0 12345 1 0 100 0 0 10 0
    ;
    const tcp_rows = try parseTcpTable(alloc, tcp_txt, true);
    defer alloc.free(tcp_rows);
    if (tcp_rows.len != 1 || tcp_rows[0].local_address.port != 80 || tcp_rows[0].state != .Listen || tcp_rows[0].inode != 12345) return error.TcpTableFailed;

    const udp_rows = try parseUdpTable(alloc, tcp_txt, true);
    defer alloc.free(udp_rows);
    if (udp_rows.len != 1) return error.UdpTableFailed;

    const unix_rows = try parseUnixTable(alloc, "Num RefCount Protocol Flags Type St Inode Path\n0000: 00000002 00000000 00010000 0001 01 9999 /run/test.sock\n");
    defer { for (i of 0..unix_rows.len) unix_rows[i].deinit(alloc); alloc.free(unix_rows); }
    if (unix_rows.len != 1 || unix_rows[0].inode != 9999) return error.UnixTableFailed;

    const dev_txt =
        \\Inter-|   Receive |  Transmit
        \\ face |bytes packets errs drop fifo frame compressed multicast|bytes packets errs drop fifo colls carrier compressed
        \\    lo: 1000 10 0 0 0 0 0 0 2000 20 0 0 0 0 0 0
    ;
    const devs_net = try parseDevStatus(alloc, dev_txt);
    defer { for (i of 0..devs_net.len) devs_net[i].deinit(alloc); alloc.free(devs_net); }
    if (devs_net.len != 1 || devs_net[0].recv_bytes != 1000 || devs_net[0].sent_bytes != 2000) return error.NetDevFailed;

    const arp_rows = try parseArpTable(alloc, "IP address HW type Flags HW address Mask Device\n192.168.1.1 0x1 0x2 aa:bb:cc:dd:ee:ff * eth0\n");
    defer { for (i of 0..arp_rows.len) arp_rows[i].deinit(alloc); alloc.free(arp_rows); }
    if (arp_rows.len != 1 || arp_rows[0].hw_type != 1) return error.ArpFailed;

    const route_rows = try parseRouteTable(alloc, "Iface Destination Gateway Flags RefCnt Use Metric Mask MTU Window IRTT\neth0 00000000 0101A8C0 0003 0 0 100 00000000 0 0 0\n", true);
    defer { for (i of 0..route_rows.len) route_rows[i].deinit(alloc); alloc.free(route_rows); }
    if (route_rows.len != 1 || route_rows[0].metric != 100) return error.RouteFailed;

    const snmp = try parseSnmpPaired(alloc, "Ip: Forwarding DefaultTTL InReceives\nIp: 1 64 5555\n");
    defer snmp.deinit(alloc);
    if (snmp.get("Ip", "InReceives").? != 5555) return error.SnmpFailed;

    const snmp6 = try parseSnmp6(alloc, "Ip6InReceives 777\n");
    defer snmp6.deinit(alloc);
    if (snmp6.getByKey("Ip6InReceives").? != 777) return error.Snmp6Failed;

    const wl = try parseWireless(alloc, "Inter-|\n face |\nwlan0: 0000 70. -40. -95.\n");
    defer { for (i of 0..wl.len) wl[i].deinit(alloc); alloc.free(wl); }
    if (wl.len != 1) return error.WirelessFailed;

    // 4. Process & keyring fixtures
    const pstat = try Stat.parse(alloc, "4242 (my (app) v2) S 1 4242 4242 0 -1 4194304 100 0 2 0 15 5 0 0 20 0 4 0 123456 10485760 512 18446744073709551615 0 0 0 0 0 0 0 0 0 0 0 0 17 3\n");
    defer pstat.deinit(alloc);
    if (pstat.pid != 4242 || !std.mem.eql(u8, pstat.comm, "my (app) v2") || pstat.stateEnum().? != .Sleeping || pstat.processor.? != 3) return error.ProcStatFailed;

    const pstatm = try StatM.parse("1000 250 100 50 0 200 0\n");
    if (pstatm.size != 1000 || pstatm.resident != 250) return error.StatmFailed;

    const pstatus = try Status.parse(alloc, "Name:\tworker\nState:\tS (sleeping)\nPid:\t4242\nPPid:\t1\nUid:\t1000 1000 1000 1000\nVmRSS:\t4096 kB\nThreads:\t4\n");
    defer pstatus.deinit(alloc);
    if (pstatus.pid != 4242 || pstatus.ruid != 1000 || pstatus.vmrss.? != 4096 || pstatus.threads != 4) return error.StatusFailed;

    const pio = try Io.parse("rchar: 1000\nwchar: 500\nsyscr: 10\nsyscw: 5\nread_bytes: 4096\nwrite_bytes: 0\ncancelled_write_bytes: 0\n");
    if (pio.rchar != 1000 || pio.read_bytes != 4096) return error.IoFailed;

    const plims = try parseLimits(alloc, "Limit                     Soft Limit           Hard Limit           Units\nMax open files            1024                 1048576              files\n");
    defer { for (i of 0..plims.len) plims[i].deinit(alloc); alloc.free(plims); }
    if (plims.len != 1) return error.LimitsFailed;

    const psch = try Schedstat.parse("100000 2000 50\n");
    if (psch.pcount != 50) return error.SchedstatFailed;

    const pcgs = try parseProcessCgroups(alloc, "0::/user.slice/session-1.scope\n");
    defer { for (i of 0..pcgs.len) pcgs[i].deinit(alloc); alloc.free(pcgs); }
    if (pcgs.len != 1 || pcgs[0].hierarchy != 0) return error.ProcCgroupFailed;

    const pmaps = try parseMaps(alloc, "00400000-00401000 r-xp 00000000 08:01 12345 /usr/bin/app\n7fff0000-7fff2000 rw-p 00000000 00:00 0 [stack]\n");
    defer { for (i of 0..pmaps.len) pmaps[i].deinit(alloc); alloc.free(pmaps); }
    if (pmaps.len != 2 || pmaps[0].sizeBytes() != 0x1000 || (pmaps[0].perms & (MM_PERM_READ | MM_PERM_EXECUTE)) != (MM_PERM_READ | MM_PERM_EXECUTE)) return error.MapsFailed;

    const rollup = try SmapsRollup.parse("Rss: 2048 kB\nPss: 1024 kB\n");
    if (rollup.rss != 2048 * 1024 || rollup.pss != 1024 * 1024) return error.SmapsRollupFailed;

    const fdt = try FDTarget.parse(alloc, "socket:[654321]");
    defer fdt.deinit(alloc);
    switch (fdt) { .Socket => |ino| { if (ino != 654321) return error.FdTargetFailed; }, else => return error.FdTargetFailed }

    const mi = try parseMountInfo(alloc, "22 1 8:1 / / rw,relatime shared:1 - ext4 /dev/sda1 rw\n");
    defer { for (i of 0..mi.len) mi[i].deinit(alloc); alloc.free(mi); }
    if (mi.len != 1 || mi[0].mnt_id != 22 || !std.mem.eql(u8, mi[0].fs_type, "ext4")) return error.MountInfoFailed;

    const pi = PageInfo.parseInfo((@as(u64, 1) << 63) | 0x12345);
    if (!pi.present || pi.pfn != 0x12345) return error.PageInfoFailed;

    const env_entries = try parseEnviron(alloc, "HOME=/root\x00PATH=/usr/bin\x00");
    defer { for (i of 0..env_entries.len) env_entries[i].deinit(alloc); alloc.free(env_entries); }
    if (env_entries.len != 2 || !std.mem.eql(u8, env_entries[0].key, "HOME")) return error.EnvironFailed;

    const argv_entries = try parseCmdlineNull(alloc, "/bin/sh\x00-c\x00echo hi\x00");
    defer { for (i of 0..argv_entries.len) alloc.free(argv_entries[i]); alloc.free(argv_entries); }
    if (argv_entries.len != 3) return error.CmdlineNullFailed;

    const klist = try parseKeys(alloc, "1a2b3c4d I--Q--- 1 perm 3f010000 0 0 keyring _uid.0: empty\n");
    defer { for (i of 0..klist.len) klist[i].deinit(alloc); alloc.free(klist); }
    if (klist.len != 1 || klist[0].id != 0x1a2b3c4d) return error.KeysFailed;

    const ku = try parseKeyUsers(alloc, "    0: 10 9/9 2/1000000 64/25000000\n");
    defer alloc.free(ku);
    if (ku.len != 1 || ku[0].maxkeys != 1000000) return error.KeyUsersFailed;

    const shms = try parseShmSegments(alloc, "key shmid perms size cpid lpid nattch uid gid cuid cgid atime dtime ctime\n0 100 600 4096 10 20 1 0 0 0 0 1 2 3\n");
    defer alloc.free(shms);
    if (shms.len != 1 || shms[0].size != 4096) return error.ShmFailed;

    const bi = try parseBuddyInfo(alloc, "Node 0, zone Normal 10 20 30 40\n");
    defer { for (i of 0..bi.len) bi[i].deinit(alloc); alloc.free(bi); }
    if (bi.len != 1 || bi[0].counts.len != 4) return error.BuddyInfoFailed;

    const sirq = try parseSoftirqs(alloc, "CPU0 CPU1\nTIMER: 100 200\n");
    defer { for (i of 0..sirq.len) sirq[i].deinit(alloc); alloc.free(sirq); }
    if (sirq.len != 1 || sirq[0].total() != 300) return error.SoftirqsFailed;

    // 5. Live Linux /proc verification
    if (ticksPerSecond() == 0 || pageSize() == 0) return error.LiveSysConstsFailed;
    const live_mem = try Meminfo.current(alloc);
    if (live_mem.mem_total == 0) return error.LiveMeminfoFailed;
    const live_up = try Uptime.current(alloc);
    if (live_up.uptime <= 0.0) return error.LiveUptimeFailed;
    const live_la = try LoadAverage.current(alloc);
    if (live_la.max == 0) return error.LiveLoadAvgFailed;
    const live_stat = try KernelStats.current(alloc);
    defer live_stat.deinit(alloc);
    if (live_stat.btime == 0 || live_stat.cpu_time.len == 0) return error.LiveStatFailed;
    const live_cpu = try CpuInfo.current(alloc);
    defer live_cpu.deinit(alloc);
    if (live_cpu.numCores() == 0) return error.LiveCpuInfoFailed;
    const live_kv = try KernelVersion.current(alloc);
    if (live_kv.major == 0) return error.LiveKernelVerFailed;
    const live_si = try currentSystemInfo(alloc);
    if (live_si.boot_time_secs == 0 || (try bootTimeSecs(alloc)) == 0) return error.LiveSysInfoFailed;

    const me = try Process.myself(alloc);
    defer me.deinit(alloc);
    if (!me.isAlive(alloc)) return error.LiveSelfNotAlive;
    const me_stat = try me.stat(alloc);
    defer me_stat.deinit(alloc);
    if (me_stat.pid <= 0) return error.LiveSelfStatFailed;
    const me_status = try me.status(alloc);
    defer me_status.deinit(alloc);
    if (me_status.pid != me_stat.pid) return error.LiveSelfStatusMismatch;
    const me_maps = try me.maps(alloc);
    defer { for (i of 0..me_maps.len) me_maps[i].deinit(alloc); alloc.free(me_maps); }
    if (me_maps.len == 0) return error.LiveSelfMapsEmpty;
    const procs = try allProcesses(alloc);
    defer { for (i of 0..procs.len) procs[i].deinit(alloc); alloc.free(procs); }
    if (procs.len == 0) return error.LiveAllProcsEmpty;
}
