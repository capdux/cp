// Source: crates.io/net2@0.2.39 (https://github.com/deprecrated/net2-rs, MIT/Apache-2.0) | Upstream LOC: 2761 -> CP LOC: 2284 (82.7%)
// Extensions to standard networking types with TcpBuilder, UdpBuilder, and POSIX socket options.
// Pure CP port of crates.io/net2@0.2.39.

export {
    Net2Error,
    rcErr,
    errnoFromRc,
    mapErrno,
    int2bool,
    int2usize,
    htons,
    ntohs,
    htonl,
    ntohl,
    ShutdownHow,
    Duration,
    SocketAddrV4,
    SocketAddrV6,
    SocketAddrKind,
    SocketAddr,
} from "./utils.cp";

export {
    SOL_SOCKET,
    IPPROTO_IP,
    IPPROTO_TCP,
    IPPROTO_IPV6,
    SO_REUSEADDR,
    SO_ERROR,
    SO_BROADCAST,
    SO_SNDBUF,
    SO_RCVBUF,
    SO_KEEPALIVE,
    SO_LINGER,
    SO_REUSEPORT,
    SO_RCVTIMEO,
    SO_SNDTIMEO,
    SO_MARK,
    TCP_NODELAY,
    TCP_KEEPIDLE,
    TCP_KEEPINTVL,
    TCP_KEEPCNT,
    TCP_QUICKACK,
    IP_TTL,
    IP_MULTICAST_IF,
    IP_MULTICAST_TTL,
    IP_MULTICAST_LOOP,
    IP_ADD_MEMBERSHIP,
    IP_DROP_MEMBERSHIP,
    IPV6_UNICAST_HOPS,
    IPV6_MULTICAST_IF,
    IPV6_MULTICAST_HOPS,
    IPV6_MULTICAST_LOOP,
    IPV6_ADD_MEMBERSHIP,
    IPV6_DROP_MEMBERSHIP,
    IPV6_V6ONLY,
    MSG_PEEK,
    CLinger,
    CTimeval,
    CIpMreq,
    CIpv6Mreq,
    setOptInt,
    getOptInt,
    setOptBool,
    getOptBool,
    setLingerOpt,
    getLingerOpt,
    setTimeoutOpt,
    getTimeoutOpt,
    setNonblockingFd,
    isNonblockingFd,
    dupSocketFd,
    takeSocketError,
} from "./sockopts.cp";

export {
    RecvFromResult,
    AcceptResult,
    RawSocket,
} from "./socket.cp";

export {
    TcpAcceptResult,
    TcpStream,
    TcpListener,
    TcpBuilder,
} from "./tcp.cp";

export {
    UdpSocket,
    UdpBuilder,
} from "./udp.cp";

export {
    UnixTcpBuilderExt,
    UnixUdpBuilderExt,
    UnixTcpStreamExt,
    TcpStreamExt,
    TcpListenerExt,
    UdpSocketExt,
} from "./unix.cp";

export {
    POLLIN,
    POLLOUT,
    POLLERR,
    POLLHUP,
    POLLNVAL,
    PlatformKind,
    PollReadiness,
    pollSocketReady,
    pollManySockets,
    SocketPair,
    SocketOptionSnapshot,
} from "./sys.cp";

export {
    TcpKeepaliveConfig,
    SocketProfile,
    resolveSocketAddrs,
    connectFirstAvailable,
    bindReusableTcpListener,
    bindReusableUdpSocket,
} from "./ext.cp";
