// Comprehensive tests for packages/procfs-core (crates.io/procfs-core@0.18.0)
const std = @import("std");
import {
    ExplicitSystemInfo,
    unescapeOctalPath,
    LoadAverage,
    Uptime,
    KernelConfig,
    ConfigSettingKind,
    KernelStats,
    VmStat,
    KernelModules,
    KernelCmdline,
    CpuInfo,
    KernelVersion,
    BuildInfo,
    SemaphoreLimits,
    SysRq,
    Meminfo,
    PhysicalPageFlags,
    Iomem,
    Mounts,
    Partitions,
    DiskStats,
    Devices,
    Locks,
    LockType,
    SharedMemorySegments,
    CGroupControllers,
    ProcessCGroups,
    CpuPressure,
    MemoryPressure,
    CryptoTable,
    SelfTest,
    CryptoAlgType,
    Keys,
    KeyType,
    KeyUsers,
    TcpNetEntries,
    TcpState,
    UdpNetEntries,
    UnixNetEntries,
    ArpEntries,
    InterfaceDeviceStatus,
    RouteEntries,
    Snmp,
    SnmpMib,
    Snmp6Mib,
    TcpRtoAlgorithm,
    Stat,
    ProcState,
    Status,
    Statm,
    ProcessIo,
    Schedstat,
    Syscall,
    SyscallKind,
    MemoryMaps,
    MMPermissions,
    MMapPathKind,
    PageInfo,
    Limits,
    ClearRefs,
    Namespace,
    FDTarget,
    FDTargetKind,
    Autogroup,
    MountInfos,
    MountStats,
    Sockstat,
    SoftnetStats,
    NfsEventCounters,
    NfsByteCounters,
    NfsPerOpStats,
    FDInfo,
    IdMaps,
    ProcessCmdline,
    ProcessEnviron,
    FileNr,
    InodeNr,
    DentryState,
    OvercommitMemory,
    LocalPortRange,
    readProcFile,
} from "../../packages/procfs-core/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) { return error.TestAssertionFailed; }
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testKernelAndMeminfo(alloc: std.mem.Allocator): !void {
    const la = try LoadAverage.parse("0.52 0.34 0.28 2/412 12345\n");
    try assertTrue(la.cur == 2 and la.max == 412 and la.latest_pid == 12345);

    const up = try Uptime.parse("1234.56 4567.89\n");
    try assertTrue(up.uptimeMillis() == 1234560);

    let cfg = try KernelConfig.parse(alloc, "# comment\nCONFIG_SMP=y\nCONFIG_EXT4_FS=m\nCONFIG_HZ=1000\n");
    defer cfg.deinit(alloc);
    try assertTrue(cfg.len() == 3);
    try assertTrue(cfg.get("CONFIG_SMP").?.kind == ConfigSettingKind.yes);
    try assertTrue(cfg.get("CONFIG_EXT4_FS").?.kind == ConfigSettingKind.module);
    try assertEqStr(cfg.get("CONFIG_HZ").?.val, "1000");

    let ks = try KernelStats.parse(alloc,
        "cpu  100 20 30 400 10 0 5 0 0 0\n" ++
        "cpu0 50 10 15 200 5 0 2 0 0 0\n" ++
        "cpu1 50 10 15 200 5 0 3 0 0 0\n" ++
        "ctxt 98765\nbtime 1700000000\nprocesses 5000\nprocs_running 2\nprocs_blocked 0\n",
    );
    defer ks.deinit(alloc);
    try assertTrue(ks.cpuCount() == 2);
    try assertTrue(ks.total.user == 100 and ks.ctxt == 98765 and ks.btime == 1700000000);

    let vm = try VmStat.parse(alloc, "nr_free_pages 12345\nnr_dirty 42\n");
    defer vm.deinit(alloc);
    try assertTrue(vm.get("nr_free_pages").? == 12345);

    let mods = try KernelModules.parse(alloc, "ext4 800000 3 mbcache,jbd2 Live 0xffffffffc0000000\n");
    defer mods.deinit(alloc);
    try assertTrue(mods.len() == 1);
    const m = mods.find("ext4").?;
    try assertTrue(m.size == 800000 and m.used_by.items.len == 2);

    let cmdl = try KernelCmdline.parse(alloc, "BOOT_IMAGE=/vmlinuz root=/dev/sda1 quiet\n");
    defer cmdl.deinit(alloc);
    try assertTrue(cmdl.contains("quiet"));
    try assertEqStr(cmdl.getParam("root").?, "/dev/sda1");

    let ci = try CpuInfo.parse(alloc, "processor : 0\nvendor_id : GenuineIntel\nmodel name : Xeon\n\nprocessor : 1\nvendor_id : GenuineIntel\n");
    defer ci.deinit(alloc);
    try assertTrue(ci.numCores() == 2);
    try assertEqStr(ci.modelName(0).?, "Xeon");

    const kv = try KernelVersion.parse("6.8.12-generic");
    try assertTrue(kv.major == 6 and kv.minor == 8 and kv.patch == 12);
    try assertTrue(kv.isAtLeast(6, 0, 0));

    let bi = try BuildInfo.parse(alloc, "#1 SMP PREEMPT_DYNAMIC Thu Jan 1 00:00:00 UTC 2026");
    defer bi.deinit(alloc);
    try assertTrue(bi.smp and bi.preempt);

    const sem = try SemaphoreLimits.parse("250 32000 32 128\n");
    try assertTrue(sem.semmsl == 250 and sem.semmni == 128);
    const srq = try SysRq.parse("176\n");
    try assertTrue(srq.allowSync() and srq.allowRemountRo() and srq.allowReboot());

    const mem = try Meminfo.parse("MemTotal:       16384 kB\nMemFree:         4096 kB\nMemAvailable:    8192 kB\nSwapTotal:       2048 kB\nSwapFree:        1024 kB\n");
    try assertTrue(mem.mem_total == 16384 * 1024);
    try assertTrue(mem.usedMemory() == 8192 * 1024);
    try assertTrue(mem.swapUsed() == 1024 * 1024);

    const pf = PhysicalPageFlags.fromBits(PhysicalPageFlags.ACTIVE | PhysicalPageFlags.ANON);
    try assertTrue(pf.contains(PhysicalPageFlags.ANON));

    let iom = try Iomem.parse(alloc, "00000000-00000fff : Reserved\n  00000100-000001ff : Sub\n");
    defer iom.deinit(alloc);
    try assertTrue(iom.len() == 2 and iom.entries.items[1].indent == 1);
}

