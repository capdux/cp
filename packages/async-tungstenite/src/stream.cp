// async-tungstenite/src/stream.cp
// Convenience wrapper for streams to switch between plain TCP and TLS at runtime.
// Ports `async-tungstenite/src/stream.rs` (`StreamSwitcher` / `MaybeTlsStream`).

const std = @import("std");
import { IoError, IoErrorKind } from "./error.cp";
import { Mode } from "./protocol.cp";
import { TaskContext, PollSize, PollUnit, MemoryTransport } from "./compat.cp";

pub enum TlsBackend: u8 {
    None = 0,
    NativeTls = 1,
    Rustls = 2,
    OpenSsl = 3,
    AsyncTls = 4,

    fn label(): []const u8 {
        return switch (_) {
            .None => "plain",
            .NativeTls => "native-tls",
            .Rustls => "rustls",
            .OpenSsl => "openssl",
            .AsyncTls => "async-tls",
        };
    }
}

pub enum StreamVariant: u8 {
    Plain = 0,
    NativeTls = 1,
    Rustls = 2,
    OpenSsl = 3,
    AsyncTls = 4,

    fn isTls(): bool {
        return _ != .Plain;
    }

    fn backend(): TlsBackend {
        return switch (_) {
            .Plain => .None,
            .NativeTls => .NativeTls,
            .Rustls => .Rustls,
            .OpenSsl => .OpenSsl,
            .AsyncTls => .AsyncTls,
        };
    }
}

pub struct StreamMetrics {
    bytes_read: usize = 0,
    bytes_written: usize = 0,
    flush_calls: usize = 0,
    close_calls: usize = 0,
    tls_handshake_done: bool = false,
}

/// Runtime stream switcher between an unencrypted plain stream and a TLS-encrypted stream.
/// Mirrors `async_tungstenite::stream::Stream<S, T>` (`StreamSwitcher`).
pub struct StreamSwitcher {
    variant: StreamVariant = .Plain,
    transport: MemoryTransport = undefined,
    server_name: []const u8 = "",
    alpn_protocol: []const u8 = "",
    metrics: StreamMetrics = StreamMetrics{},

    static fn plain(transport: MemoryTransport): StreamSwitcher {
        return StreamSwitcher{
            variant: .Plain,
            transport: transport,
            server_name: "",
            alpn_protocol: "",
            metrics: StreamMetrics{},
        };
    }

    static fn tls(transport: MemoryTransport, tls_backend: TlsBackend, server_name: []const u8): StreamSwitcher {
        const variant: StreamVariant = switch (tls_backend) {
            .None => .Plain,
            .NativeTls => .NativeTls,
            .Rustls => .Rustls,
            .OpenSsl => .OpenSsl,
            .AsyncTls => .AsyncTls,
        };
        return StreamSwitcher{
            variant: variant,
            transport: transport,
            server_name: server_name,
            alpn_protocol: "http/1.1",
            metrics: StreamMetrics{ tls_handshake_done: variant.isTls() },
        };
    }

    fn deinit(*_) {
        _.transport.deinit();
    }

    fn isPlain(): bool {
        return _.variant == .Plain;
    }

    fn isTls(): bool {
        return _.variant.isTls();
    }

    fn mode(): Mode {
        return if (_.isTls()) .Tls else .Plain;
    }

    fn backend(): TlsBackend {
        return _.variant.backend();
    }

    fn getMut(*_): *MemoryTransport {
        return *_.transport;
    }

    fn intoInner(): MemoryTransport {
        return _.transport;
    }

    fn pollRead(*_, cx: *TaskContext, buf: []u8): PollSize {
        const res = _.transport.pollRead(cx, buf);
        if (res.isOk()) {
            _.metrics.bytes_read += res.value;
        }
        return res;
    }

    fn pollWrite(*_, cx: *TaskContext, buf: []const u8): PollSize {
        const res = _.transport.pollWrite(cx, buf);
        if (res.isOk()) {
            _.metrics.bytes_written += res.value;
        }
        return res;
    }

    fn pollFlush(*_, cx: *TaskContext): PollUnit {
        const res = _.transport.pollFlush(cx);
        if (res.isOk()) {
            _.metrics.flush_calls += 1;
        }
        return res;
    }

    fn pollClose(*_, cx: *TaskContext): PollUnit {
        const res = _.transport.pollClose(cx);
        if (res.isOk()) {
            _.metrics.close_calls += 1;
        }
        return res;
    }
}

/// Alias-style wrapper matching `MaybeTlsStream<S>` across Tokio, async-std, smol, and async-tls backends.
pub struct MaybeTlsStream {
    inner: StreamSwitcher = undefined,

    static fn plain(transport: MemoryTransport): MaybeTlsStream {
        return MaybeTlsStream{ inner: StreamSwitcher.plain(transport) };
    }

    static fn nativeTls(transport: MemoryTransport, domain_name: []const u8): MaybeTlsStream {
        return MaybeTlsStream{ inner: StreamSwitcher.tls(transport, .NativeTls, domain_name) };
    }

    static fn rustls(transport: MemoryTransport, domain_name: []const u8): MaybeTlsStream {
        return MaybeTlsStream{ inner: StreamSwitcher.tls(transport, .Rustls, domain_name) };
    }

    static fn openSsl(transport: MemoryTransport, domain_name: []const u8): MaybeTlsStream {
        return MaybeTlsStream{ inner: StreamSwitcher.tls(transport, .OpenSsl, domain_name) };
    }

    static fn asyncTls(transport: MemoryTransport, domain_name: []const u8): MaybeTlsStream {
        return MaybeTlsStream{ inner: StreamSwitcher.tls(transport, .AsyncTls, domain_name) };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn isTls(): bool {
        return _.inner.isTls();
    }

    fn variant(): StreamVariant {
        return _.inner.variant;
    }

    fn backend(): TlsBackend {
        return _.inner.backend();
    }

    fn serverName(): []const u8 {
        return _.inner.server_name;
    }

    fn transportMut(*_): *MemoryTransport {
        return _.inner.getMut();
    }

    fn intoTransport(): MemoryTransport {
        return _.inner.intoInner();
    }

    fn pollRead(*_, cx: *TaskContext, buf: []u8): PollSize {
        return _.inner.pollRead(cx, buf);
    }

    fn pollWrite(*_, cx: *TaskContext, buf: []const u8): PollSize {
        return _.inner.pollWrite(cx, buf);
    }

    fn pollFlush(*_, cx: *TaskContext): PollUnit {
        return _.inner.pollFlush(cx);
    }

    fn pollClose(*_, cx: *TaskContext): PollUnit {
        return _.inner.pollClose(cx);
    }
}
