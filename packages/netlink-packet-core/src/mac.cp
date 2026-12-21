// Ethernet protocol numbers (ETH_P_*), as defined by Linux include/uapi/linux/if_ether.h.
// Mirrors crates.io/netlink-packet-core@0.9.0 src/mac.rs.

const std = @import("std");

// Ethernet II ethertypes
pub const ETH_P_LOOP: u16 = 0x0060;
pub const ETH_P_PUP: u16 = 0x0200;
pub const ETH_P_PUPAT: u16 = 0x0201;
pub const ETH_P_TSN: u16 = 0x22F0;
pub const ETH_P_ERSPAN2: u16 = 0x22EB;
pub const ETH_P_IP: u16 = 0x0800;
pub const ETH_P_X25: u16 = 0x0805;
pub const ETH_P_ARP: u16 = 0x0806;
pub const ETH_P_BPQ: u16 = 0x08FF;
pub const ETH_P_IEEEPUP: u16 = 0x0A00;
pub const ETH_P_IEEEPUPAT: u16 = 0x0A01;
pub const ETH_P_BATMAN: u16 = 0x4305;
pub const ETH_P_DEC: u16 = 0x6000;
pub const ETH_P_DNA_DL: u16 = 0x6001;
pub const ETH_P_DNA_RC: u16 = 0x6002;
pub const ETH_P_DNA_RT: u16 = 0x6003;
pub const ETH_P_LAT: u16 = 0x6004;
pub const ETH_P_DIAG: u16 = 0x6005;
pub const ETH_P_CUST: u16 = 0x6006;
pub const ETH_P_SCA: u16 = 0x6007;
pub const ETH_P_TEB: u16 = 0x6558;
pub const ETH_P_RARP: u16 = 0x8035;
pub const ETH_P_ATALK: u16 = 0x809B;
pub const ETH_P_AARP: u16 = 0x80F3;
pub const ETH_P_8021Q: u16 = 0x8100;
pub const ETH_P_ERSPAN: u16 = 0x88BE;
pub const ETH_P_IPX: u16 = 0x8137;
pub const ETH_P_IPV6: u16 = 0x86DD;
pub const ETH_P_PAUSE: u16 = 0x8808;
pub const ETH_P_SLOW: u16 = 0x8809;
pub const ETH_P_WCCP: u16 = 0x883E;
pub const ETH_P_MPLS_UC: u16 = 0x8847;
pub const ETH_P_MPLS_MC: u16 = 0x8848;
pub const ETH_P_ATMMPOA: u16 = 0x884C;
pub const ETH_P_PPP_DISC: u16 = 0x8863;
pub const ETH_P_PPP_SES: u16 = 0x8864;
pub const ETH_P_LINK_CTL: u16 = 0x886C;
pub const ETH_P_ATMFATE: u16 = 0x8884;
pub const ETH_P_PAE: u16 = 0x888E;
pub const ETH_P_PROFINET: u16 = 0x8892;
pub const ETH_P_REALTEK: u16 = 0x8899;
pub const ETH_P_AOE: u16 = 0x88A2;
pub const ETH_P_ETHERCAT: u16 = 0x88A4;
pub const ETH_P_8021AD: u16 = 0x88A8;
pub const ETH_P_802_EX1: u16 = 0x88B5;
pub const ETH_P_MXLGSW: u16 = 0x88C3;
pub const ETH_P_PREAUTH: u16 = 0x88C7;
pub const ETH_P_TIPC: u16 = 0x88CA;
pub const ETH_P_LLDP: u16 = 0x88CC;
pub const ETH_P_MRP: u16 = 0x88E3;
pub const ETH_P_MACSEC: u16 = 0x88E5;
pub const ETH_P_8021AH: u16 = 0x88E7;
pub const ETH_P_MVRP: u16 = 0x88F5;
pub const ETH_P_1588: u16 = 0x88F7;
pub const ETH_P_NCSI: u16 = 0x88F8;
pub const ETH_P_PRP: u16 = 0x88FB;
pub const ETH_P_CFM: u16 = 0x8902;
pub const ETH_P_FCOE: u16 = 0x8906;
pub const ETH_P_IBOE: u16 = 0x8915;
pub const ETH_P_TDLS: u16 = 0x890D;
pub const ETH_P_FIP: u16 = 0x8914;
pub const ETH_P_80221: u16 = 0x8917;
pub const ETH_P_HSR: u16 = 0x892F;
pub const ETH_P_NSH: u16 = 0x894F;
pub const ETH_P_LOOPBACK: u16 = 0x9000;
pub const ETH_P_QINQ1: u16 = 0x9100;
pub const ETH_P_QINQ2: u16 = 0x9200;
pub const ETH_P_QINQ3: u16 = 0x9300;
pub const ETH_P_YT921X: u16 = 0x9988;
pub const ETH_P_EDSA: u16 = 0xDADA;
pub const ETH_P_DSA_8021Q: u16 = 0xDADB;
pub const ETH_P_DSA_A5PSW: u16 = 0xE001;
pub const ETH_P_IFE: u16 = 0xED3E;
pub const ETH_P_AF_IUCV: u16 = 0xFBFB;

