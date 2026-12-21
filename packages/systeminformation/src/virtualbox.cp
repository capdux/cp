// VirtualBox virtual machine information parser.
// Ported from systeminformation/lib/virtualbox.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    splitKeyValue,
    stripQuotes,
    trimSpaces,
    eqlIgnoreCase,
    toU32,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct VboxInfoData {
    pub id: SmallStr = SmallStr.empty(),
    pub name: MedStr = MedStr.empty(),
    pub running: bool = false,
    pub started: SmallStr = SmallStr.empty(),
    pub running_since: i64 = 0,
    pub stopped: bool = false,
    pub stopped_since: i64 = 0,
    pub guest_os: SmallStr = SmallStr.empty(),
    pub hardware_uuid: SmallStr = SmallStr.empty(),
    pub memory: u32 = 0,
    pub vram: u32 = 0,
    pub cpus: u32 = 1,
    pub cpu_exep_cap: u32 = 100,
    pub is_default: bool = false,
}

// ============================================================================
// `VBoxManage` Parsers
// ============================================================================

/// Parses `VBoxManage list vms` output (`"Ubuntu 24.04" {uuid}`) into `VboxInfoData`.
pub fn parseVboxListVms(allocator: std.mem.Allocator, text: []const u8): ![]VboxInfoData {
    let list = std.ArrayListUnmanaged(VboxInfoData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        const lbrace = std.mem.lastIndexOfScalar(u8, line, '{') orelse continue;
        const rbrace = std.mem.lastIndexOfScalar(u8, line, '}') orelse continue;
        if (rbrace <= lbrace) continue;

        let vm = VboxInfoData{};
        vm.name.set(stripQuotes(line[0..lbrace]));
        vm.id.set(line[lbrace + 1 .. rbrace]);
        list.append(allocator, vm)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses `VBoxManage showvminfo <id> --machinereadable` output into `VboxInfoData`.
pub fn parseVboxShowVmInfo(text: []const u8): VboxInfoData {
    let vm = VboxInfoData{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (kv := splitKeyValue(line, '=')) {
            const val = stripQuotes(kv.value);
            if (eqlIgnoreCase(kv.key, "name")) {
                vm.name.set(val);
            } else if (eqlIgnoreCase(kv.key, "UUID")) {
                vm.id.set(val);
            } else if (eqlIgnoreCase(kv.key, "hardwareuuid")) {
                vm.hardware_uuid.set(val);
            } else if (eqlIgnoreCase(kv.key, "ostype")) {
                vm.guest_os.set(val);
            } else if (eqlIgnoreCase(kv.key, "memory")) {
                vm.memory = toU32(val, 0);
            } else if (eqlIgnoreCase(kv.key, "vram")) {
                vm.vram = toU32(val, 0);
            } else if (eqlIgnoreCase(kv.key, "cpus")) {
                vm.cpus = toU32(val, 1);
            } else if (eqlIgnoreCase(kv.key, "cpuexecutioncap")) {
                vm.cpu_exep_cap = toU32(val, 100);
            } else if (eqlIgnoreCase(kv.key, "VMState")) {
                vm.running = eqlIgnoreCase(val, "running");
                vm.stopped = eqlIgnoreCase(val, "poweroff") or eqlIgnoreCase(val, "aborted");
            } else if (eqlIgnoreCase(kv.key, "VMStateChangeTime")) {
                vm.started.set(val);
            }
        }
    }
    return vm;
}

/// Returns VirtualBox VMs (empty when `VBoxManage` is not invoked externally).
pub fn vboxInfo(allocator: std.mem.Allocator): ![]VboxInfoData {
    return unsafe { allocator.alloc(VboxInfoData, 0) };
}
