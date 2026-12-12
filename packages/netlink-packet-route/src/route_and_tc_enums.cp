// Typed Route, Neighbour, Rule, and TC enums & bitflag structs.
const std = @import("std");

pub const RouteProtocolKind = enum(u8) {
    unspec = 0,
    redirect = 1,
    kernel = 2,
    boot = 3,
    static_route = 4,
    gated = 8,
    ra = 9,
    mrt = 10,
    zebra = 11,
    bird = 12,
    dnrouted = 13,
    xorp = 14,
    ntk = 15,
    dhcp = 16,
    mrouted = 17,
    keepalived = 18,
    babel = 42,
    openr = 99,
    bgp = 186,
    isis = 187,
    ospf = 188,
    rip = 189,
    eigrp = 192,
    other = 255,

    pub static fn fromRaw(raw: u8): RouteProtocolKind {
        return switch (raw) {
            0 => .unspec,
            1 => .redirect,
            2 => .kernel,
            3 => .boot,
            4 => .static_route,
            8 => .gated,
            9 => .ra,
            10 => .mrt,
            11 => .zebra,
            12 => .bird,
            13 => .dnrouted,
            14 => .xorp,
            15 => .ntk,
            16 => .dhcp,
            17 => .mrouted,
            18 => .keepalived,
            42 => .babel,
            99 => .openr,
            186 => .bgp,
            187 => .isis,
            188 => .ospf,
            189 => .rip,
            192 => .eigrp,
            255 => .other,
            else => .other,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .unspec => "unspec",
            .redirect => "redirect",
            .kernel => "kernel",
            .boot => "boot",
            .static_route => "static_route",
            .gated => "gated",
            .ra => "ra",
            .mrt => "mrt",
            .zebra => "zebra",
            .bird => "bird",
            .dnrouted => "dnrouted",
            .xorp => "xorp",
            .ntk => "ntk",
            .dhcp => "dhcp",
            .mrouted => "mrouted",
            .keepalived => "keepalived",
            .babel => "babel",
            .openr => "openr",
            .bgp => "bgp",
            .isis => "isis",
            .ospf => "ospf",
            .rip => "rip",
            .eigrp => "eigrp",
            .other => "other",
        };
    }
};

pub const RouteScopeKind = enum(u8) {
    universe = 0,
    site = 200,
    link = 253,
    host = 254,
    nowhere = 255,

    pub static fn fromRaw(raw: u8): RouteScopeKind {
        return switch (raw) {
            0 => .universe,
            200 => .site,
            253 => .link,
            254 => .host,
            255 => .nowhere,
            else => .universe,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .universe => "universe",
            .site => "site",
            .link => "link",
            .host => "host",
            .nowhere => "nowhere",
        };
    }
};

pub const RouteTypeKind = enum(u8) {
    unspec = 0,
    unicast = 1,
    local = 2,
    broadcast = 3,
    anycast = 4,
    multicast = 5,
    blackhole = 6,
    unreachable_route = 7,
    prohibit = 8,
    throw_route = 9,
    nat = 10,
    xresolve = 11,

    pub static fn fromRaw(raw: u8): RouteTypeKind {
        return switch (raw) {
            0 => .unspec,
            1 => .unicast,
            2 => .local,
            3 => .broadcast,
            4 => .anycast,
            5 => .multicast,
            6 => .blackhole,
            7 => .unreachable_route,
            8 => .prohibit,
            9 => .throw_route,
            10 => .nat,
            11 => .xresolve,
            else => .unspec,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .unspec => "unspec",
            .unicast => "unicast",
            .local => "local",
            .broadcast => "broadcast",
            .anycast => "anycast",
            .multicast => "multicast",
            .blackhole => "blackhole",
            .unreachable_route => "unreachable",
            .prohibit => "prohibit",
            .throw_route => "throw_route",
            .nat => "nat",
            .xresolve => "xresolve",
        };
    }
};

pub const RoutePreferenceKind = enum(u8) {
    medium = 0,
    high = 1,
    low = 3,

    pub static fn fromRaw(raw: u8): RoutePreferenceKind {
        return switch (raw) {
            0 => .medium,
            1 => .high,
            3 => .low,
            else => .medium,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .medium => "medium",
            .high => "high",
            .low => "low",
        };
    }
};

