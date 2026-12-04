// Source: crates.io/ipnet@2.12.2 (src/lib.rs)
/// Types for IPv4 and IPv6 network addresses.
///
/// This module provides types and useful methods for working with IPv4
/// and IPv6 network addresses, commonly called IP prefixes. `IpNet`,
/// `Ipv4Net`, and `Ipv6Net` build on `IpAddr`, `Ipv4Addr`, and `Ipv6Addr`.
///
/// ## Organization
///
/// - `IpNet` represents an IP network address, either IPv4 or IPv6.
/// - `Ipv4Net` and `Ipv6Net` are IPv4 and IPv6 CIDR network addresses.
/// - `IpSubnets`, `Ipv4Subnets`, and `Ipv6Subnets` are iterators generating the
///   smallest set of IP network addresses covering an inclusive IP address range
///   with a minimum prefix length.
/// - `IpAddrRange`, `Ipv4AddrRange`, and `Ipv6AddrRange` are double-ended
///   iterators over inclusive IP address ranges.
/// - `IpAdd`, `IpSub`, `IpBitAnd`, `IpBitOr`, `IpStep`, and `Contains` extend
///   `Ipv4Addr`, `Ipv6Addr`, and network types with saturating arithmetic,
///   bitwise masking, stepping, and containment checks.
/// - `ipMaskToPrefix`, `ipv4MaskToPrefix`, and `ipv6MaskToPrefix` convert
///   contiguous netmasks into CIDR prefix lengths.
/// - `serde` compact binary (5-byte / 17-byte) codecs and `schemars` 0.8/1.x
///   JSON Schema metadata are gated via `@cfg(...)`.

export {
    FEATURE_STD,
    FEATURE_SERDE,
    FEATURE_HEAPLESS,
    FEATURE_SCHEMARS08,
    FEATURE_SCHEMARS1,
    U32_MAX,
    U128_MAX,
    USIZE_MAX_VAL,
    Ipv4Addr,
    Ipv6Addr,
    IpAddrKind,
    IpAddr,
    saturatingAddU32,
    saturatingSubU32,
    saturatingAddU128,
    saturatingSubU128,
    IpAdd,
    IpSub,
    IpBitAnd,
    IpBitOr,
    IpStep,
    RangeSizeHint,
    Ipv4AddrRange,
    Ipv6AddrRange,
    IpAddrRange,
} from "./ipext.cp";

export {
    IpDisplay,
    PrefixLenError,
    leadingOnesU32,
    leadingZerosU32,
    trailingZerosU32,
    trailingOnesU32,
    leadingOnesU128,
    leadingZerosU128,
    trailingZerosU128,
    trailingOnesU128,
    ipv4NetmaskFromPrefix,
    ipv6NetmaskFromPrefix,
    ipv4MaskToPrefixU32,
    ipv6MaskToPrefixU128,
    ipv4MaskToPrefix,
    ipv6MaskToPrefix,
    ipMaskToPrefix,
} from "./mask.cp";

export {
    AddrParseError,
    ParsedIpv4Cidr,
    ParsedIpv6Cidr,
    ReadGroupsResult,
    Parser,
    parseIpv4,
    parseIpv6,
    parseIpAddr,
    parseIpv4CidrRaw,
    parseIpv6CidrRaw,
    ipnWriteU8Dec,
    ipnWriteU16Hex,
    formatIpv4,
    formatIpv6,
    formatIpAddr,
} from "./parser.cp";

export {
    Ipv4Net,
    Ipv6Net,
    IpNetKind,
    IpNet,
    Contains,
    nextIpv4Subnet,
    nextIpv6Subnet,
    Ipv4Subnets,
    Ipv6Subnets,
    IpSubnets,
    aggregateIpv4Nets,
    aggregateIpv6Nets,
    makeIpNetList,
    verifyIpv4Subnets,
    verifyIpv6Subnets,
    serializeIpv4NetCompact,
    deserializeIpv4NetCompact,
    serializeIpv6NetCompact,
    deserializeIpv6NetCompact,
    serializeIpNetCompact,
    deserializeIpNetCompact,
    JsonSchemaSpec,
    JsonSchema,
} from "./ipnet.cp";
