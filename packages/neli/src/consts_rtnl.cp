// RTNetlink constants: RTM_*, AF_*, RT_SCOPE_*, RT_TABLE_*, RTPROT_*, RTN_*, ARPHRD_*,
// IFF_*, IFA_*, IFLA_*, RTA_*, NDA_*, NUD_*, NTF_*, TCA_*, FRA_* (mirrors neli/src/consts/rtnl.rs).
const std = @import("std");

/// RTNetlink message types (`RTM_*`).
pub const Rtm = struct {
    pub const NEWLINK: u16 = 16;
    pub const DELLINK: u16 = 17;
    pub const GETLINK: u16 = 18;
    pub const SETLINK: u16 = 19;

    pub const NEWADDR: u16 = 20;
    pub const DELADDR: u16 = 21;
    pub const GETADDR: u16 = 22;

    pub const NEWROUTE: u16 = 24;
    pub const DELROUTE: u16 = 25;
    pub const GETROUTE: u16 = 26;

    pub const NEWNEIGH: u16 = 28;
    pub const DELNEIGH: u16 = 29;
    pub const GETNEIGH: u16 = 30;

    pub const NEWRULE: u16 = 32;
    pub const DELRULE: u16 = 33;
    pub const GETRULE: u16 = 34;

    pub const NEWQDISC: u16 = 36;
    pub const DELQDISC: u16 = 37;
    pub const GETQDISC: u16 = 38;

    pub const NEWTCLASS: u16 = 40;
    pub const DELTCLASS: u16 = 41;
    pub const GETTCLASS: u16 = 42;

    pub const NEWTFILTER: u16 = 44;
    pub const DELTFILTER: u16 = 45;
    pub const GETTFILTER: u16 = 46;

    pub const NEWACTION: u16 = 48;
    pub const DELACTION: u16 = 49;
    pub const GETACTION: u16 = 50;

    pub const NEWPREFIX: u16 = 52;
    pub const GETMULTICAST: u16 = 58;
    pub const GETANYCAST: u16 = 62;

    pub const NEWNEIGHTBL: u16 = 64;
    pub const GETNEIGHTBL: u16 = 66;
    pub const SETNEIGHTBL: u16 = 67;

    pub const NEWNDUSEROPT: u16 = 68;
    pub const NEWADDRLABEL: u16 = 72;
    pub const DELADDRLABEL: u16 = 73;
    pub const GETADDRLABEL: u16 = 74;

    pub const GETDCB: u16 = 78;
    pub const SETDCB: u16 = 79;

    pub const NEWNETCONF: u16 = 80;
    pub const DELNETCONF: u16 = 81;
    pub const GETNETCONF: u16 = 82;

    pub const NEWMDB: u16 = 84;
    pub const DELMDB: u16 = 85;
    pub const GETMDB: u16 = 86;

    pub const NEWNSID: u16 = 88;
    pub const DELNSID: u16 = 89;
    pub const GETNSID: u16 = 90;

    pub const NEWSTATS: u16 = 92;
    pub const GETSTATS: u16 = 94;

    pub const NEWCACHEREPORT: u16 = 96;
    pub const NEWCHAIN: u16 = 100;
    pub const DELCHAIN: u16 = 101;
    pub const GETCHAIN: u16 = 102;
    pub const NEWNEXTHOP: u16 = 104;
    pub const DELNEXTHOP: u16 = 105;
    pub const GETNEXTHOP: u16 = 106;
    pub const NEWLINKPROP: u16 = 108;
    pub const DELLINKPROP: u16 = 109;
    pub const GETLINKPROP: u16 = 110;
    pub const NEWVLAN: u16 = 112;
    pub const DELVLAN: u16 = 113;
    pub const GETVLAN: u16 = 114;
};

