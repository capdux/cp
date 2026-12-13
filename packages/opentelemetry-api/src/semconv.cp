// OpenTelemetry Resource model & Semantic Conventions (Service, Telemetry, HTTP, DB, RPC, Messaging, System, Cloud, K8s).

import { KeyValue, Value, AttributeSet } from "./common.cp";

// Service semantic conventions
pub const ATTR_SERVICE_NAME: string = "service.name";
pub const ATTR_SERVICE_NAMESPACE: string = "service.namespace";
pub const ATTR_SERVICE_INSTANCE_ID: string = "service.instance.id";
pub const ATTR_SERVICE_VERSION: string = "service.version";

// Telemetry SDK semantic conventions
pub const ATTR_TELEMETRY_SDK_NAME: string = "telemetry.sdk.name";
pub const ATTR_TELEMETRY_SDK_LANGUAGE: string = "telemetry.sdk.language";
pub const ATTR_TELEMETRY_SDK_VERSION: string = "telemetry.sdk.version";
pub const ATTR_TELEMETRY_AUTO_VERSION: string = "telemetry.auto.version";

// HTTP semantic conventions
pub const ATTR_HTTP_METHOD: string = "http.request.method";
pub const ATTR_HTTP_STATUS_CODE: string = "http.response.status_code";
pub const ATTR_HTTP_ROUTE: string = "http.route";
pub const ATTR_URL_FULL: string = "url.full";
pub const ATTR_URL_PATH: string = "url.path";
pub const ATTR_URL_QUERY: string = "url.query";
pub const ATTR_URL_SCHEME: string = "url.scheme";
pub const ATTR_USER_AGENT_ORIGINAL: string = "user_agent.original";
pub const ATTR_SERVER_ADDRESS: string = "server.address";
pub const ATTR_SERVER_PORT: string = "server.port";
pub const ATTR_CLIENT_ADDRESS: string = "client.address";
pub const ATTR_CLIENT_PORT: string = "client.port";
pub const ATTR_NETWORK_PROTOCOL_NAME: string = "network.protocol.name";
pub const ATTR_NETWORK_PROTOCOL_VERSION: string = "network.protocol.version";
pub const ATTR_NETWORK_TRANSPORT: string = "network.transport";

// Database semantic conventions
pub const ATTR_DB_SYSTEM: string = "db.system";
pub const ATTR_DB_NAME: string = "db.name";
pub const ATTR_DB_STATEMENT: string = "db.statement";
pub const ATTR_DB_OPERATION: string = "db.operation";
pub const ATTR_DB_USER: string = "db.user";
pub const ATTR_DB_SQL_TABLE: string = "db.sql.table";

// RPC semantic conventions
pub const ATTR_RPC_SYSTEM: string = "rpc.system";
pub const ATTR_RPC_SERVICE: string = "rpc.service";
pub const ATTR_RPC_METHOD: string = "rpc.method";
pub const ATTR_RPC_GRPC_STATUS_CODE: string = "rpc.grpc.status_code";

// Messaging semantic conventions
pub const ATTR_MESSAGING_SYSTEM: string = "messaging.system";
pub const ATTR_MESSAGING_OPERATION: string = "messaging.operation";
pub const ATTR_MESSAGING_DESTINATION_NAME: string = "messaging.destination.name";
pub const ATTR_MESSAGING_MESSAGE_ID: string = "messaging.message.id";
pub const ATTR_MESSAGING_CLIENT_ID: string = "messaging.client_id";

// Exception semantic conventions
pub const ATTR_EXCEPTION_TYPE: string = "exception.type";
pub const ATTR_EXCEPTION_MESSAGE: string = "exception.message";
pub const ATTR_EXCEPTION_STACKTRACE: string = "exception.stacktrace";
pub const ATTR_EXCEPTION_ESCAPED: string = "exception.escaped";

// Host / OS / Process / Container / K8s semantic conventions
pub const ATTR_HOST_NAME: string = "host.name";
pub const ATTR_HOST_ARCH: string = "host.arch";
pub const ATTR_OS_TYPE: string = "os.type";
pub const ATTR_OS_VERSION: string = "os.version";
pub const ATTR_PROCESS_PID: string = "process.pid";
pub const ATTR_PROCESS_EXECUTABLE_NAME: string = "process.executable.name";
pub const ATTR_CONTAINER_ID: string = "container.id";
pub const ATTR_CONTAINER_NAME: string = "container.name";
pub const ATTR_K8S_CLUSTER_NAME: string = "k8s.cluster.name";
pub const ATTR_K8S_NAMESPACE_NAME: string = "k8s.namespace.name";
pub const ATTR_K8S_POD_NAME: string = "k8s.pod.name";
pub const ATTR_K8S_DEPLOYMENT_NAME: string = "k8s.deployment.name";
pub const ATTR_CLOUD_PROVIDER: string = "cloud.provider";
pub const ATTR_CLOUD_REGION: string = "cloud.region";
pub const ATTR_CLOUD_AVAILABILITY_ZONE: string = "cloud.availability_zone";
pub const ATTR_DEPLOYMENT_ENVIRONMENT: string = "deployment.environment";

