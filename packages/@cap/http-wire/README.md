# @cap/http-wire

Zero-dependency RFC 9112 HTTP/1.1 wire parser/serializer and POSIX loopback TCP listener in 100% Pure Safe Strict-RAII CP.

## Features

- **Zero-copy HTTP/1.1 request parser** (`parseHttp1Request`): parses method, path, query, target, HTTP version, standard headers, and body without allocating.
- **RFC 9112 request/response serializers** (`serializeHttp1Request`, `serializeHttp1Response`, `Http1Response`): formats compliant HTTP/1.1 frames with `Content-Length`, `Connection: close`, CORS, SSE `Cache-Control`, and custom headers.
- **POSIX Loopback TCP Listener & Connection** (`LoopbackTcpListener.bindLoopback`, `connectLoopback`, `LoopbackTcpConn`): supports ephemeral port binding (`port = 0`), deterministic `~init()` RAII socket cleanup, and loopback read/write.