/// Address families (`AF_*`).
pub const RtAddrFamily = struct {
    pub const UNSPEC: u8 = 0;
    pub const UNIX: u8 = 1;
    pub const INET: u8 = 2;
    pub const AX25: u8 = 3;
    pub const IPX: u8 = 4;
    pub const APPLETALK: u8 = 5;
    pub const NETROM: u8 = 6;
    pub const BRIDGE: u8 = 7;
    pub const ATMPVC: u8 = 8;
    pub const X25: u8 = 9;
    pub const INET6: u8 = 10;
    pub const ROSE: u8 = 11;
    pub const DECNET: u8 = 12;
    pub const NETBEUI: u8 = 13;
    pub const SECURITY: u8 = 14;
    pub const KEY: u8 = 15;
    pub const NETLINK: u8 = 16;
    pub const PACKET: u8 = 17;
    pub const MPLS: u8 = 28;
};

/// Route scopes (`RT_SCOPE_*`).
pub const RtScope = struct {
    pub const UNIVERSE: u8 = 0;
    pub const SITE: u8 = 200;
    pub const LINK: u8 = 253;
    pub const HOST: u8 = 254;
    pub const NOWHERE: u8 = 255;
};

/// Routing table identifiers (`RT_TABLE_*`).
pub const RtTable = struct {
    pub const UNSPEC: u8 = 0;
    pub const COMPAT: u8 = 252;
    pub const DEFAULT: u8 = 253;
    pub const MAIN: u8 = 254;
    pub const LOCAL: u8 = 255;
};

/// Route origin protocol (`RTPROT_*`).
pub const Rtprot = struct {
    pub const UNSPEC: u8 = 0;
    pub const REDIRECT: u8 = 1;
    pub const KERNEL: u8 = 2;
    pub const BOOT: u8 = 3;
    pub const STATIC: u8 = 4;
    pub const GATED: u8 = 8;
    pub const RA: u8 = 9;
    pub const MRT: u8 = 10;
    pub const ZEBRA: u8 = 11;
    pub const BIRD: u8 = 12;
    pub const DNROUTED: u8 = 13;
    pub const XORP: u8 = 14;
    pub const NTK: u8 = 15;
    pub const DHCP: u8 = 16;
    pub const MROUTED: u8 = 17;
    pub const KEEPALIVED: u8 = 18;
    pub const BABEL: u8 = 42;
    pub const OPENR: u8 = 99;
    pub const BGP: u8 = 186;
    pub const ISIS: u8 = 187;
    pub const OSPF: u8 = 188;
    pub const RIP: u8 = 189;
    pub const EIGRP: u8 = 192;
};

/// Route types (`RTN_*`).
pub const Rtn = struct {
    pub const UNSPEC: u8 = 0;
    pub const UNICAST: u8 = 1;
    pub const LOCAL: u8 = 2;
    pub const BROADCAST: u8 = 3;
    pub const ANYCAST: u8 = 4;
    pub const MULTICAST: u8 = 5;
    pub const BLACKHOLE: u8 = 6;
    pub const UNREACHABLE: u8 = 7;
    pub const PROHIBIT: u8 = 8;
    pub const THROW: u8 = 9;
    pub const NAT: u8 = 10;
    pub const XRESOLVE: u8 = 11;
};

/// Route message flags (`RTM_F_*`).
pub const RtmF = struct {
    pub const NOTIFY: u32 = 0x100;
    pub const CLONED: u32 = 0x200;
    pub const EQUALIZE: u32 = 0x400;
    pub const PREFIX: u32 = 0x800;
    pub const LOOKUP_TABLE: u32 = 0x1000;
    pub const FIB_MATCH: u32 = 0x2000;
    pub const OFFLOAD: u32 = 0x4000;
    pub const TRAP: u32 = 0x8000;
    pub const OFFLOAD_FAILED: u32 = 0x2000_0000;
};