pub const LwtEncapKind = enum(u16) {
    none = 0,
    mpls = 1,
    ip = 2,
    ila = 3,
    ip6 = 4,
    seg6 = 5,
    bpf = 6,
    seg6_local = 7,
    rpl = 8,
    ioam6 = 9,
    xfrm = 10,

    pub static fn fromRaw(raw: u16): LwtEncapKind {
        return switch (raw) {
            0 => .none,
            1 => .mpls,
            2 => .ip,
            3 => .ila,
            4 => .ip6,
            5 => .seg6,
            6 => .bpf,
            7 => .seg6_local,
            8 => .rpl,
            9 => .ioam6,
            10 => .xfrm,
            else => .none,
        };
    }

    pub fn toRaw(): u16 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .none => "none",
            .mpls => "mpls",
            .ip => "ip",
            .ila => "ila",
            .ip6 => "ip6",
            .seg6 => "seg6",
            .bpf => "bpf",
            .seg6_local => "seg6_local",
            .rpl => "rpl",
            .ioam6 => "ioam6",
            .xfrm => "xfrm",
        };
    }
};

pub struct RouteFlagsSet {
    bits: u32 = 0;

    pub const NOTIFY: u32 = 0x100;
    pub const CLONED: u32 = 0x200;
    pub const EQUALIZE: u32 = 0x400;
    pub const PREFIX: u32 = 0x800;
    pub const LOOKUP_TABLE: u32 = 0x1000;
    pub const FIB_MATCH: u32 = 0x2000;
    pub const OFFLOAD: u32 = 0x4000;
    pub const TRAP: u32 = 0x8000;
    pub const OFFLOAD_FAILED: u32 = 0x20000000;

    pub static fn empty(): RouteFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): RouteFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): RouteFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): RouteFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: RouteFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isNotify(): bool {
        return _.contains(NOTIFY);
    }

    pub fn isCloned(): bool {
        return _.contains(CLONED);
    }

    pub fn isEqualize(): bool {
        return _.contains(EQUALIZE);
    }

    pub fn isPrefix(): bool {
        return _.contains(PREFIX);
    }

    pub fn isLookupTable(): bool {
        return _.contains(LOOKUP_TABLE);
    }

    pub fn isFibMatch(): bool {
        return _.contains(FIB_MATCH);
    }

    pub fn isOffload(): bool {
        return _.contains(OFFLOAD);
    }

    pub fn isTrap(): bool {
        return _.contains(TRAP);
    }

    pub fn isOffloadFailed(): bool {
        return _.contains(OFFLOAD_FAILED);
    }
}

pub struct RouteNextHopFlagsSet {
    bits: u8 = 0;

    pub const DEAD: u8 = 1 << 0;
    pub const PERVASIVE: u8 = 1 << 1;
    pub const ONLINK: u8 = 1 << 2;
    pub const OFFLOAD: u8 = 1 << 3;
    pub const LINKDOWN: u8 = 1 << 4;
    pub const UNRESOLVED: u8 = 1 << 5;
    pub const TRAP: u8 = 1 << 6;

    pub static fn empty(): RouteNextHopFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u8): RouteNextHopFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u8 {
        return _.bits;
    }

    pub fn contains(mask: u8): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u8): RouteNextHopFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u8): RouteNextHopFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: RouteNextHopFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isDead(): bool {
        return _.contains(DEAD);
    }

    pub fn isPervasive(): bool {
        return _.contains(PERVASIVE);
    }

    pub fn isOnlink(): bool {
        return _.contains(ONLINK);
    }

    pub fn isOffload(): bool {
        return _.contains(OFFLOAD);
    }

    pub fn isLinkdown(): bool {
        return _.contains(LINKDOWN);
    }

    pub fn isUnresolved(): bool {
        return _.contains(UNRESOLVED);
    }

    pub fn isTrap(): bool {
        return _.contains(TRAP);
    }
}

pub struct NeighbourStateSet {
    bits: u16 = 0;

    pub const INCOMPLETE: u16 = 0x01;
    pub const REACHABLE: u16 = 0x02;
    pub const STALE: u16 = 0x04;
    pub const DELAY: u16 = 0x08;
    pub const PROBE: u16 = 0x10;
    pub const FAILED: u16 = 0x20;
    pub const NOARP: u16 = 0x40;
    pub const PERMANENT: u16 = 0x80;

