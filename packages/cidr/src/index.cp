// Source: crates.io/cidr@0.3.2 (https://github.com/stbuehler/rust-cidr, MIT) | Upstream LOC: 4582 -> CP LOC: 3674 (80.2%)
// IPv4/IPv6 CIDR networks, Inet host-in-network addresses, AnyIpCidr, InetPair,
// double-ended host/subnet iterators, compact binary encoding, and short-form parsers.
const std = @import("std");

import * as addr_mod from "./address.cp";
import * as err_mod from "./errors.cp";
import * as iter_mod from "./iterators.cp";
import * as v4_mod from "./cidr_v4.cp";
import * as v6_mod from "./cidr_v6.cp";
import * as comb_mod from "./cidr_combined.cp";
import * as inet_mod from "./inet.cp";
import * as pair_mod from "./inet_pair.cp";
import * as parse_mod from "./parsers.cp";
import * as bit_mod from "./bitstring.cp";
import * as route_mod from "./routing.cp";

pub const Family = addr_mod.Family;
pub const Ipv4Addr = addr_mod.Ipv4Addr;
pub const Ipv6Addr = addr_mod.Ipv6Addr;
pub const IpAddr = addr_mod.IpAddr;
pub const v4PrefixMask = addr_mod.v4PrefixMask;
pub const v4HostMask = addr_mod.v4HostMask;
pub const v6PrefixMask = addr_mod.v6PrefixMask;
pub const v6HostMask = addr_mod.v6HostMask;
pub const v4NetworkAddress = addr_mod.v4NetworkAddress;
pub const v4LastAddress = addr_mod.v4LastAddress;
pub const v4HasHostBits = addr_mod.v4HasHostBits;
pub const v6NetworkAddress = addr_mod.v6NetworkAddress;
pub const v6LastAddress = addr_mod.v6LastAddress;
pub const v6HasHostBits = addr_mod.v6HasHostBits;

pub const CidrError = err_mod.CidrError;
pub const NetworkLengthTooLongError = err_mod.NetworkLengthTooLongError;
pub const NetworkParseError = err_mod.NetworkParseError;
pub const InetTupleError = err_mod.InetTupleError;
pub const errorDescription = err_mod.errorDescription;

pub const Ipv4AddressIterator = iter_mod.Ipv4AddressIterator;
pub const Ipv6AddressIterator = iter_mod.Ipv6AddressIterator;
pub const IpAddressIterator = iter_mod.IpAddressIterator;
pub const Ipv4HostEntry = iter_mod.Ipv4HostEntry;
pub const Ipv4InetIterator = iter_mod.Ipv4InetIterator;
pub const Ipv6HostEntry = iter_mod.Ipv6HostEntry;
pub const Ipv6InetIterator = iter_mod.Ipv6InetIterator;
pub const Ipv4SubnetEntry = iter_mod.Ipv4SubnetEntry;
pub const Ipv4SubnetIterator = iter_mod.Ipv4SubnetIterator;
pub const Ipv6SubnetEntry = iter_mod.Ipv6SubnetEntry;
pub const Ipv6SubnetIterator = iter_mod.Ipv6SubnetIterator;

pub const Ipv4Cidr = v4_mod.Ipv4Cidr;
pub const Ipv6Cidr = v6_mod.Ipv6Cidr;
pub const IpCidr = comb_mod.IpCidr;
pub const AnyIpCidr = comb_mod.AnyIpCidr;

pub const Ipv4Inet = inet_mod.Ipv4Inet;
pub const Ipv6Inet = inet_mod.Ipv6Inet;
pub const IpInet = inet_mod.IpInet;

pub const Ipv4InetPair = pair_mod.Ipv4InetPair;
pub const Ipv6InetPair = pair_mod.Ipv6InetPair;
pub const IpInetPair = pair_mod.IpInetPair;

