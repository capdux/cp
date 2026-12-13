// Type definitions for CP

export error AgentError { PoolExhausted, SocketTimeout, SocketClosed, InvalidDuration, OutOfMemory }

export enum SchedulingPolicy {
    lifo,
    fifo
}

export fn nowMs(): i64;
export fn parseHumanDurationMs(input: &[]u8): u64 ! AgentError;
export class AgentOptions {
    keep_alive: bool,
    free_socket_timeout_ms: u64,
    timeout_ms: u64?,
    socket_active_ttl_ms: u64,
    max_sockets: usize,
    max_free_sockets: usize,
    max_total_sockets: usize,
    max_cached_sessions: usize,
    scheduling: SchedulingPolicy,
}

export class NormalizedAgentOptions {
    keep_alive: bool,
    free_socket_timeout_ms: u64,
    timeout_ms: u64,
    socket_active_ttl_ms: u64,
    max_sockets: usize,
    max_free_sockets: usize,
    max_total_sockets: usize,
    max_cached_sessions: usize,
    scheduling: SchedulingPolicy,
}

export fn normalizeAgentOptions(opts: AgentOptions): NormalizedAgentOptions;
export class SocketEntry {
    id: u64,
    name: []u8,
    agent_key: []u8,
    created_time_ms: i64,
    last_used_ms: i64,
    timeout_ms: u64,
    custom_free_timeout_ms: u64?,
    request_count: u64,
    request_finished_count: u64,
    no_delay: bool,
    writable: bool,
    in_use: bool,
    destroyed: bool,
    reused: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AgentStatus {
    create_socket_count: u64,
    create_socket_error_count: u64,
    close_socket_count: u64,
    error_socket_count: u64,
    timeout_socket_count: u64,
    request_count: u64,
    free_socket_count: usize,
    active_socket_count: usize,
    total_socket_count: usize,
}

export class HttpAgent {
    alloc: std.mem.Allocator,
    options: NormalizedAgentOptions,
    default_port: u16,
    protocol: &[]u8,
    current_id: u64,
    create_socket_count: u64,
    create_socket_count_last_check: u64,
    create_socket_error_count: u64,
    create_socket_error_count_last_check: u64,
    close_socket_count: u64,
    close_socket_count_last_check: u64,
    error_socket_count: u64,
    error_socket_count_last_check: u64,
    request_count: u64,
    request_count_last_check: u64,
    timeout_socket_count: u64,
    timeout_socket_count_last_check: u64,
    pool: std.ArrayListUnmanaged(*SocketEntry),
    fn init(alloc: std.mem.Allocator, opts: AgentOptions): HttpAgent;
    fn deinit(_: auto);
    fn getName(alloc: std.mem.Allocator, host: &[]u8, port: u16, local_address: (&[]u8)?): ![]u8;
    fn nextId(_: auto): u64;
    fn formatSocketName(_: auto, id: u64, agent_key: &[]u8): []u8 ! AgentError;
    fn calcSocketTimeout(sock: &SocketEntry, current_ms: i64): i64?;
    fn keepSocketAlive(sock: &mut SocketEntry, current_ms: i64): bool;
    fn countKeySockets(agent_key: &[]u8, only_free: bool): usize;
    fn acquireSocket(_: auto, agent_key: &[]u8, current_ms: i64): &mut SocketEntry ! AgentError;
    fn releaseSocket(_: auto, sock: &mut SocketEntry, current_ms: i64): bool;
    fn onSocketTimeout(_: auto, sock: &mut SocketEntry, has_req_timeout_listener: bool): void ! AgentError;
    fn onSocketError(_: auto, sock: &mut SocketEntry);
    fn onCreateError(_: auto);
    fn destroyAndRemoveAt(_: auto, idx: usize);
    fn removeSocket(_: auto, sock: &mut SocketEntry);
    fn sweepExpired(_: auto, current_ms: i64): usize;
    fn statusChanged(_: auto): bool;
    fn getCurrentStatus(): AgentStatus;
}

export class CachedTlsSession {
    key: []u8,
    session: []u8,
}

export class HttpsAgent {
    inner: HttpAgent,
    max_cached_sessions: usize,
    session_list: std.ArrayListUnmanaged(CachedTlsSession),
    fn init(alloc: std.mem.Allocator, opts: AgentOptions): HttpsAgent;
    fn deinit(_: auto);
    fn getName(alloc: std.mem.Allocator, host: &[]u8, port: u16, servername: (&[]u8)?): ![]u8;
    fn getSession(key: &[]u8): (&[]u8)?;
    fn cacheSession(_: auto, key: &[]u8, session_data: &[]u8): void ! AgentError;
    fn evictSession(_: auto, key: &[]u8);
    fn cachedSessionCount(): usize;
    fn acquireSocket(_: auto, agent_key: &[]u8, current_ms: i64): &mut SocketEntry ! AgentError;
    fn releaseSocket(_: auto, sock: &mut SocketEntry, current_ms: i64): bool;
    fn statusChanged(_: auto): bool;
    fn getCurrentStatus(): AgentStatus;
}

