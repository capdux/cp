// Type definitions for CP

import { isAlpha, isDigit } from "cap:ascii";
import { startsWithBytes } from "cap:bin";
import { Ipv4Addr } from "cap:net";
export fn isUnsafePort(port: u16): bool;
export fn isSafePort(port: u16): bool;
export error GetPortError { UnableToFindPort, UnableToFindRandomPort, TimeoutWaitingForPort, InvalidPort, OutOfMemory }

export class GetPortOptions {
    port: u16?,
    ports: &[]u16,
    port_range: [2]u16?,
    alternative_port_range: [2]u16?,
    host: (&[]u8)?,
    is_public: bool,
    random: bool?,
    verbose: bool,
}

export class WaitForPortOptions {
    host: (&[]u8)?,
    delay_ms: u64,
    retries: usize,
}

export class SocketAddressOptions {
    name: &[]u8,
    pid: bool,
    random: bool,
}

export fn logVerbose(verbose: bool, msg: &[]u8);
export fn generateRange(alloc: std.mem.Allocator, start_port: u16, end_port: u16): []u16 ! GetPortError;
export fn isValidHostname(hostname: &[]u8): bool;
export fn validateHostname(hostname: (&[]u8)?, is_public: bool, verbose: bool): (&[]u8)?;
export fn fmtOnHost(alloc: std.mem.Allocator, hostname: (&[]u8)?): []u8 ! GetPortError;
export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;
export fn parseHostToIpv4(host: (&[]u8)?): Ipv4Addr?;
export fn tryPort(port: u16, host: (&[]u8)?): u16?;
export fn getLocalHosts(alloc: std.mem.Allocator, additional: &[](&[]u8)?): [](&[]u8)? ! GetPortError;
export fn findPort(ports: &[]u16, host: (&[]u8)?): u16?;
export fn checkPortHosts(port: u16, hosts: &[](&[]u8)?, verbose: bool): u16?;
export fn checkPort(port: u16, host: (&[]u8)?, verbose: bool): u16?;
export fn getRandomPort(host: (&[]u8)?): u16 ! GetPortError;
export fn parseEnvPort(): u16?;
export fn getPort(alloc: std.mem.Allocator, user_opts: GetPortOptions): u16 ! GetPortError;
export fn waitForPort(port: u16, opts: WaitForPortOptions): void ! GetPortError;
export fn getSocketAddress(alloc: std.mem.Allocator, opts: SocketAddressOptions): []u8 ! GetPortError;
export fn cleanSocket(path: &[]u8);
export fn isSocketSupported(alloc: std.mem.Allocator): bool;