fn testStorageCgroupsKeyringAndNet(alloc: std.mem.Allocator): !void {
    const unesc = try unescapeOctalPath(alloc, "/mnt/my\\040drive");
    defer alloc.free(unesc);
    try assertEqStr(unesc, "/mnt/my drive");

    let mnts = try Mounts.parse(alloc, "/dev/sda1 / ext4 rw,relatime 0 1\n");
    defer mnts.deinit(alloc);
    try assertTrue(mnts.len() == 1 and mnts.entries.items[0].hasOption("rw"));

    let parts = try Partitions.parse(alloc, "major minor #blocks name\n 8 0 100000 sda\n");
    defer parts.deinit(alloc);
    try assertTrue(parts.len() == 1 and parts.entries.items[0].blocks == 100000);

    let ds = try DiskStats.parse(alloc, " 8 0 sda 10 2 30 40 50 6 70 80 0 90 100\n");
    defer ds.deinit(alloc);
    try assertTrue(ds.len() == 1 and ds.entries.items[0].reads == 10 and ds.entries.items[0].writes == 50);

    let devs = try Devices.parse(alloc, "Character devices:\n 1 mem\nBlock devices:\n 8 sd\n");
    defer devs.deinit(alloc);
    try assertTrue(devs.char_devices.items.len == 1 and devs.block_devices.items.len == 1);

    let lks = try Locks.parse(alloc, "1: POSIX ADVISORY WRITE 1234 08:01:56789 0 EOF\n");
    defer lks.deinit(alloc);
    try assertTrue(lks.len() == 1 and lks.entries.items[0].lock_type == LockType.posix);

    let shm = try SharedMemorySegments.parse(alloc, "key shmid perms size cpid lpid nattch uid gid cuid cgid atime dtime ctime rss swap\n0 100 600 4096 10 11 1 0 0 0 0 1 2 3 4096 0\n");
    defer shm.deinit(alloc);
    try assertTrue(shm.len() == 1 and shm.entries.items[0].size == 4096);

    let cg = try CGroupControllers.parse(alloc, "#subsys_name hierarchy num_cgroups enabled\nmemory 4 12 1\n");
    defer cg.deinit(alloc);
    try assertTrue(cg.len() == 1 and cg.entries.items[0].enabled);

    let pcg = try ProcessCGroups.parse(alloc, "0::/user.slice/user-0.slice\n");
    defer pcg.deinit(alloc);
    try assertTrue(pcg.len() == 1);

    const cp = try CpuPressure.parse("some avg10=1.25 avg60=0.50 avg300=0.10 total=9999\n");
    try assertTrue(cp.some.total == 9999);
    const mp = try MemoryPressure.parse("some avg10=0.00 avg60=0.00 avg300=0.00 total=10\nfull avg10=0.00 avg60=0.00 avg300=0.00 total=5\n");
    try assertTrue(mp.full.total == 5);

    let ct = try CryptoTable.parse(alloc, "name : sha256\ndriver : sha256-ni\nmodule : kernel\npriority : 250\nrefcnt : 1\nselftest : passed\ntype : shash\ndigestsize : 32\n\n");
    defer ct.deinit(alloc);
    try assertTrue(ct.len() == 1);
    const sha = ct.findByName("sha256").?;
    try assertTrue(sha.selftest == SelfTest.passed and sha.alg_type == CryptoAlgType.shash and sha.digestsize.? == 32);

    let keys = try Keys.parse(alloc, "12345678 I--Q--- 1 perm 3f030000 0 0 keyring _uid.0: empty\n");
    defer keys.deinit(alloc);
    try assertTrue(keys.len() == 1 and keys.entries.items[0].key_type == KeyType.keyring);

    let kusers = try KeyUsers.parse(alloc, "0: 5 3/3 2/1000000 100/25000000\n");
    defer kusers.deinit(alloc);
    try assertTrue(kusers.findByUid(0).?.nkeys == 3);

    // Network parsers
    let tcps = try TcpNetEntries.parse(alloc, "sl local_address rem_address st tx_queue rx_queue tr tm->when retrnsmt uid timeout inode\n 0: 0100007F:0050 00000000:0000 0A 00000000:00000000 00:00000000 00000000 0 0 12345\n");
    defer tcps.deinit(alloc);
    try assertTrue(tcps.len() == 1 and tcps.entries.items[0].state == TcpState.listen and tcps.entries.items[0].local_address.port == 80);

    let udps = try UdpNetEntries.parse(alloc, "sl local rem st q tr re uid to ino\n 0: 00000000:0035 00000000:0000 07 00000000:00000000 00:00000000 00000000 0 0 54321\n");
    defer udps.deinit(alloc);
    try assertTrue(udps.len() == 1 and udps.entries.items[0].local_address.port == 53);

    let unixs = try UnixNetEntries.parse(alloc, "Num RefCount Protocol Flags Type St Inode Path\n000: 00000002 00000000 00010000 0001 01 9999 /run/dbus/system_bus_socket\n");
    defer unixs.deinit(alloc);
    try assertTrue(unixs.len() == 1 and unixs.entries.items[0].inode == 9999);

    let arps = try ArpEntries.parse(alloc, "IP address HW type Flags HW address Mask Device\n192.168.1.1 0x1 0x2 aa:bb:cc:dd:ee:ff * eth0\n");
    defer arps.deinit(alloc);
    try assertTrue(arps.len() == 1 and arps.entries.items[0].ip_address[0] == 192);

    let devs_net = try InterfaceDeviceStatus.parse(alloc, "Inter-|\n face |\n  lo: 100 2 0 0 0 0 0 0 100 2 0 0 0 0 0 0\n");
    defer devs_net.deinit(alloc);
    try assertTrue(devs_net.find("lo").?.recv_bytes == 100);

    let routes = try RouteEntries.parse(alloc, "Iface Destination Gateway Flags RefCnt Use Metric Mask MTU Window IRTT\neth0 00000000 0101A8C0 0003 0 0 100 00000000 0 0 0\n");
    defer routes.deinit(alloc);
    try assertTrue(routes.len() == 1);

    const snmp_raw = "Ip: Forwarding DefaultTTL InReceives\nIp: 2 64 500\nTcp: RtoAlgorithm ActiveOpens CurrEstab\nTcp: 1 12 3\n";
    let snmp = try Snmp.parse(alloc, snmp_raw);
    defer snmp.deinit(alloc);
    try assertTrue(snmp.get("Ip", "DefaultTTL").? == 64);
    const mib = try SnmpMib.parse(snmp_raw);
    try assertTrue(mib.ip_default_ttl == 64 and mib.tcp_rto_algorithm == TcpRtoAlgorithm.other and mib.tcp_curr_estab == 3);
    const mib6 = try Snmp6Mib.parse("Ip6InReceives 77\nUdp6OutDatagrams 11\n");
    try assertTrue(mib6.ip6_in_receives == 77 and mib6.udp6_out_datagrams == 11);
}

