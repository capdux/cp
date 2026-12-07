// Type definitions for CP

import { IpAddr, NetIfa, NetIfaList, LocalIpError } from "./ip.cp";
import { AF_INET_VAL, AF_INET6_VAL, RT_SCOPE_UNIVERSE, netlinkListAfinetNetifasInfo, netlinkRouteLocalIp } from "./netlink.cp";
import { procfsReadIpv6Interfaces, procfsDefaultRouteIface } from "./procfs.cp";
export fn selectLocalIpv4(ifas: &[]NetIfa, preferred_iface: (&[]u8)?): IpAddr?;
export fn selectLocalIpv6(ifas: &[]NetIfa, preferred_iface: (&[]u8)?): IpAddr?;
export fn selectBroadcastIpv4(ifas: &[]NetIfa, pref_ip: IpAddr?): IpAddr?;
export fn list_afinet_netifas_info(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;
export fn list_afinet_netifas(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;
export fn local_ip(): IpAddr ! LocalIpError;
export fn local_ipv6(): IpAddr ! LocalIpError;
export fn local_broadcast_ip(): IpAddr ! LocalIpError;
export fn localIp(): IpAddr ! LocalIpError;
export fn localIpv6(): IpAddr ! LocalIpError;
export fn localBroadcastIp(): IpAddr ! LocalIpError;
export fn listAfinetNetifas(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;
export fn listAfinetNetifasInfo(alloc: std.mem.Allocator): NetIfaList ! LocalIpError;
