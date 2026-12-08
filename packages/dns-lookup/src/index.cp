// Source: crates.io/dns-lookup@4.0.2 (https://github.com/keeperofdakeys/dns-lookup/, MIT OR Apache-2.0) | Upstream LOC: 1013 -> CP LOC: 890 (87.9%)
//
// Native DNS lookup wrapper around libc `getaddrinfo`, `getnameinfo`, and `gethostname`.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 (lib.rs, types.rs, err.rs, hostname.rs, addrinfo.rs, nameinfo.rs, lookup.rs).

import {
    NI_NUMERICHOST,
    NI_NUMERICSERV,
    NI_NOFQDN,
    NI_NAMEREQD,
    NI_DGRAM,
    AI_PASSIVE,
    AI_CANONNAME,
    AI_NUMERICHOST,
    AI_V4MAPPED,
    AI_ALL,
    AI_ADDRCONFIG,
    AI_NUMERICSERV,
    SockType,
    Protocol,
    AddrFamily,
    IpAddr,
} from "./types.cp";
import {
    LookupErrorKind,
    LookupError,
    gaiStrError,
} from "./err.cp";
import {
    getHostname,
    getHostnameBuf,
} from "./hostname.cp";
import {
    AddrInfoHints,
    AddrInfo,
    AddrInfoIter,
    sockaddrToSocketAddress,
    socketAddressToSockaddr,
    freeAddrInfoSlice,
    getaddrinfo,
} from "./addrinfo.cp";
import {
    NameInfo,
    getnameinfo,
} from "./nameinfo.cp";
import {
    lookupHost,
    lookupHostV4,
    lookupHostV6,
    lookupAddr,
} from "./lookup.cp";

export {
    NI_NUMERICHOST,
    NI_NUMERICSERV,
    NI_NOFQDN,
    NI_NAMEREQD,
    NI_DGRAM,
    AI_PASSIVE,
    AI_CANONNAME,
    AI_NUMERICHOST,
    AI_V4MAPPED,
    AI_ALL,
    AI_ADDRCONFIG,
    AI_NUMERICSERV,
    SockType,
    Protocol,
    AddrFamily,
    IpAddr,
    LookupErrorKind,
    LookupError,
    gaiStrError,
    getHostname,
    getHostnameBuf,
    AddrInfoHints,
    AddrInfo,
    AddrInfoIter,
    sockaddrToSocketAddress,
    socketAddressToSockaddr,
    freeAddrInfoSlice,
    getaddrinfo,
    NameInfo,
    getnameinfo,
    lookupHost,
    lookupHostV4,
    lookupHostV6,
    lookupAddr,
};
