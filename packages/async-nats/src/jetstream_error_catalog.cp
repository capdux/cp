// Complete Official NATS JetStream API ErrorCode Catalog (222 constants)
// Ported 1:1 from crates.io/async-nats@0.53.0 src/jetstream/errors.rs
const std = @import("std");

pub struct ErrorCodeEntry {
    pub code: u32;
    pub name: string;
    pub retryable: bool;
}

pub const ERR_CODE_ACCOUNT_RESOURCES_EXCEEDED: u32 = 10002;
pub const ERR_CODE_BAD_REQUEST: u32 = 10003;
pub const ERR_CODE_CLUSTER_INCOMPLETE: u32 = 10004;
pub const ERR_CODE_CLUSTER_NO_PEERS: u32 = 10005;
pub const ERR_CODE_CLUSTER_NOT_ACTIVE: u32 = 10006;
pub const ERR_CODE_CLUSTER_NOT_ASSIGNED: u32 = 10007;
pub const ERR_CODE_CLUSTER_NOT_AVAILABLE: u32 = 10008;
pub const ERR_CODE_CLUSTER_NOT_LEADER: u32 = 10009;
pub const ERR_CODE_CLUSTER_REQUIRED: u32 = 10010;
pub const ERR_CODE_CLUSTER_TAGS: u32 = 10011;
pub const ERR_CODE_CONSUMER_CREATE: u32 = 10012;
pub const ERR_CODE_CONSUMER_NAME_EXIST: u32 = 10013;
pub const ERR_CODE_CONSUMER_NOT_FOUND: u32 = 10014;
pub const ERR_CODE_SNAPSHOT_DELIVER_SUBJECT_INVALID: u32 = 10015;
pub const ERR_CODE_CONSUMER_DURABLE_NAME_NOT_IN_SUBJECT: u32 = 10016;
pub const ERR_CODE_CONSUMER_DURABLE_NAME_NOT_MATCH_SUBJECT: u32 = 10017;
pub const ERR_CODE_CONSUMER_DURABLE_NAME_NOT_SET: u32 = 10018;
pub const ERR_CODE_CONSUMER_EPHEMERAL_WITH_DURABLE: u32 = 10019;
pub const ERR_CODE_CONSUMER_EPHEMERAL_WITH_DURABLE_NAME: u32 = 10020;
pub const ERR_CODE_STREAM_EXTERNAL_API_OVERLAP: u32 = 10021;
pub const ERR_CODE_STREAM_EXTERNAL_DELETE_PREFIX_OVERLAPS: u32 = 10022;
pub const ERR_CODE_INSUFFICIENT_RESOURCES: u32 = 10023;
pub const ERR_CODE_STREAM_INVALID_EXTERNAL_DELIVERY_SUBJECT: u32 = 10024;
pub const ERR_CODE_INVALID_JSON: u32 = 10025;
pub const ERR_CODE_MAXIMUM_CONSUMERS_LIMIT: u32 = 10026;
pub const ERR_CODE_MAXIMUM_STREAMS_LIMIT: u32 = 10027;
pub const ERR_CODE_MEMORY_RESOURCES_EXCEEDED: u32 = 10028;
pub const ERR_CODE_MIRROR_CONSUMER_SETUP_FAILED: u32 = 10029;
pub const ERR_CODE_MIRROR_MAX_MESSAGE_SIZE_TOO_BIG: u32 = 10030;
pub const ERR_CODE_MIRROR_WITH_SOURCES: u32 = 10031;
pub const ERR_CODE_MIRROR_WITH_START_SEQUENCE_AND_TIME: u32 = 10032;
pub const ERR_CODE_MIRROR_WITH_SUBJECT_FILTERS: u32 = 10033;
pub const ERR_CODE_MIRROR_WITH_SUBJECTS: u32 = 10034;
pub const ERR_CODE_NO_ACCOUNT: u32 = 10035;
pub const ERR_CODE_NOT_SUPPORTED_IN_CLUSTER_MODE: u32 = 10036;
pub const ERR_CODE_NO_MESSAGE_FOUND: u32 = 10037;
pub const ERR_CODE_NOT_EMPTY_REQUEST: u32 = 10038;
pub const ERR_CODE_JETSTREAM_NOT_ENABLED_FOR_ACCOUNT: u32 = 10039;
pub const ERR_CODE_CLUSTER_PEER_NOT_MEMBER: u32 = 10040;
pub const ERR_CODE_RAFT_GENERAL: u32 = 10041;
pub const ERR_CODE_RESTORE_SUBSCRIBE_FAILED: u32 = 10042;
pub const ERR_CODE_SEQUENCE_NOT_FOUND: u32 = 10043;
pub const ERR_CODE_CLUSTER_SERVER_NOT_MEMBER: u32 = 10044;
pub const ERR_CODE_SOURCE_CONSUMER_SETUP_FAILED: u32 = 10045;
pub const ERR_CODE_SOURCE_MAX_MESSAGE_SIZE_TOO_BIG: u32 = 10046;
pub const ERR_CODE_STORAGE_RESOURCES_EXCEEDED: u32 = 10047;
pub const ERR_CODE_STREAM_ASSIGNMENT: u32 = 10048;
pub const ERR_CODE_STREAM_CREATE: u32 = 10049;
pub const ERR_CODE_STREAM_DELETE: u32 = 10050;
pub const ERR_CODE_STREAM_GENERALOR: u32 = 10051;
pub const ERR_CODE_STREAM_INVALID_CONFIG: u32 = 10052;
pub const ERR_CODE_STREAM_LIMITS: u32 = 10053;
pub const ERR_CODE_STREAM_MESSAGE_EXCEEDS_MAXIMUM: u32 = 10054;
pub const ERR_CODE_STREAM_MIRROR_NOT_UPDATABLE: u32 = 10055;
pub const ERR_CODE_STREAM_MISMATCH: u32 = 10056;
pub const ERR_CODE_STREAM_MESSAGE_DELETE_FAILED: u32 = 10057;
pub const ERR_CODE_STREAM_NAME_EXIST: u32 = 10058;
pub const ERR_CODE_STREAM_NOT_FOUND: u32 = 10059;
pub const ERR_CODE_STREAM_NOT_MATCH: u32 = 10060;
pub const ERR_CODE_STREAM_REPLICAS_NOT_UPDATABLE: u32 = 10061;
pub const ERR_CODE_STREAM_RESTORE: u32 = 10062;
pub const ERR_CODE_STREAM_SEQUENCE_NOT_MATCH: u32 = 10063;
pub const ERR_CODE_STREAM_SNAPSHOT: u32 = 10064;
pub const ERR_CODE_STREAM_SUBJECT_OVERLAP: u32 = 10065;
pub const ERR_CODE_STREAM_CREATE_TEMPLATE: u32 = 10066;
pub const ERR_CODE_STREAM_DELETE_FAILED: u32 = 10067;
pub const ERR_CODE_STREAM_TEMPLATE_NOT_FOUND: u32 = 10068;
pub const ERR_CODE_STREAM_UPDATE: u32 = 10069;
pub const ERR_CODE_STREAM_WRONG_LAST_MESSAGE_ID: u32 = 10070;
pub const ERR_CODE_STREAM_WRONG_LAST_SEQUENCE: u32 = 10071;
pub const ERR_CODE_TEMP_STORAGE_FAILED: u32 = 10072;
pub const ERR_CODE_NAME_NOT_MATCH_SUBJECT: u32 = 10073;
pub const ERR_CODE_STREAM_REPLICAS_NOT_SUPPORTED: u32 = 10074;
pub const ERR_CODE_PEER_REMAP: u32 = 10075;
pub const ERR_CODE_JETSTREAM_NOT_ENABLED: u32 = 10076;
pub const ERR_CODE_STREAM_STORE_FAILED: u32 = 10077;
pub const ERR_CODE_CONSUMER_CONFIG_REQUIRED: u32 = 10078;
pub const ERR_CODE_CONSUMER_DELIVER_TO_WILDCARDS: u32 = 10079;
pub const ERR_CODE_CONSUMER_PUSH_MAX_WAITING: u32 = 10080;
pub const ERR_CODE_CONSUMER_DELIVER_CYCLE: u32 = 10081;
pub const ERR_CODE_CONSUMER_MAX_PENDING_ACK_POLICY_REQUIRED: u32 = 10082;
pub const ERR_CODE_CONSUMER_SMALL_HEARTBEAT: u32 = 10083;
pub const ERR_CODE_CONSUMER_PULL_REQUIRES_ACK: u32 = 10084;
pub const ERR_CODE_CONSUMER_PULL_NOT_DURABLE: u32 = 10085;
pub const ERR_CODE_CONSUMER_PULL_WITH_RATE_LIMIT: u32 = 10086;
pub const ERR_CODE_CONSUMER_MAX_WAITING_NEGATIVE: u32 = 10087;
pub const ERR_CODE_CONSUMER_HEARTBEAT_REQUIRES_PUSH: u32 = 10088;
pub const ERR_CODE_CONSUMER_FLOW_CONTROL_REQUIRES_PUSH: u32 = 10089;
pub const ERR_CODE_CONSUMER_DIRECT_REQUIRES_PUSH: u32 = 10090;
pub const ERR_CODE_CONSUMER_DIRECT_REQUIRES_EPHEMERAL: u32 = 10091;
pub const ERR_CODE_CONSUMER_ON_MAPPED: u32 = 10092;
pub const ERR_CODE_CONSUMER_FILTER_NOT_SUBSET: u32 = 10093;
pub const ERR_CODE_CONSUMER_INVALID_POLICY: u32 = 10094;
pub const ERR_CODE_CONSUMER_INVALID_SAMPLING: u32 = 10095;
pub const ERR_CODE_STREAM_INVALID: u32 = 10096;
pub const ERR_CODE_STREAM_HEADER_EXCEEDS_MAXIMUM: u32 = 10097;
pub const ERR_CODE_CONSUMER_WQ_REQUIRES_EXPLICIT_ACK: u32 = 10098;
pub const ERR_CODE_CONSUMER_WQ_MULTIPLE_UNFILTERED: u32 = 10099;
pub const ERR_CODE_CONSUMER_WQ_CONSUMER_NOT_UNIQUE: u32 = 10100;
pub const ERR_CODE_CONSUMER_WQ_CONSUMER_NOT_DELIVER_ALL: u32 = 10101;
pub const ERR_CODE_CONSUMER_NAME_TOO_LONG: u32 = 10102;
pub const ERR_CODE_CONSUMER_BAD_DURABLE_NAME: u32 = 10103;
pub const ERR_CODE_CONSUMER_STORE_FAILED: u32 = 10104;
pub const ERR_CODE_CONSUMER_EXISTING_ACTIVE: u32 = 10105;
pub const ERR_CODE_CONSUMER_REPLACEMENT_WITH_DIFFERENT_NAME: u32 = 10106;
pub const ERR_CODE_CONSUMER_DESCRIPTION_TOO_LONG: u32 = 10107;
pub const ERR_CODE_CONSUMER_WITH_FLOW_CONTROL_NEEDS_HEARTBEATS: u32 = 10108;
pub const ERR_CODE_STREAM_SEALED: u32 = 10109;
pub const ERR_CODE_STREAM_PURGE_FAILED: u32 = 10110;
pub const ERR_CODE_STREAM_ROLLUP_FAILED: u32 = 10111;
pub const ERR_CODE_CONSUMER_INVALID_DELIVER_SUBJECT: u32 = 10112;
pub const ERR_CODE_STREAM_MAX_BYTES_REQUIRED: u32 = 10113;
pub const ERR_CODE_CONSUMER_MAX_REQUEST_BATCH_NEGATIVE: u32 = 10114;
pub const ERR_CODE_CONSUMER_MAX_REQUEST_EXPIRES_TO_SMALL: u32 = 10115;
pub const ERR_CODE_CONSUMER_MAX_DELIVER_BACKOFF: u32 = 10116;
pub const ERR_CODE_STREAM_INFO_MAX_SUBJECTS: u32 = 10117;
pub const ERR_CODE_STREAM_OFFLINE: u32 = 10118;
pub const ERR_CODE_CONSUMER_OFFLINE: u32 = 10119;
pub const ERR_CODE_NO_LIMITS: u32 = 10120;
pub const ERR_CODE_CONSUMER_MAX_PENDING_ACK_EXCESS: u32 = 10121;
pub const ERR_CODE_STREAM_MAX_STREAM_BYTES_EXCEEDED: u32 = 10122;
pub const ERR_CODE_STREAM_MOVE_AND_SCALE: u32 = 10123;
pub const ERR_CODE_STREAM_MOVE_IN_PROGRESS: u32 = 10124;
pub const ERR_CODE_CONSUMER_MAX_REQUEST_BATCH_EXCEEDED: u32 = 10125;
pub const ERR_CODE_CONSUMER_REPLICAS_EXCEEDS_STREAM: u32 = 10126;
pub const ERR_CODE_CONSUMER_NAME_CONTAINS_PATH_SEPARATORS: u32 = 10127;
pub const ERR_CODE_STREAM_NAME_CONTAINS_PATH_SEPARATORS: u32 = 10128;
pub const ERR_CODE_STREAM_MOVE_NOT_IN_PROGRESS: u32 = 10129;
pub const ERR_CODE_STREAM_NAME_EXIST_RESTORE_FAILED: u32 = 10130;
pub const ERR_CODE_CONSUMER_CREATE_FILTER_SUBJECT_MISMATCH: u32 = 10131;
pub const ERR_CODE_CONSUMER_CREATE_DURABLE_AND_NAME_MISMATCH: u32 = 10132;
pub const ERR_CODE_REPLICAS_COUNT_CANNOT_BE_NEGATIVE: u32 = 10133;
pub const ERR_CODE_CONSUMER_REPLICAS_SHOULD_MATCH_STREAM: u32 = 10134;
pub const ERR_CODE_CONSUMER_METADATA_LENGTH: u32 = 10135;
pub const ERR_CODE_CONSUMER_DUPLICATE_FILTER_SUBJECTS: u32 = 10136;
pub const ERR_CODE_CONSUMER_MULTIPLE_FILTERS_NOT_ALLOWED: u32 = 10137;
pub const ERR_CODE_CONSUMER_OVERLAPPING_SUBJECT_FILTERS: u32 = 10138;
pub const ERR_CODE_CONSUMER_EMPTY_FILTER: u32 = 10139;
pub const ERR_CODE_SOURCE_DUPLICATE_DETECTED: u32 = 10140;
pub const ERR_CODE_SOURCE_INVALID_STREAM_NAME: u32 = 10141;
pub const ERR_CODE_MIRROR_INVALID_STREAM_NAME: u32 = 10142;
pub const ERR_CODE_MIRROR_WITH_FIRST_SEQ: u32 = 10143;
pub const ERR_CODE_SOURCE_MULTIPLE_FILTERS_NOT_ALLOWED: u32 = 10144;
pub const ERR_CODE_SOURCE_INVALID_SUBJECT_FILTER: u32 = 10145;
pub const ERR_CODE_SOURCE_INVALID_TRANSFORM_DESTINATION: u32 = 10146;
pub const ERR_CODE_SOURCE_OVERLAPPING_SUBJECT_FILTERS: u32 = 10147;
pub const ERR_CODE_CONSUMER_ALREADY_EXISTS: u32 = 10148;
pub const ERR_CODE_CONSUMER_DOES_NOT_EXIST: u32 = 10149;
pub const ERR_CODE_MIRROR_MULTIPLE_FILTERS_NOT_ALLOWED: u32 = 10150;
pub const ERR_CODE_MIRROR_INVALID_SUBJECT_FILTER: u32 = 10151;
pub const ERR_CODE_MIRROR_OVERLAPPING_SUBJECT_FILTERS: u32 = 10152;
pub const ERR_CODE_CONSUMER_INACTIVE_THRESHOLD_EXCESS: u32 = 10153;
pub const ERR_CODE_MIRROR_INVALID_TRANSFORM_DESTINATION: u32 = 10154;
pub const ERR_CODE_STREAM_TRANSFORM_INVALID_SOURCE: u32 = 10155;
pub const ERR_CODE_STREAM_TRANSFORM_INVALID_DESTINATION: u32 = 10156;
pub const ERR_CODE_PEDANTIC: u32 = 10157;
pub const ERR_CODE_STREAM_DUPLICATE_MESSAGE_CONFLICT: u32 = 10158;
pub const ERR_CODE_CONSUMER_PRIORITY_POLICY_WITHOUT_GROUP: u32 = 10159;
pub const ERR_CODE_CONSUMER_INVALID_PRIORITY_GROUP: u32 = 10160;
pub const ERR_CODE_CONSUMER_EMPTY_GROUP_NAME: u32 = 10161;
pub const ERR_CODE_CONSUMER_INVALID_GROUP_NAME: u32 = 10162;
pub const ERR_CODE_STREAM_EXPECTED_LAST_SEQ_PER_SUBJECT_NOT_READY: u32 = 10163;
pub const ERR_CODE_STREAM_WRONG_LAST_SEQUENCE_CONSTANT: u32 = 10164;
pub const ERR_CODE_MESSAGE_TTL_INVALID: u32 = 10165;
pub const ERR_CODE_MESSAGE_TTL_DISABLED: u32 = 10166;
pub const ERR_CODE_STREAM_TOO_MANY_REQUESTS: u32 = 10167;
pub const ERR_CODE_MESSAGE_INCR_DISABLED: u32 = 10168;
pub const ERR_CODE_MESSAGE_INCR_MISSING: u32 = 10169;
pub const ERR_CODE_MESSAGE_INCR_PAYLOAD: u32 = 10170;
pub const ERR_CODE_MESSAGE_INCR_INVALID: u32 = 10171;
pub const ERR_CODE_MESSAGE_COUNTER_BROKEN: u32 = 10172;
pub const ERR_CODE_MIRROR_WITH_COUNTERS: u32 = 10173;
pub const ERR_CODE_ATOMIC_PUBLISH_DISABLED: u32 = 10174;
pub const ERR_CODE_ATOMIC_PUBLISH_MISSING_SEQ: u32 = 10175;
pub const ERR_CODE_ATOMIC_PUBLISH_INCOMPLETE_BATCH: u32 = 10176;
pub const ERR_CODE_ATOMIC_PUBLISH_UNSUPPORTED_HEADER: u32 = 10177;
pub const ERR_CODE_CONSUMER_PUSH_WITH_PRIORITY_GROUP: u32 = 10178;
pub const ERR_CODE_ATOMIC_PUBLISH_INVALID_BATCH_ID: u32 = 10179;
pub const ERR_CODE_STREAM_MIN_LAST_SEQ: u32 = 10180;
pub const ERR_CODE_CONSUMER_ACK_POLICY_INVALID: u32 = 10181;
pub const ERR_CODE_CONSUMER_REPLAY_POLICY_INVALID: u32 = 10182;
pub const ERR_CODE_CONSUMER_ACK_WAIT_NEGATIVE: u32 = 10183;
pub const ERR_CODE_CONSUMER_BACKOFF_NEGATIVE: u32 = 10184;
pub const ERR_CODE_REQUIRED_API_LEVEL: u32 = 10185;
pub const ERR_CODE_MIRROR_WITH_MSG_SCHEDULES: u32 = 10186;
pub const ERR_CODE_SOURCE_WITH_MSG_SCHEDULES: u32 = 10187;
pub const ERR_CODE_MESSAGE_SCHEDULES_DISABLED: u32 = 10188;
pub const ERR_CODE_MESSAGE_SCHEDULES_PATTERN_INVALID: u32 = 10189;
pub const ERR_CODE_MESSAGE_SCHEDULES_TARGET_INVALID: u32 = 10190;
pub const ERR_CODE_MESSAGE_SCHEDULES_TTL_INVALID: u32 = 10191;
pub const ERR_CODE_MESSAGE_SCHEDULES_ROLLUP_INVALID: u32 = 10192;
pub const ERR_CODE_STREAM_EXPECTED_LAST_SEQ_PER_SUBJECT_INVALID: u32 = 10193;
pub const ERR_CODE_STREAM_OFFLINE_REASON: u32 = 10194;
pub const ERR_CODE_CONSUMER_OFFLINE_REASON: u32 = 10195;
pub const ERR_CODE_CONSUMER_PRIORITY_GROUP_WITH_POLICY_NONE: u32 = 10196;
pub const ERR_CODE_CONSUMER_PINNED_TTL_WITHOUT_PRIORITY_POLICY_NONE: u32 = 10197;
pub const ERR_CODE_MIRROR_WITH_ATOMIC_PUBLISH: u32 = 10198;
pub const ERR_CODE_ATOMIC_PUBLISH_TOO_LARGE_BATCH: u32 = 10199;
pub const ERR_CODE_ATOMIC_PUBLISH_INVALID_BATCH_COMMIT: u32 = 10200;
pub const ERR_CODE_ATOMIC_PUBLISH_CONTAINS_DUPLICATE_MESSAGE: u32 = 10201;
pub const ERR_CODE_CLUSTER_SERVER_MEMBER_CHANGE_INFLIGHT: u32 = 10202;
pub const ERR_CODE_MESSAGE_SCHEDULES_SOURCE_INVALID: u32 = 10203;
pub const ERR_CODE_CONSUMER_INVALID_RESET: u32 = 10204;
pub const ERR_CODE_BATCH_PUBLISH_DISABLED: u32 = 10205;
pub const ERR_CODE_BATCH_PUBLISH_INVALID_PATTERN: u32 = 10206;
pub const ERR_CODE_BATCH_PUBLISH_INVALID_BATCH_ID: u32 = 10207;
pub const ERR_CODE_BATCH_PUBLISH_UNKNOWN_BATCH_ID: u32 = 10208;
pub const ERR_CODE_MIRROR_WITH_BATCH_PUBLISH: u32 = 10209;
pub const ERR_CODE_ATOMIC_PUBLISH_TOO_MANY_INFLIGHT: u32 = 10210;
pub const ERR_CODE_BATCH_PUBLISH_TOO_MANY_INFLIGHT: u32 = 10211;
pub const ERR_CODE_MESSAGE_SCHEDULES_SCHEDULER_INVALID: u32 = 10212;
pub const ERR_CODE_MIRROR_DURABLE_CONSUMER_CFG_INVALID: u32 = 10213;
pub const ERR_CODE_MIRROR_CONSUMER_REQUIRES_ACK_FC: u32 = 10214;
pub const ERR_CODE_SOURCE_DURABLE_CONSUMER_CFG_INVALID: u32 = 10215;
pub const ERR_CODE_SOURCE_DURABLE_CONSUMER_DUPLICATE_DETECTED: u32 = 10216;
pub const ERR_CODE_SOURCE_CONSUMER_REQUIRES_ACK_FC: u32 = 10217;
pub const ERR_CODE_CONSUMER_ACK_FC_REQUIRES_PUSH: u32 = 10218;
pub const ERR_CODE_CONSUMER_ACK_FC_REQUIRES_FC: u32 = 10219;
pub const ERR_CODE_CONSUMER_ACK_FC_REQUIRES_MAX_ACK_PENDING: u32 = 10220;
pub const ERR_CODE_CONSUMER_ACK_FC_REQUIRES_NO_ACK_WAIT: u32 = 10221;
pub const ERR_CODE_CONSUMER_ACK_FC_REQUIRES_NO_MAX_DELIVER: u32 = 10222;
pub const ERR_CODE_MESSAGE_SCHEDULES_TIME_ZONE_INVALID: u32 = 10223;