/// Hardware interface types (`ARPHRD_*`).
pub const Arphrd = struct {
    pub const NETROM: u16 = 0;
    pub const ETHER: u16 = 1;
    pub const EETHER: u16 = 2;
    pub const AX25: u16 = 3;
    pub const PRONET: u16 = 4;
    pub const CHAOS: u16 = 5;
    pub const IEEE802: u16 = 6;
    pub const ARCNET: u16 = 7;
    pub const APPLETLK: u16 = 8;
    pub const DLCI: u16 = 15;
    pub const ATM: u16 = 19;
    pub const METRICOM: u16 = 23;
    pub const IEEE1394: u16 = 24;
    pub const EUI64: u16 = 27;
    pub const INFINIBAND: u16 = 32;
    pub const SLIP: u16 = 256;
    pub const CSLIP: u16 = 257;
    pub const PPP: u16 = 512;
    pub const TUNNEL: u16 = 768;
    pub const TUNNEL6: u16 = 769;
    pub const LOOPBACK: u16 = 772;
    pub const FDDI: u16 = 774;
    pub const SIT: u16 = 776;
    pub const IPGRE: u16 = 778;
    pub const IEEE80211: u16 = 801;
    pub const VOID: u16 = 0xFFFF;
    pub const NONE: u16 = 0xFFFE;
};

/// Network interface flags (`IFF_*`).
pub const Iff = struct {
    pub const UP: u32 = 1 << 0;
    pub const BROADCAST: u32 = 1 << 1;
    pub const DEBUG: u32 = 1 << 2;
    pub const LOOPBACK: u32 = 1 << 3;
    pub const POINTOPOINT: u32 = 1 << 4;
    pub const NOTRAILERS: u32 = 1 << 5;
    pub const RUNNING: u32 = 1 << 6;
    pub const NOARP: u32 = 1 << 7;
    pub const PROMISC: u32 = 1 << 8;
    pub const ALLMULTI: u32 = 1 << 9;
    pub const MASTER: u32 = 1 << 10;
    pub const SLAVE: u32 = 1 << 11;
    pub const MULTICAST: u32 = 1 << 12;
    pub const PORTSEL: u32 = 1 << 13;
    pub const AUTOMEDIA: u32 = 1 << 14;
    pub const DYNAMIC: u32 = 1 << 15;
    pub const LOWER_UP: u32 = 1 << 16;
    pub const DORMANT: u32 = 1 << 17;
    pub const ECHO: u32 = 1 << 18;
};

/// Interface address flags (`IFA_F_*`).
pub const IfaF = struct {
    pub const SECONDARY: u32 = 0x01;
    pub const NODAD: u32 = 0x02;
    pub const OPTIMISTIC: u32 = 0x04;
    pub const DADFAILED: u32 = 0x08;
    pub const HOMEADDRESS: u32 = 0x10;
    pub const DEPRECATED: u32 = 0x20;
    pub const TENTATIVE: u32 = 0x40;
    pub const PERMANENT: u32 = 0x80;
    pub const MANAGETEMPADDR: u32 = 0x100;
    pub const NOPREFIXROUTE: u32 = 0x200;
    pub const MCAUTOJOIN: u32 = 0x400;
    pub const STABLE_PRIVACY: u32 = 0x800;
};

/// Interface address attribute types (`IFA_*`).
pub const Ifa = struct {
    pub const UNSPEC: u16 = 0;
    pub const ADDRESS: u16 = 1;
    pub const LOCAL: u16 = 2;
    pub const LABEL: u16 = 3;
    pub const BROADCAST: u16 = 4;
    pub const ANYCAST: u16 = 5;
    pub const CACHEINFO: u16 = 6;
    pub const MULTICAST: u16 = 7;
    pub const FLAGS: u16 = 8;
    pub const RT_PRIORITY: u16 = 9;
    pub const TARGET_NETNSID: u16 = 10;
    pub const PROTO: u16 = 11;
};

