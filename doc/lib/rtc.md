# `cap:rtc` — 纯 CP 零堆 Sans-IO WebRTC 核心协议栈

> 源码：[lib/rtc/index.cp](file:///data/dev/cp/lib/rtc/index.cp)  
> 定位：参考 Rust `str0m`（MIT/Apache-2.0）设计的纯 CP、零 I/O、零堆分配、零外部依赖 Sans-IO WebRTC 核心协议栈，覆盖 RTP/RTCP、STUN、SDP 及抗抖动/NACK 丢包追踪。

## 四大协议子系统

### 1. RTP / RTCP 零拷贝编解码与多路复用分拣（RFC 3550 / RFC 4585 / RFC 7983）
- 常量：`RTP_VERSION` (`2`)、`RTP_MIN_HEADER_LEN` (`12`)、`RTP_MAX_CSRC` (`15`)、`RTCP_MIN_HEADER_LEN` (`4`)、`RTCP_NACK_PACKET_LEN` (`16`)、`RTCP_PT_{SR,RR,SDES,BYE,APP,RTPFB,PSFB}`、`RTCP_FMT_NACK`、`DEMUX_{UNKNOWN,STUN,DTLS,RTP,RTCP}`。
- `demuxPacketKind(pkt: []const u8): u8` — 按 RFC 7983 首字节规则分拣 STUN / DTLS / RTP / RTCP。
- `RtpHeader`（`payloadSlice(pkt)`、`csrcAt(idx)`）、`parseRtpHeader(pkt): RtpHeader!`、`writeRtpHeader(hdr, out): usize!`。
- `RtcpHeader`（`isSr()`/`isRr()`/`isSdes()`/`isBye()`/`isNack()`）、`parseRtcpHeader(pkt): RtcpHeader!`、`RtcpNackFci`、`buildRtcpNack(ssrc, media_ssrc, base_seq, bitmask, out): usize!`、`parseRtcpNack(pkt): RtcpNackFci!`。

### 2. STUN 编解码与指纹校验（RFC 5389）
- 常量：`STUN_MAGIC_COOKIE` (`0x2112A442`)、`STUN_HEADER_LEN` (`20`)、`STUN_BINDING_{REQUEST,SUCCESS,ERROR}`、`STUN_ATTR_*`、`STUN_FINGERPRINT_XOR`、`STUN_FAMILY_IPV4`。
- `stunCrc32(data): u32`、`stunFingerprint(prefix): u32`。
- `XorMappedAddr`、`encodeXorMappedAddr(ip4, port, out): usize!`、`decodeXorMappedAddr(attr): XorMappedAddr!`。
- `StunMessage`（`isBindingRequest()`/`isBindingSuccess()`）、`buildStunBindingRequest(txn_id, out): usize!`、`buildStunBindingSuccess(txn_id, ip4, port, out): usize!`、`parseStunHeader(pkt): StunMessage!`。

### 3. SDP Offer/Answer 轻量解析与生成（RFC 4566 / RFC 8843 BUNDLE）
- 常量：`SDP_MEDIA_{UNKNOWN,AUDIO,VIDEO,APPLICATION}`、`SDP_SETUP_{NONE,ACTPASS,ACTIVE,PASSIVE}`、`SDP_MAX_MEDIA_LINES` (`4`)、`SDP_MAX_PAYLOAD_TYPES` (`8`)。
- `SdpMediaLine`（`mid`/`ufrag`/`pwd`/`fingerprint`/`set*`/`addPayloadType`）、`SdpSession`（`ufrag`/`pwd`/`fingerprint`/`set*`/`addMedia`）。
- `parseSdp(text: []const u8): SdpSession!`、`formatSdpOffer(sess: SdpSession, out: []u8): usize!`。

### 4. Sans-IO 序号与 NACK 丢包追踪
- `SeqObserveResult`、`NackEntry`、`SeqTracker`（`init()`、`highestExtSeq()`、`observe(*_, seq)`、`buildNack()`、`expectedPackets()`、`lostPackets()`、`lossRatePermille()`、`lossRate()`），完整支持 16-bit 序列号回绕、乱序检测与 NACK 位图生成。
- 统一错误集：`RtcError`。
