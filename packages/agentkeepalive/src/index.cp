// Source: npm/agentkeepalive@4.6.0 (https://github.com/node-modules/agentkeepalive, MIT) | Upstream LOC: 479 -> CP LOC: 560 (116.9%)
export {
    DEFAULT_FREE_SOCKET_TIMEOUT_MS,
    DEFAULT_MIN_TIMEOUT_MS,
    DEFAULT_MAX_SOCKETS,
    DEFAULT_MAX_FREE_SOCKETS,
    DEFAULT_MAX_TOTAL_SOCKETS,
    DEFAULT_MAX_CACHED_SESSIONS,
    AgentError,
    SchedulingPolicy,
    nowMs,
    parseHumanDurationMs,
    AgentOptions,
    NormalizedAgentOptions,
    normalizeAgentOptions,
    SocketEntry,
    AgentStatus,
    HttpAgent,
} from "./agent.cp";

export {
    CachedTlsSession,
    HttpsAgent,
} from "./https_agent.cp";
