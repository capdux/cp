// OS-level network interface MAC address discovery and iterator.
// Mirrors `src/linux.rs`, `src/windows.rs`, `src/iter/mod.rs`, `src/iter/linux.rs`, `src/iter/windows.rs`.

const std = @import("std");
import { readFile } from "cap:sys";
import { MacAddress, MacAddressError } from "./index.cp";

/// Default Linux sysfs network interface directory.
pub const DEFAULT_SYSFS_NET_DIR: []const u8 = "/sys/class/net";

/// An interface entry pairing an OS interface name with its discovered MAC address.
pub struct InterfaceMac {
    pub name: []u8,
    pub address: MacAddress,
    pub is_loopback: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = _.name[0..0];
        }
    }
}

/// Parse the trimmed contents of a sysfs `/sys/class/net/<ifname>/address` file.
pub fn parseSysfsAddressContent(content: []const u8): MacAddress? {
    const trimmed = std.mem.trim(u8, content, " \t\r\n");
    if (trimmed.len == 0) {
        return null;
    }
    return MacAddress.parse(trimmed) catch null;
}

/// Check if an interface name is a standard loopback interface (`lo` / `lo0`).
pub fn isLoopbackName(name: []const u8): bool {
    return std.mem.eql(u8, name, "lo") || std.mem.eql(u8, name, "lo0");
}

/// Read the MAC address for a single interface under `sysfs_dir/<name>/address`.
pub fn readInterfaceMacFromDir(
    alloc: std.mem.Allocator,
    sysfs_dir: []const u8,
    name: []const u8,
): MacAddress? {
    const addr_path = std.fmt.allocPrint(alloc, "{s}/{s}/address", .{ sysfs_dir, name }) catch return null;
    defer { unsafe { alloc.free(addr_path); } }

    const content = readFile(alloc, addr_path) catch return null;
    defer { unsafe { alloc.free(content); } }

    return parseSysfsAddressContent(content);
}

/// Read optional `type` file under `sysfs_dir/<name>/type` (ARPHRD_LOOPBACK == 772).
fn readInterfaceIsLoopback(
    alloc: std.mem.Allocator,
    sysfs_dir: []const u8,
    name: []const u8,
    mac: MacAddress,
): bool {
    if (isLoopbackName(name)) {
        return true;
    }
    const type_path = std.fmt.allocPrint(alloc, "{s}/{s}/type", .{ sysfs_dir, name }) catch return mac.isNil();
    defer { unsafe { alloc.free(type_path); } }

    const content = readFile(alloc, type_path) catch return mac.isNil();
    defer { unsafe { alloc.free(content); } }

    const trimmed = std.mem.trim(u8, content, " \t\r\n");
    return std.mem.eql(u8, trimmed, "772");
}

/// Collect all network interfaces and their MAC addresses from a sysfs-compatible directory.
pub fn collectInterfacesFromDir(
    alloc: std.mem.Allocator,
    sysfs_dir: []const u8,
): std.ArrayList(InterfaceMac) ! MacAddressError {
    let list: std.ArrayList(InterfaceMac) = .empty;
    errdefer {
        for (i of 0..list.items.len) {
            list.items[i].deinit(alloc);
        }
        list.deinit(alloc);
    }

    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = std.Io.Dir.openDir(.cwd(), io, sysfs_dir, .{ .iterate = true }) catch {
        return MacAddressError.InternalError;
    };
    defer dir.close(io);

    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        if (entry.name.len == 0 || entry.name[0] == '.') {
            continue;
        }
        if (mac := readInterfaceMacFromDir(alloc, sysfs_dir, entry.name)) {
            const name_dup = unsafe { alloc.dupe(u8, entry.name) } catch return MacAddressError.InternalError;
            const loopback = readInterfaceIsLoopback(alloc, sysfs_dir, entry.name, mac);
            list.append(alloc, InterfaceMac {
                name: name_dup,
                address: mac,
                is_loopback: loopback,
            }) catch {
                unsafe { alloc.free(name_dup); }
                return MacAddressError.InternalError;
            };
        }
    }

    // Sort deterministically by interface name for reproducible iteration.
    if (list.items.len > 1) {
        let i: usize = 1;
        while (i < list.items.len) {
            const key = list.items[i];
            let j: usize = i;
            while (j > 0 && std.mem.order(u8, list.items[j - 1].name, key.name) == .gt) {
                list.items[j] = list.items[j - 1];
                j -= 1;
            }
            list.items[j] = key;
            i += 1;
        }
    }

    return list;
}

