# get-port-please@3.2.0 (Agent Quickref)

> Get an available TCP port to listen | License: MIT
> Import: `import { ... } from "get-port-please";` | Full types: `src/index.d.cp`

## Functions
- `export fn isUnsafePort(port: u16): bool;`
- `export fn isSafePort(port: u16): bool;`
- `export fn logVerbose(verbose: bool, msg: &[]u8);`
- `export fn generateRange(alloc: std.mem.Allocator, start_port: u16, end_port: u16): []u16 ! GetPortError;`
- `export fn isValidHostname(hostname: &[]u8): bool;`
- `export fn validateHostname(hostname: (&[]u8)?, is_public: bool, verbose: bool): (&[]u8)?;`
- `export fn fmtOnHost(alloc: std.mem.Allocator, hostname: (&[]u8)?): []u8 ! GetPortError;`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn parseHostToIpv4(host: (&[]u8)?): Ipv4Addr?;`
- `export fn tryPort(port: u16, host: (&[]u8)?): u16?;`
- `export fn getLocalHosts(alloc: std.mem.Allocator, additional: &[](&[]u8)?): [](&[]u8)? ! GetPortError;`
- `export fn findPort(ports: &[]u16, host: (&[]u8)?): u16?;`
- `export fn checkPortHosts(port: u16, hosts: &[](&[]u8)?, verbose: bool): u16?;`
- `export fn checkPort(port: u16, host: (&[]u8)?, verbose: bool): u16?;`
- `export fn getRandomPort(host: (&[]u8)?): u16 ! GetPortError;`
- `export fn parseEnvPort(): u16?;`
- `export fn getPort(alloc: std.mem.Allocator, user_opts: GetPortOptions): u16 ! GetPortError;`
- `export fn waitForPort(port: u16, opts: WaitForPortOptions): void ! GetPortError;`
- `export fn getSocketAddress(alloc: std.mem.Allocator, opts: SocketAddressOptions): []u8 ! GetPortError;`
- `export fn cleanSocket(path: &[]u8);`
- `export fn isSocketSupported(alloc: std.mem.Allocator): bool;`