/// Link attribute types (`IFLA_*`).
pub const Ifla = struct {
    pub const UNSPEC: u16 = 0;
    pub const ADDRESS: u16 = 1;
    pub const BROADCAST: u16 = 2;
    pub const IFNAME: u16 = 3;
    pub const MTU: u16 = 4;
    pub const LINK: u16 = 5;
    pub const QDISC: u16 = 6;
    pub const STATS: u16 = 7;
    pub const COST: u16 = 8;
    pub const PRIORITY: u16 = 9;
    pub const MASTER: u16 = 10;
    pub const WIRELESS: u16 = 11;
    pub const PROTINFO: u16 = 12;
    pub const TXQLEN: u16 = 13;
    pub const MAP: u16 = 14;
    pub const WEIGHT: u16 = 15;
    pub const OPERSTATE: u16 = 16;
    pub const LINKMODE: u16 = 17;
    pub const LINKINFO: u16 = 18;
    pub const NET_NS_PID: u16 = 19;
    pub const IFALIAS: u16 = 20;
    pub const NUM_VF: u16 = 21;
    pub const VFINFO_LIST: u16 = 22;
    pub const STATS64: u16 = 23;
    pub const VF_PORTS: u16 = 24;
    pub const PORT_SELF: u16 = 25;
    pub const AF_SPEC: u16 = 26;
    pub const GROUP: u16 = 27;
    pub const NET_NS_FD: u16 = 28;
    pub const EXT_MASK: u16 = 29;
    pub const PROMISCUITY: u16 = 30;
    pub const NUM_TX_QUEUES: u16 = 31;
    pub const NUM_RX_QUEUES: u16 = 32;
    pub const CARRIER: u16 = 33;
    pub const PHYS_PORT_ID: u16 = 34;
    pub const CARRIER_CHANGES: u16 = 35;
    pub const PHYS_SWITCH_ID: u16 = 36;
    pub const LINK_NETNSID: u16 = 37;
    pub const PHYS_PORT_NAME: u16 = 38;
    pub const PROTO_DOWN: u16 = 39;
    pub const GSO_MAX_SEGS: u16 = 40;
    pub const GSO_MAX_SIZE: u16 = 41;
    pub const PAD: u16 = 42;
    pub const XDP: u16 = 43;
    pub const EVENT: u16 = 44;
    pub const NEW_NETNSID: u16 = 45;
    pub const IF_NETNSID: u16 = 46;
    pub const CARRIER_UP_COUNT: u16 = 47;
    pub const CARRIER_DOWN_COUNT: u16 = 48;
    pub const NEW_IFINDEX: u16 = 49;
    pub const MIN_MTU: u16 = 50;
    pub const MAX_MTU: u16 = 51;
    pub const PROP_LIST: u16 = 52;
    pub const ALT_IFNAME: u16 = 53;
    pub const PERM_ADDRESS: u16 = 54;
};

/// Routing attribute types (`RTA_*`).
pub const Rta = struct {
    pub const UNSPEC: u16 = 0;
    pub const DST: u16 = 1;
    pub const SRC: u16 = 2;
    pub const IIF: u16 = 3;
    pub const OIF: u16 = 4;
    pub const GATEWAY: u16 = 5;
    pub const PRIORITY: u16 = 6;
    pub const PREFSRC: u16 = 7;
    pub const METRICS: u16 = 8;
    pub const MULTIPATH: u16 = 9;
    pub const FLOW: u16 = 11;
    pub const CACHEINFO: u16 = 12;
    pub const TABLE: u16 = 15;
    pub const MARK: u16 = 16;
    pub const MFC_STATS: u16 = 17;
    pub const VIA: u16 = 18;
    pub const NEWDST: u16 = 19;
    pub const PREF: u16 = 20;
    pub const ENCAP_TYPE: u16 = 21;
    pub const ENCAP: u16 = 22;
    pub const EXPIRES: u16 = 23;
    pub const PAD: u16 = 24;
    pub const UID: u16 = 25;
    pub const TTL_PROPAGATE: u16 = 26;
    pub const IP_PROTO: u16 = 27;
    pub const SPORT: u16 = 28;
    pub const DPORT: u16 = 29;
    pub const NH_ID: u16 = 30;
};

