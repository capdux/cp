// Typed LinkLayerType (ARPHRD_*), LinkFlags (IFF_*), Bridge/Bond/VLAN/MacVlan/IpVlan enums.
const std = @import("std");

pub const LinkLayerType = enum(u16) {
    netrom = 0,
    ether = 1,
    eether = 2,
    ax25 = 3,
    pronet = 4,
    chaos = 5,
    ieee802 = 6,
    arcnet = 7,
    appletlk = 8,
    dlci = 15,
    atm = 19,
    metricom = 23,
    ieee1394 = 24,
    eui64 = 27,
    infiniband = 32,
    slip = 256,
    cslip = 257,
    slip6 = 258,
    cslip6 = 259,
    rsrvd = 260,
    adapt = 264,
    rose = 270,
    x25 = 271,
    hwx25 = 272,
    can = 280,
    mctp = 290,
    ppp = 512,
    cisco = 513,
    lapb = 516,
    ddcmp = 517,
    rawhdlc = 518,
    rawip = 519,
    tunnel = 768,
    tunnel6 = 769,
    frad = 770,
    skip = 771,
    loopback = 772,
    localtlk = 773,
    fddi = 774,
    bif = 775,
    sit = 776,
    ipddp = 777,
    ipgre = 778,
    pimreg = 779,
    hippi = 780,
    ash = 781,
    econet = 782,
    irda = 783,
    fcpp = 784,
    fcal = 785,
    fcpl = 786,
    fcfabric = 787,
    ieee802_tr = 800,
    ieee80211 = 801,
    ieee80211_prism = 802,
    ieee80211_radiotap = 803,
    ieee802154 = 804,
    ieee802154_monitor = 805,
    phonet = 820,
    phonet_pipe = 821,
    caif = 822,
    ip6gre = 823,
    netlink = 824,
    sixlowpan = 825,
    vsockmon = 826,
    void_type = 65535,
    none = 65534,

    pub static fn fromRaw(raw: u16): LinkLayerType {
        return switch (raw) {
            0 => .netrom,
            1 => .ether,
            2 => .eether,
            3 => .ax25,
            4 => .pronet,
            5 => .chaos,
            6 => .ieee802,
            7 => .arcnet,
            8 => .appletlk,
            15 => .dlci,
            19 => .atm,
            23 => .metricom,
            24 => .ieee1394,
            27 => .eui64,
            32 => .infiniband,
            256 => .slip,
            257 => .cslip,
            258 => .slip6,
            259 => .cslip6,
            260 => .rsrvd,
            264 => .adapt,
            270 => .rose,
            271 => .x25,
            272 => .hwx25,
            280 => .can,
            290 => .mctp,
            512 => .ppp,
            513 => .cisco,
            516 => .lapb,
            517 => .ddcmp,
            518 => .rawhdlc,
            519 => .rawip,
            768 => .tunnel,
            769 => .tunnel6,
            770 => .frad,
            771 => .skip,
            772 => .loopback,
            773 => .localtlk,
            774 => .fddi,
            775 => .bif,
            776 => .sit,
            777 => .ipddp,
            778 => .ipgre,
            779 => .pimreg,
            780 => .hippi,
            781 => .ash,
            782 => .econet,
            783 => .irda,
            784 => .fcpp,
            785 => .fcal,
            786 => .fcpl,
            787 => .fcfabric,
            800 => .ieee802_tr,
            801 => .ieee80211,
            802 => .ieee80211_prism,
            803 => .ieee80211_radiotap,
            804 => .ieee802154,
            805 => .ieee802154_monitor,
            820 => .phonet,
            821 => .phonet_pipe,
            822 => .caif,
            823 => .ip6gre,
            824 => .netlink,
            825 => .sixlowpan,
            826 => .vsockmon,
            65535 => .void_type,
            65534 => .none,
            else => .none,
        };
    }

    pub fn toRaw(): u16 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .netrom => "netrom",
            .ether => "ether",
            .eether => "eether",
            .ax25 => "ax25",
            .pronet => "pronet",
            .chaos => "chaos",
            .ieee802 => "ieee802",
            .arcnet => "arcnet",
            .appletlk => "appletlk",
            .dlci => "dlci",
            .atm => "atm",
            .metricom => "metricom",
            .ieee1394 => "ieee1394",
            .eui64 => "eui64",
            .infiniband => "infiniband",
            .slip => "slip",
            .cslip => "cslip",
            .slip6 => "slip6",
            .cslip6 => "cslip6",
            .rsrvd => "rsrvd",
            .adapt => "adapt",
            .rose => "rose",
            .x25 => "x25",
            .hwx25 => "hwx25",
            .can => "can",
            .mctp => "mctp",
            .ppp => "ppp",
            .cisco => "cisco",
            .lapb => "lapb",
            .ddcmp => "ddcmp",
            .rawhdlc => "rawhdlc",
            .rawip => "rawip",
            .tunnel => "tunnel",
            .tunnel6 => "tunnel6",
            .frad => "frad",
            .skip => "skip",
            .loopback => "loopback",
            .localtlk => "localtlk",
            .fddi => "fddi",
            .bif => "bif",
            .sit => "sit",
            .ipddp => "ipddp",
            .ipgre => "ipgre",
            .pimreg => "pimreg",
            .hippi => "hippi",
            .ash => "ash",
            .econet => "econet",
            .irda => "irda",
            .fcpp => "fcpp",
            .fcal => "fcal",
            .fcpl => "fcpl",
            .fcfabric => "fcfabric",
            .ieee802_tr => "ieee802_tr",
            .ieee80211 => "ieee80211",
            .ieee80211_prism => "ieee80211_prism",
            .ieee80211_radiotap => "ieee80211_radiotap",
            .ieee802154 => "ieee802154",
            .ieee802154_monitor => "ieee802154_monitor",
            .phonet => "phonet",
            .phonet_pipe => "phonet_pipe",
            .caif => "caif",
            .ip6gre => "ip6gre",
            .netlink => "netlink",
            .sixlowpan => "sixlowpan",
            .vsockmon => "vsockmon",
            .void_type => "void_type",
            .none => "none",
        };
    }
};

