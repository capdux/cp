import * as si from "../../packages/sys-info/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    const ot = try si.osType(alloc);
    defer alloc.free(ot);
    if (ot.len == 0) return error.EmptyOsType;

    const rel = try si.osRelease(alloc);
    defer alloc.free(rel);
    if (rel.len == 0) return error.EmptyOsRelease;

    const hn = try si.hostname(alloc);
    defer alloc.free(hn);
    if (hn.len == 0) return error.EmptyHostname;

    const cpus = try si.cpuNum(alloc);
    if (cpus == 0) return error.ZeroCpus;

    const mem = try si.memInfo(alloc);
    if (si.isLinux() and (mem.total == 0 or !si.isValidMemInfo(mem))) return error.InvalidMemInfo;

    const load = try si.loadavg(alloc);
    if (!si.isValidLoadAvg(load)) return error.InvalidLoadAvg;

    const procs = try si.procTotal(alloc);
    if (procs == 0) return error.ZeroProcs;

    const bt = try si.boottime(alloc);
    if (si.isLinux() and bt.tv_sec <= 0) return error.InvalidBoottime;

    let snap = try si.SystemSnapshot.capture(alloc);
    defer snap.deinit();
    const summary = try snap.summaryAlloc(alloc);
    defer alloc.free(summary);
    if (summary.len == 0) return error.EmptySummary;

    const human = try si.formatKibHuman(alloc, 2 * 1024 * 1024);
    defer alloc.free(human);
    if (!std.mem.eql(u8, human, "2.0 GiB")) return error.HumanFormatMismatch;

    print("testPkgSysInfo: ALL PASSED\n");
}