// Non-DIX types
pub const ETH_P_802_3: u16 = 0x0001;
pub const ETH_P_AX25: u16 = 0x0002;
pub const ETH_P_ALL: u16 = 0x0003;
pub const ETH_P_802_2: u16 = 0x0004;
pub const ETH_P_SNAP: u16 = 0x0005;
pub const ETH_P_DDCMP: u16 = 0x0006;
pub const ETH_P_WAN_PPP: u16 = 0x0007;
pub const ETH_P_PPP_MP: u16 = 0x0008;
pub const ETH_P_LOCALTALK: u16 = 0x0009;
pub const ETH_P_CAN: u16 = 0x000C;
pub const ETH_P_CANFD: u16 = 0x000D;
pub const ETH_P_CANXL: u16 = 0x000E;
pub const ETH_P_PPPTALK: u16 = 0x0010;
pub const ETH_P_TR_802_2: u16 = 0x0011;
pub const ETH_P_MOBITEX: u16 = 0x0015;
pub const ETH_P_CONTROL: u16 = 0x0016;
pub const ETH_P_IRDA: u16 = 0x0017;
pub const ETH_P_ECONET: u16 = 0x0018;
pub const ETH_P_HDLC: u16 = 0x0019;
pub const ETH_P_ARCNET: u16 = 0x001A;
pub const ETH_P_DSA: u16 = 0x001B;
pub const ETH_P_TRAILER: u16 = 0x001C;
pub const ETH_P_PHONET: u16 = 0x00F5;
pub const ETH_P_IEEE802154: u16 = 0x00F6;
pub const ETH_P_CAIF: u16 = 0x00F7;
pub const ETH_P_XDSA: u16 = 0x00F8;
pub const ETH_P_MAP: u16 = 0x00F9;
pub const ETH_P_MCTP: u16 = 0x00FA;

/// Represents a Linux Ethernet protocol identifier (`ETH_P_*` or an unknown 16-bit value).
pub struct EthernetProtocol {
    code: u16;

    pub static fn fromU16(raw: u16): EthernetProtocol {
        return .{ .code = raw };
    }

    pub fn value(): u16 {
        return _.code;
    }

    pub fn eql(other: EthernetProtocol): bool {
        return _.code == other.code;
    }

