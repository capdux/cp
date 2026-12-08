// Type definitions for CP

import { IFF_UP, IFF_BROADCAST, IFF_DEBUG, IFF_LOOPBACK, IFF_POINTOPOINT, IFF_NOTRAILERS, IFF_RUNNING, IFF_NOARP, IFF_PROMISC, IFF_ALLMULTI, IFF_MULTICAST, IFF_LOWER_UP, IFF_DORMANT, IfOperStatus, MacAddr, IpAddr, ipv4Eql, ipv6Eql, Ifv4Addr, Ifv6Addr, IfAddr, Interface, IfChangeKind, IfChangeType, freeInterfaces, freeChanges } from "./types.cp";
import { ipv4NetmaskFromPrefix, ipv6NetmaskFromPrefix, ipv4PrefixFromNetmask, ipv6PrefixFromNetmask, ipv4Broadcast, toIpAddr, toMac, parseSockaddrInBytes, parseSockaddrIn6Bytes, parseSockaddrLlBytes, parseSockaddrDlBytes } from "./sockaddr.cp";
import { NLMSG_HDR_LEN, NLMSG_NOOP, NLMSG_ERROR, NLMSG_DONE, NLM_F_REQUEST, NLM_F_DUMP_INTR, NLM_F_DUMP, RTM_NEWLINK, RTM_GETLINK, RTM_NEWADDR, RTM_GETADDR, IFINFOMSG_LEN, IFADDRMSG_LEN, IFLA_ADDRESS, IFLA_IFNAME, IFLA_MTU, IFLA_OPERSTATE, IFA_ADDRESS, IFA_LOCAL, IFA_LABEL, IFA_BROADCAST, RTNLGRP_LINK, nlAlign4, NlMsgHdr, RtAttr, RtAttrIter, NlMsg, NlMsgIter, NetlinkLink, NetlinkAddr, parseLinkPayload, parseAddrPayload, buildDumpRequest, DumpOutcome, NetlinkSocket } from "./netlink.cp";
import { IfAddrsOptions, operStatusFromFlags, isP2pFromFlags, buildInterfacesFromDump, getIfAddrsWithOptions, getIfAddrs, ifNameToIndex } from "./posix.cp";
import { diffInterfaces, PosixIfChangeNotifier, IfChangeNotifier } from "./notifier.cp";
import { Ipv4Prefix, Ipv6Prefix, ResolvedV4Mask, resolveIpv4Prefix, resolveIpv6Prefix, findByName, findByIndex, countOperUp, countIpv4, countIpv6, hasLoopback, formatInterfaceSummary } from "./prefix.cp";