    pub static fn empty(): NeighbourStateSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u16): NeighbourStateSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u16 {
        return _.bits;
    }

    pub fn contains(mask: u16): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u16): NeighbourStateSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u16): NeighbourStateSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: NeighbourStateSet): bool {
        return _.bits == other.bits;
    }

    pub fn isIncomplete(): bool {
        return _.contains(INCOMPLETE);
    }

    pub fn isReachable(): bool {
        return _.contains(REACHABLE);
    }

    pub fn isStale(): bool {
        return _.contains(STALE);
    }

    pub fn isDelay(): bool {
        return _.contains(DELAY);
    }

    pub fn isProbe(): bool {
        return _.contains(PROBE);
    }

    pub fn isFailed(): bool {
        return _.contains(FAILED);
    }

    pub fn isNoarp(): bool {
        return _.contains(NOARP);
    }

    pub fn isPermanent(): bool {
        return _.contains(PERMANENT);
    }
}

pub struct NeighbourFlagsSet {
    bits: u8 = 0;

    pub const USE: u8 = 0x01;
    pub const SELF: u8 = 0x02;
    pub const MASTER: u8 = 0x04;
    pub const PROXY: u8 = 0x08;
    pub const EXT_LEARNED: u8 = 0x10;
    pub const OFFLOADED: u8 = 0x20;
    pub const STICKY: u8 = 0x40;
    pub const ROUTER: u8 = 0x80;

    pub static fn empty(): NeighbourFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u8): NeighbourFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u8 {
        return _.bits;
    }

    pub fn contains(mask: u8): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u8): NeighbourFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u8): NeighbourFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: NeighbourFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isUse(): bool {
        return _.contains(USE);
    }

    pub fn isSelf(): bool {
        return _.contains(SELF);
    }

    pub fn isMaster(): bool {
        return _.contains(MASTER);
    }

    pub fn isProxy(): bool {
        return _.contains(PROXY);
    }

    pub fn isExtLearned(): bool {
        return _.contains(EXT_LEARNED);
    }

    pub fn isOffloaded(): bool {
        return _.contains(OFFLOADED);
    }

    pub fn isSticky(): bool {
        return _.contains(STICKY);
    }

    pub fn isRouter(): bool {
        return _.contains(ROUTER);
    }
}

pub struct NeighbourFlagsExtSet {
    bits: u32 = 0;

    pub const MANAGED: u32 = 1 << 0;
    pub const LOCKED: u32 = 1 << 1;

    pub static fn empty(): NeighbourFlagsExtSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): NeighbourFlagsExtSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): NeighbourFlagsExtSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): NeighbourFlagsExtSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: NeighbourFlagsExtSet): bool {
        return _.bits == other.bits;
    }

    pub fn isManaged(): bool {
        return _.contains(MANAGED);
    }

    pub fn isLocked(): bool {
        return _.contains(LOCKED);
    }
}

pub const RuleActionKind = enum(u8) {
    unspec = 0,
    to_table = 1,
    goto_rule = 2,
    nop = 3,
    blackhole = 6,
    unreachable_route = 7,
    prohibit = 8,

    pub static fn fromRaw(raw: u8): RuleActionKind {
        return switch (raw) {
            0 => .unspec,
            1 => .to_table,
            2 => .goto_rule,
            3 => .nop,
            6 => .blackhole,
            7 => .unreachable_route,
            8 => .prohibit,
            else => .unspec,
        };
    }

    pub fn toRaw(): u8 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .unspec => "unspec",
            .to_table => "to_table",
            .goto_rule => "goto_rule",
            .nop => "nop",
            .blackhole => "blackhole",
            .unreachable_route => "unreachable",
            .prohibit => "prohibit",
        };
    }
};

pub struct RuleFlagsSet {
    bits: u32 = 0;

    pub const PERMANENT: u32 = 0x01;
    pub const INVERT: u32 = 0x02;
    pub const UNRESOLVED: u32 = 0x04;
    pub const IIF_DETACHED: u32 = 0x08;
    pub const OIF_DETACHED: u32 = 0x10;
    pub const FIND_SADDR: u32 = 0x10000;

    pub static fn empty(): RuleFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): RuleFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): RuleFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): RuleFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: RuleFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isPermanent(): bool {
        return _.contains(PERMANENT);
    }

    pub fn isInvert(): bool {
        return _.contains(INVERT);
    }

    pub fn isUnresolved(): bool {
        return _.contains(UNRESOLVED);
    }

    pub fn isIifDetached(): bool {
        return _.contains(IIF_DETACHED);
    }

    pub fn isOifDetached(): bool {
        return _.contains(OIF_DETACHED);
    }

    pub fn isFindSaddr(): bool {
        return _.contains(FIND_SADDR);
    }
}