/// Retrieve the MAC address of the first non-loopback interface, or the named interface,
/// scanning `sysfs_dir`.
pub fn getMacFromDir(
    alloc: std.mem.Allocator,
    sysfs_dir: []const u8,
    name_opt: ([]const u8)?,
): (MacAddress?) ! MacAddressError {
    if (name := name_opt) {
        return readInterfaceMacFromDir(alloc, sysfs_dir, name);
    }

    let entries = try collectInterfacesFromDir(alloc, sysfs_dir);
    defer {
        for (i of 0..entries.items.len) {
            entries.items[i].deinit(alloc);
        }
        entries.deinit(alloc);
    }

    for (i of 0..entries.items.len) {
        const item = entries.items[i];
        if (!item.is_loopback && !item.address.isNil()) {
            return item.address;
        }
    }

    return null;
}

/// Retrieve the interface name matching a given MAC address under `sysfs_dir`.
pub fn getIfnameFromDir(
    alloc: std.mem.Allocator,
    sysfs_dir: []const u8,
    mac: MacAddress,
): (([]u8)?) ! MacAddressError {
    let entries = try collectInterfacesFromDir(alloc, sysfs_dir);
    defer {
        for (i of 0..entries.items.len) {
            entries.items[i].deinit(alloc);
        }
        entries.deinit(alloc);
    }

    for (i of 0..entries.items.len) {
        if (entries.items[i].address.eql(mac)) {
            const dup = unsafe { alloc.dupe(u8, entries.items[i].name) } catch return MacAddressError.InternalError;
            return dup;
        }
    }

    return null;
}

/// An iterator over all available MAC addresses on the system.
/// Mirrors `mac_address::MacAddressIterator`.
pub struct MacAddressIterator {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(InterfaceMac),
    index: usize,

    /// Create a new `MacAddressIterator` scanning the host OS network interfaces.
    pub static fn init(alloc: std.mem.Allocator): MacAddressIterator ! MacAddressError {
        return MacAddressIterator.initFromDir(alloc, DEFAULT_SYSFS_NET_DIR);
    }

    /// Create a `MacAddressIterator` scanning a specific sysfs-compatible directory.
    pub static fn initFromDir(
        alloc: std.mem.Allocator,
        sysfs_dir: []const u8,
    ): MacAddressIterator ! MacAddressError {
        const entries = try collectInterfacesFromDir(alloc, sysfs_dir);
        return MacAddressIterator {
            alloc: alloc,
            entries: entries,
            index: 0,
        };
    }

    /// Release all resources owned by the iterator.
    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    /// Advance the iterator and return the next `MacAddress`, or `null` when exhausted.
    pub fn next(*_): MacAddress? {
        if (_.index >= _.entries.items.len) {
            return null;
        }
        const mac = _.entries.items[_.index].address;
        _.index += 1;
        return mac;
    }

    /// Advance the iterator and return the next `InterfaceMac` (name + address).
    pub fn nextInterface(*_): InterfaceMac? {
        if (_.index >= _.entries.items.len) {
            return null;
        }
        const entry = _.entries.items[_.index];
        _.index += 1;
        return entry;
    }

    /// Return the total number of discovered interfaces.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Return the number of remaining unconsumed items.
    pub fn remaining(): usize {
        if (_.index >= _.entries.items.len) {
            return 0;
        }
        return _.entries.items.len - _.index;
    }

    /// Reset iteration cursor back to the beginning.
    pub fn reset(*_) {
        _.index = 0;
    }
}