    /// Returns the canonical Linux name for known Ethernet protocols, or `null` for unknown values.
    pub fn name(): ([]const u8)? {
        switch (_.code) {
            ETH_P_LOOP => return "loop",
            ETH_P_PUP => return "pup",
            ETH_P_PUPAT => return "pupat",
            ETH_P_TSN => return "tsn",
            ETH_P_ERSPAN2 => return "erspan2",
            ETH_P_IP => return "ip",
            ETH_P_X25 => return "x25",
            ETH_P_ARP => return "arp",
            ETH_P_BPQ => return "bpq",
            ETH_P_IEEEPUP => return "ieeepup",
            ETH_P_IEEEPUPAT => return "ieeepupat",
            ETH_P_BATMAN => return "batman",
            ETH_P_DEC => return "dec",
            ETH_P_DNA_DL => return "dna_dl",
            ETH_P_DNA_RC => return "dna_rc",
            ETH_P_DNA_RT => return "dna_rt",
            ETH_P_LAT => return "lat",
            ETH_P_DIAG => return "diag",
            ETH_P_CUST => return "cust",
            ETH_P_SCA => return "sca",
            ETH_P_TEB => return "teb",
            ETH_P_RARP => return "rarp",
            ETH_P_ATALK => return "atalk",
            ETH_P_AARP => return "aarp",
            ETH_P_8021Q => return "8021q",
            ETH_P_ERSPAN => return "erspan",
            ETH_P_IPX => return "ipx",
            ETH_P_IPV6 => return "ipv6",
            ETH_P_PAUSE => return "pause",
            ETH_P_SLOW => return "slow",
            ETH_P_WCCP => return "wccp",
            ETH_P_MPLS_UC => return "mpls_uc",
            ETH_P_MPLS_MC => return "mpls_mc",
            ETH_P_ATMMPOA => return "atmmpoa",
            ETH_P_PPP_DISC => return "ppp_disc",
            ETH_P_PPP_SES => return "ppp_ses",
            ETH_P_LINK_CTL => return "link_ctl",
            ETH_P_ATMFATE => return "atmfate",
            ETH_P_PAE => return "pae",
            ETH_P_PROFINET => return "profinet",
            ETH_P_REALTEK => return "realtek",
            ETH_P_AOE => return "aoe",
            ETH_P_ETHERCAT => return "ethercat",
            ETH_P_8021AD => return "8021ad",
            ETH_P_802_EX1 => return "802_ex1",
            ETH_P_MXLGSW => return "mxl_gsw",
            ETH_P_PREAUTH => return "preauth",
            ETH_P_TIPC => return "tipc",
            ETH_P_LLDP => return "lldp",
            ETH_P_MRP => return "mrp",
            ETH_P_MACSEC => return "macsec",
            ETH_P_8021AH => return "8021ah",
            ETH_P_MVRP => return "mvrp",
            ETH_P_1588 => return "1588",
            ETH_P_NCSI => return "ncsi",
            ETH_P_PRP => return "prp",
            ETH_P_CFM => return "cfm",
            ETH_P_FCOE => return "fcoe",
            ETH_P_IBOE => return "iboe",
            ETH_P_TDLS => return "tdls",
            ETH_P_FIP => return "fip",
            ETH_P_80221 => return "80221",
            ETH_P_HSR => return "hsr",
            ETH_P_NSH => return "nsh",
            ETH_P_LOOPBACK => return "loopback",
            ETH_P_QINQ1 => return "qinq1",
            ETH_P_QINQ2 => return "qinq2",
            ETH_P_QINQ3 => return "qinq3",
            ETH_P_YT921X => return "yt921x",
            ETH_P_EDSA => return "edsa",
            ETH_P_DSA_8021Q => return "dsa_8021q",
            ETH_P_DSA_A5PSW => return "dsa_a5psw",
            ETH_P_IFE => return "ife",
            ETH_P_AF_IUCV => return "af_iucv",
            ETH_P_802_3 => return "802_3",
            ETH_P_AX25 => return "ax25",
            ETH_P_ALL => return "all",
            ETH_P_802_2 => return "802_2",
            ETH_P_SNAP => return "snap",
            ETH_P_DDCMP => return "ddcmp",
            ETH_P_WAN_PPP => return "wan_ppp",
            ETH_P_PPP_MP => return "ppp_mp",
            ETH_P_LOCALTALK => return "localtalk",
            ETH_P_CAN => return "can",
            ETH_P_CANFD => return "canfd",
            ETH_P_CANXL => return "canxl",
            ETH_P_PPPTALK => return "ppptalk",
            ETH_P_TR_802_2 => return "tr_802_2",
            ETH_P_MOBITEX => return "mobitex",
            ETH_P_CONTROL => return "control",
            ETH_P_IRDA => return "irda",
            ETH_P_ECONET => return "econet",
            ETH_P_HDLC => return "hdlc",
            ETH_P_ARCNET => return "arcnet",
            ETH_P_DSA => return "dsa",
            ETH_P_TRAILER => return "trailer",
            ETH_P_PHONET => return "phonet",
            ETH_P_IEEE802154 => return "ieee802154",
            ETH_P_CAIF => return "caif",
            ETH_P_XDSA => return "xdsa",
            ETH_P_MAP => return "map",
            ETH_P_MCTP => return "mctp",
            else => return null,
        }
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8)! {
        if (n := _.name()) {
            return unsafe { allocator.dupe(u8, n) };
        }
        return std.fmt.allocPrint(allocator, "0x{x}", .{_.code});
    }
}
