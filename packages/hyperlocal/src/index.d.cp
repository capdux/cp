// Type definitions for CP

export class HyperUri {
    raw: &[]u8,
    scheme_end: usize,
    host_start: usize,
    host_end: usize,
    path_start: usize,
    owned: bool,
    fn parse(alloc: std.mem.Allocator, input: &[]u8): !HyperUri;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn schemeStr(): (&[]u8)?;
    fn host(): (&[]u8)?;
    fn pathAndQuery(): &[]u8;
    fn asStr(): &[]u8;
    fn eql(other: HyperUri): bool;
}

export class Uri {
    hyper_uri: HyperUri,
    fn new(alloc: std.mem.Allocator, socket: &[]u8, req_path: &[]u8): !Uri;
    fn intoHyperUri(_: auto): HyperUri;
    fn asHyperUri(): HyperUri;
    fn asStr(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Connected {
    is_proxied: bool,
    fn new(): Connected;
    fn isProxied(): bool;
}

export fn buildUnixSockAddr(path: &[]u8): !std.posix.sockaddr.un;
export class UnixStream {
    fd: i32,
    open: bool,
    fn fromFd(fd: i32): UnixStream;
    fn connect(path: &[]u8): !UnixStream;
    fn read(buf: []u8): !usize;
    fn write(buf: &[]u8): !usize;
    fn writeAll(data: &[]u8): !void;
    fn isWriteVectored(): bool;
    fn flush(): !void;
    fn shutdown(): !void;
    fn connected(): Connected;
    fn close(_: auto);
}

export fn parseSocketPath(alloc: std.mem.Allocator, uri: HyperUri): ![]u8;
export class UnixConnector {
    ready: bool,
    fn init(): UnixConnector;
    fn pollReady(): bool;
    fn call(alloc: std.mem.Allocator, req: HyperUri): !UnixStream;
}

export class UnixHttpResponse {
    status: u16,
    body: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class UnixClient {
    connector: UnixConnector,
    fn unix(): UnixClient;
    fn request(alloc: std.mem.Allocator, method: &[]u8, uri: HyperUri, body: &[]u8): !UnixHttpResponse;
    fn get(alloc: std.mem.Allocator, uri: HyperUri): !UnixHttpResponse;
    fn post(alloc: std.mem.Allocator, uri: HyperUri, body: &[]u8): !UnixHttpResponse;
}

export class UnixClientExt {
    fn unix(): UnixClient;
}

export class UnixHttpRequest {
    method: &[]u8,
    path: &[]u8,
    body: &[]u8,
}

export class ServerResponse {
    status: u16,
    reason: &[]u8,
    body: &[]u8,
    fn ok(body: &[]u8): ServerResponse;
    fn statusText(status: u16, reason: &[]u8, body: &[]u8): ServerResponse;
}

export class UnixListener {
    fd: i32,
    open: bool,
    fn bind(path: &[]u8): !UnixListener;
    fn accept(): !UnixStream;
    fn serveOnce(alloc: std.mem.Allocator, handler: RequestHandlerFn): !void;
    fn serveN(alloc: std.mem.Allocator, max_requests: usize, handler: RequestHandlerFn): !void;
    fn close(_: auto);
}

export class UnixListenerExt {
    fn serveOnce(listener: UnixListener, alloc: std.mem.Allocator, handler: RequestHandlerFn): !void;
    fn serveN(listener: UnixListener, alloc: std.mem.Allocator, max_requests: usize, handler: RequestHandlerFn): !void;
}