pub const ShortIpv4Result = parse_mod.ShortIpv4Result;
pub const parseShortIpv4 = parse_mod.parseShortIpv4;
pub const parseShortIpv4Cidr = parse_mod.parseShortIpv4Cidr;
pub const parseShortIpv4CidrIgnoreHostbits = parse_mod.parseShortIpv4CidrIgnoreHostbits;
pub const parseShortIpv4Inet = parse_mod.parseShortIpv4Inet;
pub const parseShortIpCidr = parse_mod.parseShortIpCidr;
pub const parseShortAnyIpCidr = parse_mod.parseShortAnyIpCidr;
pub const parseShortIpInet = parse_mod.parseShortIpInet;
pub const parseInetAddr = parse_mod.parseInetAddr;
pub const parseCidrWith = parse_mod.parseCidrWith;
pub const parseInetWith = parse_mod.parseInetWith;
pub const parseInetAddrCidr = parse_mod.parseInetAddrCidr;
pub const parseInetAddrInet = parse_mod.parseInetAddrInet;
pub const summarizeIpv4Range = parse_mod.summarizeIpv4Range;
pub const summarizeIpv6Range = parse_mod.summarizeIpv6Range;

pub const v4GetBit = bit_mod.v4GetBit;
pub const v4SetBit = bit_mod.v4SetBit;
pub const v4FlipBit = bit_mod.v4FlipBit;
pub const v4CommonPrefixLen = bit_mod.v4CommonPrefixLen;
pub const v4CidrSharedPrefixLen = bit_mod.v4CidrSharedPrefixLen;
pub const v4CidrSharedPrefix = bit_mod.v4CidrSharedPrefix;
pub const v4CidrClip = bit_mod.v4CidrClip;
pub const v4CidrAppendBit = bit_mod.v4CidrAppendBit;
pub const v4CidrLeftChild = bit_mod.v4CidrLeftChild;
pub const v4CidrRightChild = bit_mod.v4CidrRightChild;
pub const v4CidrSibling = bit_mod.v4CidrSibling;
pub const v4CidrAreSiblings = bit_mod.v4CidrAreSiblings;
pub const v4CidrGetBit = bit_mod.v4CidrGetBit;
pub const v4CidrIsPrefixOf = bit_mod.v4CidrIsPrefixOf;
pub const v4CidrNextAdjacent = bit_mod.v4CidrNextAdjacent;
pub const v4CidrPrevAdjacent = bit_mod.v4CidrPrevAdjacent;

pub const v6GetBit = bit_mod.v6GetBit;
pub const v6SetBit = bit_mod.v6SetBit;
pub const v6FlipBit = bit_mod.v6FlipBit;
pub const v6CommonPrefixLen = bit_mod.v6CommonPrefixLen;
pub const v6CidrSharedPrefixLen = bit_mod.v6CidrSharedPrefixLen;
pub const v6CidrSharedPrefix = bit_mod.v6CidrSharedPrefix;
pub const v6CidrClip = bit_mod.v6CidrClip;
pub const v6CidrAppendBit = bit_mod.v6CidrAppendBit;
pub const v6CidrLeftChild = bit_mod.v6CidrLeftChild;
pub const v6CidrRightChild = bit_mod.v6CidrRightChild;
pub const v6CidrSibling = bit_mod.v6CidrSibling;
pub const v6CidrAreSiblings = bit_mod.v6CidrAreSiblings;
pub const v6CidrGetBit = bit_mod.v6CidrGetBit;
pub const v6CidrIsPrefixOf = bit_mod.v6CidrIsPrefixOf;
pub const v6CidrNextAdjacent = bit_mod.v6CidrNextAdjacent;

pub const ipv4RangeToCidrs = route_mod.ipv4RangeToCidrs;
pub const ipv6RangeToCidrs = route_mod.ipv6RangeToCidrs;
pub const aggregateIpv4Cidrs = route_mod.aggregateIpv4Cidrs;
pub const aggregateIpv6Cidrs = route_mod.aggregateIpv6Cidrs;
pub const excludeIpv4Cidr = route_mod.excludeIpv4Cidr;
pub const excludeIpv6Cidr = route_mod.excludeIpv6Cidr;
pub const longestPrefixMatchV4 = route_mod.longestPrefixMatchV4;
pub const longestPrefixMatchV6 = route_mod.longestPrefixMatchV6;