pub struct LinkFlags {
    bits: u32 = 0;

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
    pub const CONTROLLER: u32 = 1 << 10;
    pub const PORT: u32 = 1 << 11;
    pub const MULTICAST: u32 = 1 << 12;
    pub const PORTSEL: u32 = 1 << 13;
    pub const AUTOMEDIA: u32 = 1 << 14;
    pub const DYNAMIC: u32 = 1 << 15;
    pub const LOWER_UP: u32 = 1 << 16;
    pub const DORMANT: u32 = 1 << 17;
    pub const ECHO: u32 = 1 << 18;

    pub static fn empty(): LinkFlags {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): LinkFlags {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): LinkFlags {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): LinkFlags {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: LinkFlags): bool {
        return _.bits == other.bits;
    }

    pub fn isUp(): bool {
        return _.contains(UP);
    }

    pub fn isBroadcast(): bool {
        return _.contains(BROADCAST);
    }

    pub fn isDebug(): bool {
        return _.contains(DEBUG);
    }

    pub fn isLoopback(): bool {
        return _.contains(LOOPBACK);
    }

    pub fn isPointopoint(): bool {
        return _.contains(POINTOPOINT);
    }

    pub fn isNotrailers(): bool {
        return _.contains(NOTRAILERS);
    }

    pub fn isRunning(): bool {
        return _.contains(RUNNING);
    }

    pub fn isNoarp(): bool {
        return _.contains(NOARP);
    }

    pub fn isPromisc(): bool {
        return _.contains(PROMISC);
    }

    pub fn isAllmulti(): bool {
        return _.contains(ALLMULTI);
    }

    pub fn isController(): bool {
        return _.contains(CONTROLLER);
    }

    pub fn isPort(): bool {
        return _.contains(PORT);
    }

    pub fn isMulticast(): bool {
        return _.contains(MULTICAST);
    }

    pub fn isPortsel(): bool {
        return _.contains(PORTSEL);
    }

    pub fn isAutomedia(): bool {
        return _.contains(AUTOMEDIA);
    }

    pub fn isDynamic(): bool {
        return _.contains(DYNAMIC);
    }

    pub fn isLowerUp(): bool {
        return _.contains(LOWER_UP);
    }

    pub fn isDormant(): bool {
        return _.contains(DORMANT);
    }

    pub fn isEcho(): bool {
        return _.contains(ECHO);
    }
}

