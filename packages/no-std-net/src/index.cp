// Source: crates.io/no-std-net@0.6.0 (https://github.com/dunmatt/no-std-net, MIT) | Upstream LOC: 3543 -> CP LOC: 2894 (81.7%)
// packages/no-std-net/src/index.cp

export {
    Ipv4Addr,
    IPV4_LOCALHOST,
    IPV4_UNSPECIFIED,
    IPV4_BROADCAST,
} from "./ipv4.cp";

export {
    Ipv6MulticastScope,
    Ipv6Addr,
    ipv4ToIpv6Compatible,
    ipv4ToIpv6Mapped,
    IPV6_LOCALHOST,
    IPV6_UNSPECIFIED,
} from "./ipv6.cp";

export {
    IpAddr,
} from "./ip.cp";

export {
    SocketAddrV4,
    SocketAddrV6,
    SocketAddr,
    SocketAddrIter,
} from "./addr.cp";

export {
    AddrParseError,
    AddrKind,
    IpParser,
    parseIpv4Addr,
    parseIpv6Addr,
    parseIpAddr,
    parseSocketAddrV4,
    parseSocketAddrV6,
    parseSocketAddr,
} from "./parser.cp";

export {
    CodecError,
    SerDisplay,
    serializeIpv4Human,
    serializeIpv4Binary,
    deserializeIpv4Human,
    deserializeIpv4Binary,
    serializeIpv6Human,
    serializeIpv6Binary,
    deserializeIpv6Human,
    deserializeIpv6Binary,
    serializeIpHuman,
    serializeIpBinary,
    deserializeIpHuman,
    deserializeIpBinary,
    serializeSocketV4Human,
    serializeSocketV4Binary,
    deserializeSocketV4Human,
    deserializeSocketV4Binary,
    serializeSocketV6Human,
    serializeSocketV6Binary,
    deserializeSocketV6Human,
    deserializeSocketV6Binary,
    serializeSocketHuman,
    serializeSocketBinary,
    deserializeSocketHuman,
    deserializeSocketBinary,
} from "./serde.cp";

export {
    PrefixLenError,
    Ipv4Net,
    Ipv4HostIter,
    Ipv6Net,
    IpNet,
} from "./cidr.cp";

export {
    AddressScope,
    SpecialPurposeInfo,
    classifyIpv4,
    classifyIpv6,
    classifyIp,
    formatIpv4Ptr,
    formatIpv6Ptr,
    formatIpPtr,
    ipv4Next,
    ipv4Prev,
    ipv4SaturatingAdd,
    ipv4SaturatingSub,
    ipv6Next,
    ipv6Prev,
    resolveSocketAddrStr,
    resolveIpPort,
    resolveIpv4Port,
    resolveIpv6Port,
} from "./registry.cp";

export {
    Ipv4AddrRange,
    Ipv6AddrRange,
} from "./range.cp";