pub const TcActionVerdict = enum(i32) {
    unspec = -1,
    ok = 0,
    reclassify = 1,
    shot = 2,
    pipe = 3,
    stolen = 4,
    queued = 5,
    repeat = 6,
    redirect = 7,
    trap = 8,

    pub static fn fromRaw(raw: i32): TcActionVerdict {
        return switch (raw) {
            -1 => .unspec,
            0 => .ok,
            1 => .reclassify,
            2 => .shot,
            3 => .pipe,
            4 => .stolen,
            5 => .queued,
            6 => .repeat,
            7 => .redirect,
            8 => .trap,
            else => .unspec,
        };
    }

    pub fn toRaw(): i32 {
        return @intFromEnum(_);
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .unspec => "unspec",
            .ok => "ok",
            .reclassify => "reclassify",
            .shot => "shot",
            .pipe => "pipe",
            .stolen => "stolen",
            .queued => "queued",
            .repeat => "repeat",
            .redirect => "redirect",
            .trap => "trap",
        };
    }
};

pub struct StatsFilterMask {
    bits: u32 = 0;

    pub const LINK_64: u32 = 1 << 1;
    pub const LINK_XSTATS: u32 = 1 << 2;
    pub const LINK_XSTATS_SLAVE: u32 = 1 << 3;
    pub const LINK_OFFLOAD_XSTATS: u32 = 1 << 4;
    pub const AF_SPEC: u32 = 1 << 5;

    pub static fn empty(): StatsFilterMask {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): StatsFilterMask {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): StatsFilterMask {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): StatsFilterMask {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: StatsFilterMask): bool {
        return _.bits == other.bits;
    }

    pub fn isLink64(): bool {
        return _.contains(LINK_64);
    }

    pub fn isLinkXstats(): bool {
        return _.contains(LINK_XSTATS);
    }

    pub fn isLinkXstatsSlave(): bool {
        return _.contains(LINK_XSTATS_SLAVE);
    }

    pub fn isLinkOffloadXstats(): bool {
        return _.contains(LINK_OFFLOAD_XSTATS);
    }

    pub fn isAfSpec(): bool {
        return _.contains(AF_SPEC);
    }
}

pub struct PrefixFlagsSet {
    bits: u8 = 0;

    pub const ONLINK: u8 = 0x01;
    pub const AUTOCONF: u8 = 0x02;

    pub static fn empty(): PrefixFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u8): PrefixFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u8 {
        return _.bits;
    }

    pub fn contains(mask: u8): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u8): PrefixFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u8): PrefixFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: PrefixFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isOnlink(): bool {
        return _.contains(ONLINK);
    }

    pub fn isAutoconf(): bool {
        return _.contains(AUTOCONF);
    }
}

pub struct AddressFlagsSet {
    bits: u32 = 0;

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

    pub static fn empty(): AddressFlagsSet {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(raw: u32): AddressFlagsSet {
        return .{ .bits = raw };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): AddressFlagsSet {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): AddressFlagsSet {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn eql(other: AddressFlagsSet): bool {
        return _.bits == other.bits;
    }

    pub fn isSecondary(): bool {
        return _.contains(SECONDARY);
    }

    pub fn isNodad(): bool {
        return _.contains(NODAD);
    }

    pub fn isOptimistic(): bool {
        return _.contains(OPTIMISTIC);
    }

    pub fn isDadfailed(): bool {
        return _.contains(DADFAILED);
    }

    pub fn isHomeaddress(): bool {
        return _.contains(HOMEADDRESS);
    }

    pub fn isDeprecated(): bool {
        return _.contains(DEPRECATED);
    }

    pub fn isTentative(): bool {
        return _.contains(TENTATIVE);
    }

    pub fn isPermanent(): bool {
        return _.contains(PERMANENT);
    }

    pub fn isManagetempaddr(): bool {
        return _.contains(MANAGETEMPADDR);
    }

    pub fn isNoprefixroute(): bool {
        return _.contains(NOPREFIXROUTE);
    }

    pub fn isMcautojoin(): bool {
        return _.contains(MCAUTOJOIN);
    }

    pub fn isStablePrivacy(): bool {
        return _.contains(STABLE_PRIVACY);
    }
}