pub const BridgePortStateKind = enum(u8) {
    disabled = 0,
    listening = 1,
    learning = 2,
    forwarding = 3,
    blocking = 4,

    pub static fn fromRaw(raw: u8): BridgePortStateKind {
        return switch (raw) {
            0 => .disabled,
            1 => .listening,
            2 => .learning,
            3 => .forwarding,
            4 => .blocking,
            else => .disabled,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .disabled => "disabled",
            .listening => "listening",
            .learning => "learning",
            .forwarding => "forwarding",
            .blocking => "blocking",
        };
    }
};

pub const BridgeStpStateKind = enum(u32) {
    disabled = 0,
    kernel_stp = 1,
    user_stp = 2,

    pub static fn fromRaw(raw: u32): BridgeStpStateKind {
        return switch (raw) {
            0 => .disabled,
            1 => .kernel_stp,
            2 => .user_stp,
            else => .disabled,
        };
    }

    pub fn toRaw(): u32 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .disabled => "disabled",
            .kernel_stp => "kernel_stp",
            .user_stp => "user_stp",
        };
    }
};

pub const BondModeKind = enum(u8) {
    balance_rr = 0,
    active_backup = 1,
    balance_xor = 2,
    broadcast = 3,
    ieee8023ad = 4,
    balance_tlb = 5,
    balance_alb = 6,

    pub static fn fromRaw(raw: u8): BondModeKind {
        return switch (raw) {
            0 => .balance_rr,
            1 => .active_backup,
            2 => .balance_xor,
            3 => .broadcast,
            4 => .ieee8023ad,
            5 => .balance_tlb,
            6 => .balance_alb,
            else => .balance_rr,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .balance_rr => "balance_rr",
            .active_backup => "active_backup",
            .balance_xor => "balance_xor",
            .broadcast => "broadcast",
            .ieee8023ad => "ieee8023ad",
            .balance_tlb => "balance_tlb",
            .balance_alb => "balance_alb",
        };
    }
};

pub const BondXmitHashKind = enum(u8) {
    layer2 = 0,
    layer34 = 1,
    layer23 = 2,
    encap23 = 3,
    encap34 = 4,
    vlan_srcmac = 5,

    pub static fn fromRaw(raw: u8): BondXmitHashKind {
        return switch (raw) {
            0 => .layer2,
            1 => .layer34,
            2 => .layer23,
            3 => .encap23,
            4 => .encap34,
            5 => .vlan_srcmac,
            else => .layer2,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .layer2 => "layer2",
            .layer34 => "layer34",
            .layer23 => "layer23",
            .encap23 => "encap23",
            .encap34 => "encap34",
            .vlan_srcmac => "vlan_srcmac",
        };
    }
};

pub const BondLacpRateKind = enum(u8) {
    slow = 0,
    fast = 1,

    pub static fn fromRaw(raw: u8): BondLacpRateKind {
        return switch (raw) {
            0 => .slow,
            1 => .fast,
            else => .slow,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .slow => "slow",
            .fast => "fast",
        };
    }
};

pub const MacVlanModeKind = enum(u32) {
    private_mode = 1,
    vepa = 2,
    bridge = 4,
    passthru = 8,
    source = 16,

    pub static fn fromRaw(raw: u32): MacVlanModeKind {
        return switch (raw) {
            1 => .private_mode,
            2 => .vepa,
            4 => .bridge,
            8 => .passthru,
            16 => .source,
            else => .vepa,
        };
    }

    pub fn toRaw(): u32 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .private_mode => "private_mode",
            .vepa => "vepa",
            .bridge => "bridge",
            .passthru => "passthru",
            .source => "source",
        };
    }
};

pub const IpVlanModeKind = enum(u16) {
    l2 = 0,
    l3 = 1,
    l3s = 2,

    pub static fn fromRaw(raw: u16): IpVlanModeKind {
        return switch (raw) {
            0 => .l2,
            1 => .l3,
            2 => .l3s,
            else => .l3,
        };
    }

    pub fn toRaw(): u16 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .l2 => "l2",
            .l3 => "l3",
            .l3s => "l3s",
        };
    }
};

pub struct IpVlanFlagsSet {
    bits: u16 = 0;

    pub const PRIVATE: u16 = 1 << 0;
    pub const VEPA: u16 = 1 << 1;

    pub static fn empty(): IpVlanFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u16): IpVlanFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u16 {
        return _.bits;
    }

    pub fn contains(mask: u16): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u16): IpVlanFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u16): IpVlanFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: IpVlanFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isPrivate(): bool {
        return _.contains(PRIVATE);
    }

    pub fn isVepa(): bool {
        return _.contains(VEPA);
    }
}