/// OpenTelemetry Resource describing the entity producing telemetry.
pub struct Resource {
    pub schema_url: string?,
    pub attributes: AttributeSet,

    pub static fn empty(): Resource {
        return Resource {
            schema_url: null,
            attributes: AttributeSet.empty(),
        };
    }

    pub static fn initService(
        allocator: std.mem.Allocator,
        service_name: string,
        service_version: string,
    ): !Resource {
        let r = Resource.empty();
        errdefer r.deinit(allocator);
        try r.attributes.set(allocator, KeyValue.str(ATTR_SERVICE_NAME, service_name));
        try r.attributes.set(allocator, KeyValue.str(ATTR_SERVICE_VERSION, service_version));
        try r.attributes.set(allocator, KeyValue.str(ATTR_TELEMETRY_SDK_NAME, "opentelemetry-cp"));
        try r.attributes.set(allocator, KeyValue.str(ATTR_TELEMETRY_SDK_LANGUAGE, "cp"));
        try r.attributes.set(allocator, KeyValue.str(ATTR_TELEMETRY_SDK_VERSION, "0.20.0"));
        return r;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
    }

    pub fn setAttribute(*_, allocator: std.mem.Allocator, kv: KeyValue): !void {
        try _.attributes.set(allocator, kv);
    }

    pub fn get(key: string): Value? {
        return _.attributes.get(key);
    }

    pub fn len(): usize {
        return _.attributes.len();
    }

    /// Merge `other` into a new Resource (updating attributes with `other` taking precedence).
    pub fn merge(allocator: std.mem.Allocator, other: Resource): !Resource {
        let out = Resource.empty();
        errdefer out.deinit(allocator);
        out.schema_url = if (other.schema_url != null) { other.schema_url } else { _.schema_url };
        let i: usize = 0;
        while (i < _.attributes.items.items.len) : (i += 1) {
            try out.attributes.set(allocator, _.attributes.items.items[i]);
        }
        let j: usize = 0;
        while (j < other.attributes.items.items.len) : (j += 1) {
            try out.attributes.set(allocator, other.attributes.items.items[j]);
        }
        return out;
    }
}

/// Helper constructors for HTTP span attributes.
pub fn httpServerAttributes(
    allocator: std.mem.Allocator,
    method: string,
    route: string,
    status_code: i64,
    server_addr: string,
    server_port: i64,
): !AttributeSet {
    let set = AttributeSet.empty();
    errdefer set.deinit(allocator);
    try set.set(allocator, KeyValue.str(ATTR_HTTP_METHOD, method));
    try set.set(allocator, KeyValue.str(ATTR_HTTP_ROUTE, route));
    try set.set(allocator, KeyValue.int(ATTR_HTTP_STATUS_CODE, status_code));
    try set.set(allocator, KeyValue.str(ATTR_SERVER_ADDRESS, server_addr));
    try set.set(allocator, KeyValue.int(ATTR_SERVER_PORT, server_port));
    return set;
}

/// Helper constructors for Database span attributes.
pub fn dbQueryAttributes(
    allocator: std.mem.Allocator,
    db_system: string,
    db_name: string,
    operation: string,
    statement: string,
): !AttributeSet {
    let set = AttributeSet.empty();
    errdefer set.deinit(allocator);
    try set.set(allocator, KeyValue.str(ATTR_DB_SYSTEM, db_system));
    try set.set(allocator, KeyValue.str(ATTR_DB_NAME, db_name));
    try set.set(allocator, KeyValue.str(ATTR_DB_OPERATION, operation));
    try set.set(allocator, KeyValue.str(ATTR_DB_STATEMENT, statement));
    return set;
}

/// Helper constructors for RPC span attributes.
pub fn rpcCallAttributes(
    allocator: std.mem.Allocator,
    rpc_system: string,
    service: string,
    method: string,
    grpc_status: i64,
): !AttributeSet {
    let set = AttributeSet.empty();
    errdefer set.deinit(allocator);
    try set.set(allocator, KeyValue.str(ATTR_RPC_SYSTEM, rpc_system));
    try set.set(allocator, KeyValue.str(ATTR_RPC_SERVICE, service));
    try set.set(allocator, KeyValue.str(ATTR_RPC_METHOD, method));
    try set.set(allocator, KeyValue.int(ATTR_RPC_GRPC_STATUS_CODE, grpc_status));
    return set;
}
