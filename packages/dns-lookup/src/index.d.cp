// Type definitions for CP

import { NI_NUMERICHOST, NI_NUMERICSERV, NI_NOFQDN, NI_NAMEREQD, NI_DGRAM, AI_PASSIVE, AI_CANONNAME, AI_NUMERICHOST, AI_V4MAPPED, AI_ALL, AI_ADDRCONFIG, AI_NUMERICSERV, SockType, Protocol, AddrFamily, IpAddr } from "./types.cp";
import { LookupErrorKind, LookupError, gaiStrError } from "./err.cp";
import { getHostname, getHostnameBuf } from "./hostname.cp";
import { AddrInfoHints, AddrInfo, AddrInfoIter, sockaddrToSocketAddress, socketAddressToSockaddr, freeAddrInfoSlice, getaddrinfo } from "./addrinfo.cp";
import { NameInfo, getnameinfo } from "./nameinfo.cp";
import { lookupHost, lookupHostV4, lookupHostV6, lookupAddr } from "./lookup.cp";