pub const JETSTREAM_ERROR_CATALOG: [222]ErrorCodeEntry = [
    ErrorCodeEntry{ code: 10002, name: "ACCOUNT_RESOURCES_EXCEEDED", retryable: false },
    ErrorCodeEntry{ code: 10003, name: "BAD_REQUEST", retryable: false },
    ErrorCodeEntry{ code: 10004, name: "CLUSTER_INCOMPLETE", retryable: true },
    ErrorCodeEntry{ code: 10005, name: "CLUSTER_NO_PEERS", retryable: true },
    ErrorCodeEntry{ code: 10006, name: "CLUSTER_NOT_ACTIVE", retryable: true },
    ErrorCodeEntry{ code: 10007, name: "CLUSTER_NOT_ASSIGNED", retryable: true },
    ErrorCodeEntry{ code: 10008, name: "CLUSTER_NOT_AVAILABLE", retryable: true },
    ErrorCodeEntry{ code: 10009, name: "CLUSTER_NOT_LEADER", retryable: true },
    ErrorCodeEntry{ code: 10010, name: "CLUSTER_REQUIRED", retryable: true },
    ErrorCodeEntry{ code: 10011, name: "CLUSTER_TAGS", retryable: true },
    ErrorCodeEntry{ code: 10012, name: "CONSUMER_CREATE", retryable: false },
    ErrorCodeEntry{ code: 10013, name: "CONSUMER_NAME_EXIST", retryable: false },
    ErrorCodeEntry{ code: 10014, name: "CONSUMER_NOT_FOUND", retryable: false },
    ErrorCodeEntry{ code: 10015, name: "SNAPSHOT_DELIVER_SUBJECT_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10016, name: "CONSUMER_DURABLE_NAME_NOT_IN_SUBJECT", retryable: false },
    ErrorCodeEntry{ code: 10017, name: "CONSUMER_DURABLE_NAME_NOT_MATCH_SUBJECT", retryable: false },
    ErrorCodeEntry{ code: 10018, name: "CONSUMER_DURABLE_NAME_NOT_SET", retryable: false },
    ErrorCodeEntry{ code: 10019, name: "CONSUMER_EPHEMERAL_WITH_DURABLE", retryable: false },
    ErrorCodeEntry{ code: 10020, name: "CONSUMER_EPHEMERAL_WITH_DURABLE_NAME", retryable: false },
    ErrorCodeEntry{ code: 10021, name: "STREAM_EXTERNAL_API_OVERLAP", retryable: false },
    ErrorCodeEntry{ code: 10022, name: "STREAM_EXTERNAL_DELETE_PREFIX_OVERLAPS", retryable: false },
    ErrorCodeEntry{ code: 10023, name: "INSUFFICIENT_RESOURCES", retryable: true },
    ErrorCodeEntry{ code: 10024, name: "STREAM_INVALID_EXTERNAL_DELIVERY_SUBJECT", retryable: false },
    ErrorCodeEntry{ code: 10025, name: "INVALID_JSON", retryable: false },
    ErrorCodeEntry{ code: 10026, name: "MAXIMUM_CONSUMERS_LIMIT", retryable: false },
    ErrorCodeEntry{ code: 10027, name: "MAXIMUM_STREAMS_LIMIT", retryable: false },
    ErrorCodeEntry{ code: 10028, name: "MEMORY_RESOURCES_EXCEEDED", retryable: false },
    ErrorCodeEntry{ code: 10029, name: "MIRROR_CONSUMER_SETUP_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10030, name: "MIRROR_MAX_MESSAGE_SIZE_TOO_BIG", retryable: false },
    ErrorCodeEntry{ code: 10031, name: "MIRROR_WITH_SOURCES", retryable: false },
    ErrorCodeEntry{ code: 10032, name: "MIRROR_WITH_START_SEQUENCE_AND_TIME", retryable: false },
    ErrorCodeEntry{ code: 10033, name: "MIRROR_WITH_SUBJECT_FILTERS", retryable: false },
    ErrorCodeEntry{ code: 10034, name: "MIRROR_WITH_SUBJECTS", retryable: false },
    ErrorCodeEntry{ code: 10035, name: "NO_ACCOUNT", retryable: false },
    ErrorCodeEntry{ code: 10036, name: "NOT_SUPPORTED_IN_CLUSTER_MODE", retryable: true },
    ErrorCodeEntry{ code: 10037, name: "NO_MESSAGE_FOUND", retryable: false },
    ErrorCodeEntry{ code: 10038, name: "NOT_EMPTY_REQUEST", retryable: false },
    ErrorCodeEntry{ code: 10039, name: "JETSTREAM_NOT_ENABLED_FOR_ACCOUNT", retryable: false },
    ErrorCodeEntry{ code: 10040, name: "CLUSTER_PEER_NOT_MEMBER", retryable: true },
    ErrorCodeEntry{ code: 10041, name: "RAFT_GENERAL", retryable: false },
    ErrorCodeEntry{ code: 10042, name: "RESTORE_SUBSCRIBE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10043, name: "SEQUENCE_NOT_FOUND", retryable: false },
    ErrorCodeEntry{ code: 10044, name: "CLUSTER_SERVER_NOT_MEMBER", retryable: true },
    ErrorCodeEntry{ code: 10045, name: "SOURCE_CONSUMER_SETUP_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10046, name: "SOURCE_MAX_MESSAGE_SIZE_TOO_BIG", retryable: false },
    ErrorCodeEntry{ code: 10047, name: "STORAGE_RESOURCES_EXCEEDED", retryable: false },
    ErrorCodeEntry{ code: 10048, name: "STREAM_ASSIGNMENT", retryable: false },
    ErrorCodeEntry{ code: 10049, name: "STREAM_CREATE", retryable: false },
    ErrorCodeEntry{ code: 10050, name: "STREAM_DELETE", retryable: false },
    ErrorCodeEntry{ code: 10051, name: "STREAM_GENERALOR", retryable: false },
    ErrorCodeEntry{ code: 10052, name: "STREAM_INVALID_CONFIG", retryable: false },
    ErrorCodeEntry{ code: 10053, name: "STREAM_LIMITS", retryable: false },
    ErrorCodeEntry{ code: 10054, name: "STREAM_MESSAGE_EXCEEDS_MAXIMUM", retryable: false },
    ErrorCodeEntry{ code: 10055, name: "STREAM_MIRROR_NOT_UPDATABLE", retryable: false },
    ErrorCodeEntry{ code: 10056, name: "STREAM_MISMATCH", retryable: false },
    ErrorCodeEntry{ code: 10057, name: "STREAM_MESSAGE_DELETE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10058, name: "STREAM_NAME_EXIST", retryable: false },
    ErrorCodeEntry{ code: 10059, name: "STREAM_NOT_FOUND", retryable: false },
    ErrorCodeEntry{ code: 10060, name: "STREAM_NOT_MATCH", retryable: false },
    ErrorCodeEntry{ code: 10061, name: "STREAM_REPLICAS_NOT_UPDATABLE", retryable: false },
    ErrorCodeEntry{ code: 10062, name: "STREAM_RESTORE", retryable: false },
    ErrorCodeEntry{ code: 10063, name: "STREAM_SEQUENCE_NOT_MATCH", retryable: false },
    ErrorCodeEntry{ code: 10064, name: "STREAM_SNAPSHOT", retryable: false },
    ErrorCodeEntry{ code: 10065, name: "STREAM_SUBJECT_OVERLAP", retryable: false },
    ErrorCodeEntry{ code: 10066, name: "STREAM_CREATE_TEMPLATE", retryable: true },
    ErrorCodeEntry{ code: 10067, name: "STREAM_DELETE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10068, name: "STREAM_TEMPLATE_NOT_FOUND", retryable: true },
    ErrorCodeEntry{ code: 10069, name: "STREAM_UPDATE", retryable: false },
    ErrorCodeEntry{ code: 10070, name: "STREAM_WRONG_LAST_MESSAGE_ID", retryable: false },
    ErrorCodeEntry{ code: 10071, name: "STREAM_WRONG_LAST_SEQUENCE", retryable: false },
    ErrorCodeEntry{ code: 10072, name: "TEMP_STORAGE_FAILED", retryable: true },
    ErrorCodeEntry{ code: 10073, name: "NAME_NOT_MATCH_SUBJECT", retryable: false },
    ErrorCodeEntry{ code: 10074, name: "STREAM_REPLICAS_NOT_SUPPORTED", retryable: false },
    ErrorCodeEntry{ code: 10075, name: "PEER_REMAP", retryable: false },
    ErrorCodeEntry{ code: 10076, name: "JETSTREAM_NOT_ENABLED", retryable: false },
    ErrorCodeEntry{ code: 10077, name: "STREAM_STORE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10078, name: "CONSUMER_CONFIG_REQUIRED", retryable: false },
    ErrorCodeEntry{ code: 10079, name: "CONSUMER_DELIVER_TO_WILDCARDS", retryable: false },
    ErrorCodeEntry{ code: 10080, name: "CONSUMER_PUSH_MAX_WAITING", retryable: false },
    ErrorCodeEntry{ code: 10081, name: "CONSUMER_DELIVER_CYCLE", retryable: false },
    ErrorCodeEntry{ code: 10082, name: "CONSUMER_MAX_PENDING_ACK_POLICY_REQUIRED", retryable: false },
    ErrorCodeEntry{ code: 10083, name: "CONSUMER_SMALL_HEARTBEAT", retryable: false },
    ErrorCodeEntry{ code: 10084, name: "CONSUMER_PULL_REQUIRES_ACK", retryable: false },
    ErrorCodeEntry{ code: 10085, name: "CONSUMER_PULL_NOT_DURABLE", retryable: false },
    ErrorCodeEntry{ code: 10086, name: "CONSUMER_PULL_WITH_RATE_LIMIT", retryable: false },
    ErrorCodeEntry{ code: 10087, name: "CONSUMER_MAX_WAITING_NEGATIVE", retryable: false },
    ErrorCodeEntry{ code: 10088, name: "CONSUMER_HEARTBEAT_REQUIRES_PUSH", retryable: false },
    ErrorCodeEntry{ code: 10089, name: "CONSUMER_FLOW_CONTROL_REQUIRES_PUSH", retryable: false },
    ErrorCodeEntry{ code: 10090, name: "CONSUMER_DIRECT_REQUIRES_PUSH", retryable: false },
    ErrorCodeEntry{ code: 10091, name: "CONSUMER_DIRECT_REQUIRES_EPHEMERAL", retryable: false },
    ErrorCodeEntry{ code: 10092, name: "CONSUMER_ON_MAPPED", retryable: false },
    ErrorCodeEntry{ code: 10093, name: "CONSUMER_FILTER_NOT_SUBSET", retryable: false },
    ErrorCodeEntry{ code: 10094, name: "CONSUMER_INVALID_POLICY", retryable: false },
    ErrorCodeEntry{ code: 10095, name: "CONSUMER_INVALID_SAMPLING", retryable: false },
    ErrorCodeEntry{ code: 10096, name: "STREAM_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10097, name: "STREAM_HEADER_EXCEEDS_MAXIMUM", retryable: false },
    ErrorCodeEntry{ code: 10098, name: "CONSUMER_WQ_REQUIRES_EXPLICIT_ACK", retryable: false },
    ErrorCodeEntry{ code: 10099, name: "CONSUMER_WQ_MULTIPLE_UNFILTERED", retryable: false },
    ErrorCodeEntry{ code: 10100, name: "CONSUMER_WQ_CONSUMER_NOT_UNIQUE", retryable: false },
    ErrorCodeEntry{ code: 10101, name: "CONSUMER_WQ_CONSUMER_NOT_DELIVER_ALL", retryable: false },
    ErrorCodeEntry{ code: 10102, name: "CONSUMER_NAME_TOO_LONG", retryable: false },
    ErrorCodeEntry{ code: 10103, name: "CONSUMER_BAD_DURABLE_NAME", retryable: false },
    ErrorCodeEntry{ code: 10104, name: "CONSUMER_STORE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10105, name: "CONSUMER_EXISTING_ACTIVE", retryable: false },
    ErrorCodeEntry{ code: 10106, name: "CONSUMER_REPLACEMENT_WITH_DIFFERENT_NAME", retryable: false },
    ErrorCodeEntry{ code: 10107, name: "CONSUMER_DESCRIPTION_TOO_LONG", retryable: false },
    ErrorCodeEntry{ code: 10108, name: "CONSUMER_WITH_FLOW_CONTROL_NEEDS_HEARTBEATS", retryable: false },
    ErrorCodeEntry{ code: 10109, name: "STREAM_SEALED", retryable: false },
    ErrorCodeEntry{ code: 10110, name: "STREAM_PURGE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10111, name: "STREAM_ROLLUP_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10112, name: "CONSUMER_INVALID_DELIVER_SUBJECT", retryable: false },
    ErrorCodeEntry{ code: 10113, name: "STREAM_MAX_BYTES_REQUIRED", retryable: false },
    ErrorCodeEntry{ code: 10114, name: "CONSUMER_MAX_REQUEST_BATCH_NEGATIVE", retryable: false },
    ErrorCodeEntry{ code: 10115, name: "CONSUMER_MAX_REQUEST_EXPIRES_TO_SMALL", retryable: false },
    ErrorCodeEntry{ code: 10116, name: "CONSUMER_MAX_DELIVER_BACKOFF", retryable: false },
    ErrorCodeEntry{ code: 10117, name: "STREAM_INFO_MAX_SUBJECTS", retryable: false },
    ErrorCodeEntry{ code: 10118, name: "STREAM_OFFLINE", retryable: false },
    ErrorCodeEntry{ code: 10119, name: "CONSUMER_OFFLINE", retryable: false },
    ErrorCodeEntry{ code: 10120, name: "NO_LIMITS", retryable: false },
    ErrorCodeEntry{ code: 10121, name: "CONSUMER_MAX_PENDING_ACK_EXCESS", retryable: false },
    ErrorCodeEntry{ code: 10122, name: "STREAM_MAX_STREAM_BYTES_EXCEEDED", retryable: false },
    ErrorCodeEntry{ code: 10123, name: "STREAM_MOVE_AND_SCALE", retryable: false },
    ErrorCodeEntry{ code: 10124, name: "STREAM_MOVE_IN_PROGRESS", retryable: false },
    ErrorCodeEntry{ code: 10125, name: "CONSUMER_MAX_REQUEST_BATCH_EXCEEDED", retryable: false },
    ErrorCodeEntry{ code: 10126, name: "CONSUMER_REPLICAS_EXCEEDS_STREAM", retryable: false },
    ErrorCodeEntry{ code: 10127, name: "CONSUMER_NAME_CONTAINS_PATH_SEPARATORS", retryable: false },
    ErrorCodeEntry{ code: 10128, name: "STREAM_NAME_CONTAINS_PATH_SEPARATORS", retryable: false },
    ErrorCodeEntry{ code: 10129, name: "STREAM_MOVE_NOT_IN_PROGRESS", retryable: false },
    ErrorCodeEntry{ code: 10130, name: "STREAM_NAME_EXIST_RESTORE_FAILED", retryable: false },
    ErrorCodeEntry{ code: 10131, name: "CONSUMER_CREATE_FILTER_SUBJECT_MISMATCH", retryable: false },
    ErrorCodeEntry{ code: 10132, name: "CONSUMER_CREATE_DURABLE_AND_NAME_MISMATCH", retryable: false },
    ErrorCodeEntry{ code: 10133, name: "REPLICAS_COUNT_CANNOT_BE_NEGATIVE", retryable: false },
    ErrorCodeEntry{ code: 10134, name: "CONSUMER_REPLICAS_SHOULD_MATCH_STREAM", retryable: false },
    ErrorCodeEntry{ code: 10135, name: "CONSUMER_METADATA_LENGTH", retryable: false },
    ErrorCodeEntry{ code: 10136, name: "CONSUMER_DUPLICATE_FILTER_SUBJECTS", retryable: false },
    ErrorCodeEntry{ code: 10137, name: "CONSUMER_MULTIPLE_FILTERS_NOT_ALLOWED", retryable: false },
    ErrorCodeEntry{ code: 10138, name: "CONSUMER_OVERLAPPING_SUBJECT_FILTERS", retryable: false },
    ErrorCodeEntry{ code: 10139, name: "CONSUMER_EMPTY_FILTER", retryable: false },
    ErrorCodeEntry{ code: 10140, name: "SOURCE_DUPLICATE_DETECTED", retryable: false },
    ErrorCodeEntry{ code: 10141, name: "SOURCE_INVALID_STREAM_NAME", retryable: false },
    ErrorCodeEntry{ code: 10142, name: "MIRROR_INVALID_STREAM_NAME", retryable: false },
    ErrorCodeEntry{ code: 10143, name: "MIRROR_WITH_FIRST_SEQ", retryable: false },
    ErrorCodeEntry{ code: 10144, name: "SOURCE_MULTIPLE_FILTERS_NOT_ALLOWED", retryable: false },
    ErrorCodeEntry{ code: 10145, name: "SOURCE_INVALID_SUBJECT_FILTER", retryable: false },
    ErrorCodeEntry{ code: 10146, name: "SOURCE_INVALID_TRANSFORM_DESTINATION", retryable: false },
    ErrorCodeEntry{ code: 10147, name: "SOURCE_OVERLAPPING_SUBJECT_FILTERS", retryable: false },
    ErrorCodeEntry{ code: 10148, name: "CONSUMER_ALREADY_EXISTS", retryable: false },
    ErrorCodeEntry{ code: 10149, name: "CONSUMER_DOES_NOT_EXIST", retryable: false },
    ErrorCodeEntry{ code: 10150, name: "MIRROR_MULTIPLE_FILTERS_NOT_ALLOWED", retryable: false },
    ErrorCodeEntry{ code: 10151, name: "MIRROR_INVALID_SUBJECT_FILTER", retryable: false },
    ErrorCodeEntry{ code: 10152, name: "MIRROR_OVERLAPPING_SUBJECT_FILTERS", retryable: false },
    ErrorCodeEntry{ code: 10153, name: "CONSUMER_INACTIVE_THRESHOLD_EXCESS", retryable: false },
    ErrorCodeEntry{ code: 10154, name: "MIRROR_INVALID_TRANSFORM_DESTINATION", retryable: false },
    ErrorCodeEntry{ code: 10155, name: "STREAM_TRANSFORM_INVALID_SOURCE", retryable: false },
    ErrorCodeEntry{ code: 10156, name: "STREAM_TRANSFORM_INVALID_DESTINATION", retryable: false },
    ErrorCodeEntry{ code: 10157, name: "PEDANTIC", retryable: false },
    ErrorCodeEntry{ code: 10158, name: "STREAM_DUPLICATE_MESSAGE_CONFLICT", retryable: false },
    ErrorCodeEntry{ code: 10159, name: "CONSUMER_PRIORITY_POLICY_WITHOUT_GROUP", retryable: false },
    ErrorCodeEntry{ code: 10160, name: "CONSUMER_INVALID_PRIORITY_GROUP", retryable: false },
    ErrorCodeEntry{ code: 10161, name: "CONSUMER_EMPTY_GROUP_NAME", retryable: false },
    ErrorCodeEntry{ code: 10162, name: "CONSUMER_INVALID_GROUP_NAME", retryable: false },
    ErrorCodeEntry{ code: 10163, name: "STREAM_EXPECTED_LAST_SEQ_PER_SUBJECT_NOT_READY", retryable: false },
    ErrorCodeEntry{ code: 10164, name: "STREAM_WRONG_LAST_SEQUENCE_CONSTANT", retryable: false },
    ErrorCodeEntry{ code: 10165, name: "MESSAGE_TTL_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10166, name: "MESSAGE_TTL_DISABLED", retryable: false },
    ErrorCodeEntry{ code: 10167, name: "STREAM_TOO_MANY_REQUESTS", retryable: false },
    ErrorCodeEntry{ code: 10168, name: "MESSAGE_INCR_DISABLED", retryable: false },
    ErrorCodeEntry{ code: 10169, name: "MESSAGE_INCR_MISSING", retryable: false },
    ErrorCodeEntry{ code: 10170, name: "MESSAGE_INCR_PAYLOAD", retryable: false },
    ErrorCodeEntry{ code: 10171, name: "MESSAGE_INCR_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10172, name: "MESSAGE_COUNTER_BROKEN", retryable: false },
    ErrorCodeEntry{ code: 10173, name: "MIRROR_WITH_COUNTERS", retryable: false },
    ErrorCodeEntry{ code: 10174, name: "ATOMIC_PUBLISH_DISABLED", retryable: false },
    ErrorCodeEntry{ code: 10175, name: "ATOMIC_PUBLISH_MISSING_SEQ", retryable: false },
    ErrorCodeEntry{ code: 10176, name: "ATOMIC_PUBLISH_INCOMPLETE_BATCH", retryable: false },
    ErrorCodeEntry{ code: 10177, name: "ATOMIC_PUBLISH_UNSUPPORTED_HEADER", retryable: false },
    ErrorCodeEntry{ code: 10178, name: "CONSUMER_PUSH_WITH_PRIORITY_GROUP", retryable: false },
    ErrorCodeEntry{ code: 10179, name: "ATOMIC_PUBLISH_INVALID_BATCH_ID", retryable: false },
    ErrorCodeEntry{ code: 10180, name: "STREAM_MIN_LAST_SEQ", retryable: false },
    ErrorCodeEntry{ code: 10181, name: "CONSUMER_ACK_POLICY_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10182, name: "CONSUMER_REPLAY_POLICY_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10183, name: "CONSUMER_ACK_WAIT_NEGATIVE", retryable: false },
    ErrorCodeEntry{ code: 10184, name: "CONSUMER_BACKOFF_NEGATIVE", retryable: false },
    ErrorCodeEntry{ code: 10185, name: "REQUIRED_API_LEVEL", retryable: false },
    ErrorCodeEntry{ code: 10186, name: "MIRROR_WITH_MSG_SCHEDULES", retryable: false },
    ErrorCodeEntry{ code: 10187, name: "SOURCE_WITH_MSG_SCHEDULES", retryable: false },
    ErrorCodeEntry{ code: 10188, name: "MESSAGE_SCHEDULES_DISABLED", retryable: false },
    ErrorCodeEntry{ code: 10189, name: "MESSAGE_SCHEDULES_PATTERN_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10190, name: "MESSAGE_SCHEDULES_TARGET_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10191, name: "MESSAGE_SCHEDULES_TTL_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10192, name: "MESSAGE_SCHEDULES_ROLLUP_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10193, name: "STREAM_EXPECTED_LAST_SEQ_PER_SUBJECT_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10194, name: "STREAM_OFFLINE_REASON", retryable: false },
    ErrorCodeEntry{ code: 10195, name: "CONSUMER_OFFLINE_REASON", retryable: false },
    ErrorCodeEntry{ code: 10196, name: "CONSUMER_PRIORITY_GROUP_WITH_POLICY_NONE", retryable: false },
    ErrorCodeEntry{ code: 10197, name: "CONSUMER_PINNED_TTL_WITHOUT_PRIORITY_POLICY_NONE", retryable: false },
    ErrorCodeEntry{ code: 10198, name: "MIRROR_WITH_ATOMIC_PUBLISH", retryable: false },
    ErrorCodeEntry{ code: 10199, name: "ATOMIC_PUBLISH_TOO_LARGE_BATCH", retryable: false },
    ErrorCodeEntry{ code: 10200, name: "ATOMIC_PUBLISH_INVALID_BATCH_COMMIT", retryable: false },
    ErrorCodeEntry{ code: 10201, name: "ATOMIC_PUBLISH_CONTAINS_DUPLICATE_MESSAGE", retryable: false },
    ErrorCodeEntry{ code: 10202, name: "CLUSTER_SERVER_MEMBER_CHANGE_INFLIGHT", retryable: true },
    ErrorCodeEntry{ code: 10203, name: "MESSAGE_SCHEDULES_SOURCE_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10204, name: "CONSUMER_INVALID_RESET", retryable: false },
    ErrorCodeEntry{ code: 10205, name: "BATCH_PUBLISH_DISABLED", retryable: false },
    ErrorCodeEntry{ code: 10206, name: "BATCH_PUBLISH_INVALID_PATTERN", retryable: false },
    ErrorCodeEntry{ code: 10207, name: "BATCH_PUBLISH_INVALID_BATCH_ID", retryable: false },
    ErrorCodeEntry{ code: 10208, name: "BATCH_PUBLISH_UNKNOWN_BATCH_ID", retryable: false },
    ErrorCodeEntry{ code: 10209, name: "MIRROR_WITH_BATCH_PUBLISH", retryable: false },
    ErrorCodeEntry{ code: 10210, name: "ATOMIC_PUBLISH_TOO_MANY_INFLIGHT", retryable: false },
    ErrorCodeEntry{ code: 10211, name: "BATCH_PUBLISH_TOO_MANY_INFLIGHT", retryable: false },
    ErrorCodeEntry{ code: 10212, name: "MESSAGE_SCHEDULES_SCHEDULER_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10213, name: "MIRROR_DURABLE_CONSUMER_CFG_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10214, name: "MIRROR_CONSUMER_REQUIRES_ACK_FC", retryable: false },
    ErrorCodeEntry{ code: 10215, name: "SOURCE_DURABLE_CONSUMER_CFG_INVALID", retryable: false },
    ErrorCodeEntry{ code: 10216, name: "SOURCE_DURABLE_CONSUMER_DUPLICATE_DETECTED", retryable: false },
    ErrorCodeEntry{ code: 10217, name: "SOURCE_CONSUMER_REQUIRES_ACK_FC", retryable: false },
    ErrorCodeEntry{ code: 10218, name: "CONSUMER_ACK_FC_REQUIRES_PUSH", retryable: false },
    ErrorCodeEntry{ code: 10219, name: "CONSUMER_ACK_FC_REQUIRES_FC", retryable: false },
    ErrorCodeEntry{ code: 10220, name: "CONSUMER_ACK_FC_REQUIRES_MAX_ACK_PENDING", retryable: false },
    ErrorCodeEntry{ code: 10221, name: "CONSUMER_ACK_FC_REQUIRES_NO_ACK_WAIT", retryable: false },
    ErrorCodeEntry{ code: 10222, name: "CONSUMER_ACK_FC_REQUIRES_NO_MAX_DELIVER", retryable: false },
    ErrorCodeEntry{ code: 10223, name: "MESSAGE_SCHEDULES_TIME_ZONE_INVALID", retryable: false },
];

pub fn lookupJetStreamErrorName(code: u32): string? {
    let i: usize = 0;
    while (i < JETSTREAM_ERROR_CATALOG.len) {
        if (JETSTREAM_ERROR_CATALOG[i].code == code) { return JETSTREAM_ERROR_CATALOG[i].name; }
        i += 1;
    }
    return null;
}

pub fn isJetStreamErrorRetryable(code: u32): bool {
    let i: usize = 0;
    while (i < JETSTREAM_ERROR_CATALOG.len) {
        if (JETSTREAM_ERROR_CATALOG[i].code == code) { return JETSTREAM_ERROR_CATALOG[i].retryable; }
        i += 1;
    }
    return false;
}
