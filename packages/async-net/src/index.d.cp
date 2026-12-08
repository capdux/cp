// Type definitions for CP

import { Ipv4Addr, Ipv6Addr, AddressFamily } from "cap:net";
import { Shutdown, SocketAddrV4, SocketAddrV6, SocketAddrKind, SocketAddr, parseIpv6Octets, socketAddrFromStorage, ResolvedAddrs, resolve, resolveHostPort, setFdNonblocking, pollFd } from "./addr.cp";
import { TcpAccepted, TcpListener, TcpIncoming, TcpStream } from "./tcp.cp";
import { UdpRecvResult, UdpSocket } from "./udp.cp";
import { UnixSocketAddr, UnixAccepted, UnixStreamPair, UnixDatagramPair, UnixRecvResult, UnixListener, UnixIncoming, UnixStream, UnixDatagram } from "./unix.cp";
import { AddrSpecKind, AddrSpec, TcpReadHalf, TcpWriteHalf, TcpSplitHalves, splitTcpStream, tcpReadToEnd, tcpReadLine, UnixReadHalf, UnixWriteHalf, UnixSplitHalves, splitUnixStream, setKeepalive, getKeepalive, setSendBufferSize, getSendBufferSize, setRecvBufferSize, getRecvBufferSize, setReusePort, setIpv6Only, setMulticastLoopV6, getMulticastLoopV6, setMulticastHopsV6, joinMulticastV6, leaveMulticastV6, unlinkUnixPath } from "./async_io.cp";
