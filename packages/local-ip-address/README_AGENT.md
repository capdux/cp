# local-ip-address@0.6.15 (Agent Quickref)

> Retrieve local machine IPv4/IPv6 addresses, broadcast IP, and network interface tables via Linux Netlink (RTNETLINK) and procfs for CP | License: MIT OR Apache-2.0
> Import: `import { ... } from "local-ip-address";` | Full types: `src/index.d.cp`

## Functions
- `export fn selectLocalIpv4(ifas: &[]NetIfa, preferred_iface: (&[]u8)?): IpAddr?;`
- `export fn selectLocalIpv6(ifas: &[]NetIfa, preferred_iface: (&[]u8)?): IpAddr?;`
- `export fn selectBroadcastIpv4(ifas: &[]NetIfa, pref_ip: IpAddr?): IpAddr?;`
- `export fn list_afinet_netifas_info(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;`
- `export fn list_afinet_netifas(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;`
- `export fn local_ip(): IpAddr ! LocalIpError;`
- `export fn local_ipv6(): IpAddr ! LocalIpError;`
- `export fn local_broadcast_ip(): IpAddr ! LocalIpError;`
- `export fn localIp(): IpAddr ! LocalIpError;`
- `export fn localIpv6(): IpAddr ! LocalIpError;`
- `export fn localBroadcastIp(): IpAddr ! LocalIpError;`
- `export fn listAfinetNetifas(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;`
- `export fn listAfinetNetifasInfo(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;`