pub struct VlanFlagsSet {
    bits: u32 = 0;

    pub const REORDER_HDR: u32 = 1 << 0;
    pub const GVRP: u32 = 1 << 1;
    pub const LOOSE_BINDING: u32 = 1 << 2;
    pub const MVRP: u32 = 1 << 3;
    pub const BRIDGE_BINDING: u32 = 1 << 4;

    pub static fn empty(): VlanFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): VlanFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): VlanFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): VlanFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: VlanFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isReorderHdr(): bool {
        return _.contains(REORDER_HDR);
    }

    pub fn isGvrp(): bool {
        return _.contains(GVRP);
    }

    pub fn isLooseBinding(): bool {
        return _.contains(LOOSE_BINDING);
    }

    pub fn isMvrp(): bool {
        return _.contains(MVRP);
    }

    pub fn isBridgeBinding(): bool {
        return _.contains(BRIDGE_BINDING);
    }
}

pub struct BridgeVlanFlagsSet {
    bits: u16 = 0;

    pub const MASTER: u16 = 1 << 0;
    pub const PVID: u16 = 1 << 1;
    pub const UNTAGGED: u16 = 1 << 2;
    pub const RANGE_BEGIN: u16 = 1 << 3;
    pub const RANGE_END: u16 = 1 << 4;
    pub const BCAST_FLOOD: u16 = 1 << 5;
    pub const GLOBAL_MCAST_SNOOP: u16 = 1 << 6;
    pub const TUNNEL_INFO: u16 = 1 << 7;

    pub static fn empty(): BridgeVlanFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u16): BridgeVlanFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u16 {
        return _.bits;
    }

    pub fn contains(mask: u16): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u16): BridgeVlanFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u16): BridgeVlanFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: BridgeVlanFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isMaster(): bool {
        return _.contains(MASTER);
    }

    pub fn isPvid(): bool {
        return _.contains(PVID);
    }

    pub fn isUntagged(): bool {
        return _.contains(UNTAGGED);
    }

    pub fn isRangeBegin(): bool {
        return _.contains(RANGE_BEGIN);
    }

    pub fn isRangeEnd(): bool {
        return _.contains(RANGE_END);
    }

    pub fn isBcastFlood(): bool {
        return _.contains(BCAST_FLOOD);
    }

    pub fn isGlobalMcastSnoop(): bool {
        return _.contains(GLOBAL_MCAST_SNOOP);
    }

    pub fn isTunnelInfo(): bool {
        return _.contains(TUNNEL_INFO);
    }
}

pub const LinkEventKind = enum(u32) {
    unknown = 0,
    reseed = 1,
    feat_change = 2,
    bonding_failover = 3,
    notify_peers = 4,
    igmp_resend = 5,
    bonding_options = 6,

    pub static fn fromRaw(raw: u32): LinkEventKind {
        return switch (raw) {
            0 => .unknown,
            1 => .reseed,
            2 => .feat_change,
            3 => .bonding_failover,
            4 => .notify_peers,
            5 => .igmp_resend,
            6 => .bonding_options,
            else => .unknown,
        };
    }

    pub fn toRaw(): u32 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .unknown => "unknown",
            .reseed => "reseed",
            .feat_change => "feat_change",
            .bonding_failover => "bonding_failover",
            .notify_peers => "notify_peers",
            .igmp_resend => "igmp_resend",
            .bonding_options => "bonding_options",
        };
    }
};

pub const MacSecCipherId = enum(u64) {
    gcm_aes_128 = 36242102291529729,
    gcm_aes_256 = 36242102291529730,
    gcm_aes_xpn_128 = 36242102291529731,
    gcm_aes_xpn_256 = 36242102291529732,

    pub static fn fromRaw(raw: u64): MacSecCipherId {
        return switch (raw) {
            36242102291529729 => .gcm_aes_128,
            36242102291529730 => .gcm_aes_256,
            36242102291529731 => .gcm_aes_xpn_128,
            36242102291529732 => .gcm_aes_xpn_256,
            else => .gcm_aes_128,
        };
    }

    pub fn toRaw(): u64 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .gcm_aes_128 => "gcm_aes_128",
            .gcm_aes_256 => "gcm_aes_256",
            .gcm_aes_xpn_128 => "gcm_aes_xpn_128",
            .gcm_aes_xpn_256 => "gcm_aes_xpn_256",
        };
    }
};