/// Neighbor discovery attribute types (`NDA_*`), states (`NUD_*`), and flags (`NTF_*`).
pub const Nda = struct {
    pub const UNSPEC: u16 = 0;
    pub const DST: u16 = 1;
    pub const LLADDR: u16 = 2;
    pub const CACHEINFO: u16 = 3;
    pub const PROBES: u16 = 4;
    pub const VLAN: u16 = 5;
    pub const PORT: u16 = 6;
    pub const VNI: u16 = 7;
    pub const IFINDEX: u16 = 8;
    pub const MASTER: u16 = 9;
    pub const LINK_NETNSID: u16 = 10;
    pub const SRC_VNI: u16 = 11;
    pub const PROTOCOL: u16 = 12;
    pub const NH_ID: u16 = 13;
    pub const FDB_EXT_ATTRS: u16 = 14;
    pub const FLAGS_EXT: u16 = 15;
};

pub const Nud = struct {
    pub const INCOMPLETE: u16 = 0x01;
    pub const REACHABLE: u16 = 0x02;
    pub const STALE: u16 = 0x04;
    pub const DELAY: u16 = 0x08;
    pub const PROBE: u16 = 0x10;
    pub const FAILED: u16 = 0x20;
    pub const NOARP: u16 = 0x40;
    pub const PERMANENT: u16 = 0x80;
    pub const NONE: u16 = 0x00;
};

pub const Ntf = struct {
    pub const USE: u8 = 0x01;
    pub const SELF: u8 = 0x02;
    pub const MASTER: u8 = 0x04;
    pub const PROXY: u8 = 0x08;
    pub const EXT_LEARNED: u8 = 0x10;
    pub const OFFLOADED: u8 = 0x20;
    pub const STICKY: u8 = 0x40;
    pub const ROUTER: u8 = 0x80;
};

/// Traffic control attribute types (`TCA_*`).
pub const Tca = struct {
    pub const UNSPEC: u16 = 0;
    pub const KIND: u16 = 1;
    pub const OPTIONS: u16 = 2;
    pub const STATS: u16 = 3;
    pub const XSTATS: u16 = 4;
    pub const RATE: u16 = 5;
    pub const FCNT: u16 = 6;
    pub const STATS2: u16 = 7;
    pub const STAB: u16 = 8;
    pub const PAD: u16 = 9;
    pub const DUMP_INVISIBLE: u16 = 10;
    pub const CHAIN: u16 = 11;
    pub const HW_OFFLOAD: u16 = 12;
    pub const INGRESS_BLOCK: u16 = 13;
    pub const EGRESS_BLOCK: u16 = 14;
};

/// RTNetlink multicast groups (`RTNLGRP_*`).
pub const RtnlGrp = struct {
    pub const NONE: u32 = 0;
    pub const LINK: u32 = 1;
    pub const NOTIFY: u32 = 2;
    pub const NEIGH: u32 = 3;
    pub const TC: u32 = 4;
    pub const IPV4_IFADDR: u32 = 5;
    pub const IPV4_MROUTE: u32 = 6;
    pub const IPV4_ROUTE: u32 = 7;
    pub const IPV4_RULE: u32 = 8;
    pub const IPV6_IFADDR: u32 = 9;
    pub const IPV6_MROUTE: u32 = 10;
    pub const IPV6_ROUTE: u32 = 11;
    pub const IPV6_IFINFO: u32 = 12;
    pub const IPV6_PREFIX: u32 = 18;
    pub const IPV6_RULE: u32 = 19;
    pub const ND_USEROPT: u32 = 20;
    pub const MPLS_ROUTE: u32 = 27;
    pub const NSID: u32 = 28;
    pub const NEXTHOP: u32 = 32;
};