fn testProcessParsers(alloc: std.mem.Allocator): !void {
    const stat_line = "1234 (my (app)) S 1 1234 1234 0 -1 4194304 100 0 1 0 50 25 0 0 20 0 4 0 1000 1048576 256 18446744073709551615 1 2 3 4 5 0 0 0 0 0 0 0 17 2 0 0 0 0 0 0 0 0 0 0 0 0 0\n";
    let st = try Stat.parse(alloc, stat_line);
    defer st.deinit(alloc);
    try assertTrue(st.pid == 1234 and st.state == ProcState.sleeping and st.num_threads == 4);
    try assertEqStr(st.comm, "my (app)");
    const si = ExplicitSystemInfo.defaultLinux();
    try assertTrue(st.rssBytes(si) == 256 * 4096);

    let status = try Status.parse(alloc, "Name:\tworker\nState:\tR (running)\nTgid:\t1234\nPid:\t1234\nPPid:\t1\nUid:\t1000\t1000\t1000\t1000\nVmRSS:\t2048 kB\nThreads:\t4\n");
    defer status.deinit(alloc);
    try assertEqStr(status.name, "worker");
    try assertTrue(status.state == ProcState.running and status.vmrss.? == 2048 and status.threads == 4);

    const stm = try Statm.parse("100 50 25 10 0 30 0\n");
    try assertTrue(stm.size == 100 and stm.resident == 50);

    const pio = try ProcessIo.parse("rchar: 1000\nwchar: 500\nsyscr: 10\nsyscw: 5\nread_bytes: 4096\nwrite_bytes: 0\ncancelled_write_bytes: 0\n");
    try assertTrue(pio.rchar == 1000 and pio.read_bytes == 4096);

    const sch = try Schedstat.parse("10000 2000 5\n");
    try assertTrue(sch.sum_exec_runtime == 10000 and sch.pcount == 5);

    const sc = try Syscall.parse("running\n");
    try assertTrue(sc.kind == SyscallKind.running);

    let maps = try MemoryMaps.parse(alloc, "00400000-00401000 r-xp 00000000 08:01 1234 /usr/bin/app\nSize: 4 kB\nRss: 4 kB\n7fff0000-7fff1000 rw-p 00000000 00:00 0 [stack]\n");
    defer maps.deinit(alloc);
    try assertTrue(maps.len() == 2);
    try assertTrue(maps.maps.items[0].perms.contains(MMPermissions.EXECUTE));
    try assertTrue(maps.maps.items[0].smaps.rss_kb == 4);
    try assertTrue(maps.maps.items[1].pathname.kind == MMapPathKind.stack);

    const pi = PageInfo.fromU64(PageInfo.BIT_PRESENT | 0x12345);
    try assertTrue(pi.isPresent() and pi.pageFrameNumber() == 0x12345);

    const lims = try Limits.parse("Limit                     Soft Limit           Hard Limit           Units\nMax open files            1024                 4096                 files\nMax stack size            8388608              unlimited            bytes\n");
    try assertTrue(lims.max_open_files.soft_limit.val == 1024 and lims.max_stack_size.hard_limit.isUnlimited());

    try assertEqStr(ClearRefs.soft_dirty.asStr(), "4");

    let ns = try Namespace.parseSymlink(alloc, "net:[4026531992]");
    defer ns.deinit(alloc);
    try assertEqStr(ns.ns_type, "net");
    try assertTrue(ns.identifier == 4026531992);

    let fdt = try FDTarget.parse(alloc, "socket:[123456]");
    defer fdt.deinit(alloc);
    try assertTrue(fdt.kind == FDTargetKind.socket and fdt.inode == 123456);

    const ag = try Autogroup.parse("/autogroup-12 nice 0\n");
    try assertTrue(ag.id == 12 and ag.nice == 0);

    let minfo = try MountInfos.parse(alloc, "22 1 8:1 / / rw,relatime shared:1 - ext4 /dev/sda1 rw\n");
    defer minfo.deinit(alloc);
    try assertTrue(minfo.len() == 1 and minfo.entries.items[0].mnt_id == 22);

    let mstats = try MountStats.parse(alloc, "device /dev/sda1 mounted on / with fstype ext4\n");
    defer mstats.deinit(alloc);
    try assertTrue(mstats.len() == 1);

    const ss = try Sockstat.parse("sockets: used 150\nTCP: inuse 10 orphan 0 tw 2 alloc 12 mem 4\n");
    try assertTrue(ss.sockets_used == 150 and ss.tcp_inuse == 10);

    let snet = try SoftnetStats.parse(alloc, "00000100 00000001 00000002 00000000 00000000 00000000 00000000 00000000 00000003 00000004 00000005\n");
    defer snet.deinit(alloc);
    try assertTrue(snet.len() == 1 and snet.cpus.items[0].processed == 0x100);

    const nfse = try NfsEventCounters.parse("1 2 3 4 5\n");
    try assertTrue(nfse.inode_revalidate == 1 and nfse.vfs_open == 5);
    const nfsb = try NfsByteCounters.parse("100 200 300 400\n");
    try assertTrue(nfsb.normal_read == 100 and nfsb.direct_write == 400);
    let nfso = try NfsPerOpStats.parseLine(alloc, "READ: 10 10 0 1000 4096 1 2 3 0");
    defer nfso.deinit(alloc);
    try assertEqStr(nfso.op_name, "READ");
    try assertTrue(nfso.ops == 10);

    const fdi = try FDInfo.parse("pos:\t128\nflags:\t0100002\nmnt_id:\t22\nino:\t999\n");
    try assertTrue(fdi.pos == 128 and fdi.mnt_id.? == 22);

    let idm = try IdMaps.parse(alloc, "0 1000 1\n");
    defer idm.deinit(alloc);
    try assertTrue(idm.entries.items[0].mapToOutside(0).? == 1000);

    let pcmd = try ProcessCmdline.parse(alloc, "/bin/sh\x00-c\x00echo hi\x00");
    defer pcmd.deinit(alloc);
    try assertTrue(pcmd.len() == 3);

    let penv = try ProcessEnviron.parse(alloc, "HOME=/root\x00PATH=/usr/bin\x00");
    defer penv.deinit(alloc);
    try assertEqStr(penv.get("HOME").?, "/root");

    // Extended sys/fs/vm/netstat parsers
    const fnr = try FileNr.parse("1200\t0\t100000\n");
    try assertTrue(fnr.allocated == 1200 and fnr.max_handles == 100000);
    const inr = try InodeNr.parse("50000\t10000\n");
    try assertTrue(inr.nr_inodes == 50000);
    const ds_state = try DentryState.parse("100 20 45 0 5 0\n");
    try assertTrue(ds_state.nr_dentry == 100);
    const oc = try OvercommitMemory.parse("1\n");
    try assertTrue(oc == OvercommitMemory.always);
    const lpr = try LocalPortRange.parse("32768\t60999\n");
    try assertTrue(lpr.min_port == 32768 and lpr.count() == 28232);

    // Live /proc/uptime smoke on Linux (if non-empty via readFileSync)
    if (live_up := readProcFile("/proc/uptime")) {
        const parsed_up = try Uptime.parse(live_up);
        try assertTrue(parsed_up.uptime >= 0.0);
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testKernelAndMeminfo(alloc);
    try testStorageCgroupsKeyringAndNet(alloc);
    try testProcessParsers(alloc);
    std.debug.print("testPkgProcfsCore: ALL PASSED\n", .{});
}
