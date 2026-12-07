// Backend (server -> client) PostgreSQL v3.0 wire message parsers.
// 1:1 port of crates.io/postgres-protocol@0.6.13 src/message/backend.rs.
const std = @import("std");
import { Oid, ByteCursor } from "./buf.cp";

pub const PARSE_COMPLETE_TAG: u8 = '1';
pub const BIND_COMPLETE_TAG: u8 = '2';
pub const CLOSE_COMPLETE_TAG: u8 = '3';
pub const NOTIFICATION_RESPONSE_TAG: u8 = 'A';
pub const COPY_DONE_TAG: u8 = 'c';
pub const COMMAND_COMPLETE_TAG: u8 = 'C';
pub const COPY_DATA_TAG: u8 = 'd';
pub const DATA_ROW_TAG: u8 = 'D';
pub const ERROR_RESPONSE_TAG: u8 = 'E';
pub const COPY_IN_RESPONSE_TAG: u8 = 'G';
pub const COPY_OUT_RESPONSE_TAG: u8 = 'H';
pub const EMPTY_QUERY_RESPONSE_TAG: u8 = 'I';
pub const BACKEND_KEY_DATA_TAG: u8 = 'K';
pub const NO_DATA_TAG: u8 = 'n';
pub const NOTICE_RESPONSE_TAG: u8 = 'N';
pub const AUTHENTICATION_TAG: u8 = 'R';
pub const PORTAL_SUSPENDED_TAG: u8 = 's';
pub const PARAMETER_STATUS_TAG: u8 = 'S';
pub const PARAMETER_DESCRIPTION_TAG: u8 = 't';
pub const ROW_DESCRIPTION_TAG: u8 = 'T';
pub const READY_FOR_QUERY_TAG: u8 = 'Z';

/// 5-byte PostgreSQL backend message header (`tag: u8`, `len: i32`).
pub struct Header {
    pub msg_tag: u8,
    pub msg_len: i32,

    /// Parses a 5-byte header from `buf`, returning `null` if fewer than 5 bytes are available.
    pub static fn parse(buf: []const u8): !Header? {
        if (buf.len < 5) {
            return null;
        }
        const t = buf[0];
        const l = std.mem.readInt(i32, buf[1..5], .big);
        if (l < 4) {
            return error.InvalidMessageLength;
        }
        return Header { msg_tag: t, msg_len: l };
    }

    pub fn tag(): u8 {
        return _.msg_tag;
    }

    pub fn len(): i32 {
        return _.msg_len;
    }
}

/// Inclusive-exclusive byte range within a `DataRowBody` buffer.
pub struct ByteRange {
    pub start: usize,
    pub end: usize,
}

pub struct AuthenticationMd5PasswordBody {
    pub salt_bytes: [4]u8,

    pub fn salt(): [4]u8 {
        return _.salt_bytes;
    }
}

pub struct AuthenticationGssContinueBody {
    pub raw: []const u8,

    pub fn data(): []const u8 {
        return _.raw;
    }
}

/// Iterator over NUL-terminated SASL mechanism names in `AuthenticationSaslBody`.
pub struct SaslMechanisms {
    pub slice: []const u8,
    pub pos: usize,

    pub fn next(*_): !([]const u8)? {
        if (_.pos >= _.slice.len) {
            return error.UnexpectedEof;
        }
        if (_.slice[_.pos] == 0) {
            _.pos += 1;
            return null;
        }
        const rem = _.slice[_.pos..];
        const nul = std.mem.indexOfScalar(u8, rem, 0) orelse return error.InvalidCstr;
        const name = rem[0..nul];
        _.pos += nul + 1;
        return name;
    }
}

pub struct AuthenticationSaslBody {
    pub raw: []const u8,

    pub fn mechanisms(): SaslMechanisms {
        return SaslMechanisms { slice: _.raw, pos: 0 };
    }
}

pub struct AuthenticationSaslContinueBody {
    pub raw: []const u8,

    pub fn data(): []const u8 {
        return _.raw;
    }
}

pub struct AuthenticationSaslFinalBody {
    pub raw: []const u8,

    pub fn data(): []const u8 {
        return _.raw;
    }
}

pub struct BackendKeyDataBody {
    pub pid: i32,
    pub key: i32,

    pub fn processId(): i32 {
        return _.pid;
    }

    pub fn secretKey(): i32 {
        return _.key;
    }
}

pub struct CommandCompleteBody {
    pub tag_str: []const u8,

    pub fn tag(): []const u8 {
        return _.tag_str;
    }
}

pub struct CopyDataBody {
    pub raw: []const u8,

    pub fn data(): []const u8 {
        return _.raw;
    }
}

/// Iterator over big-endian `u16` column format codes in `CopyInResponse` / `CopyOutResponse`.
pub struct ColumnFormats {
    pub cursor: ByteCursor,
    pub remaining_count: u16,

    pub fn next(*_): !u16? {
        if (_.remaining_count == 0) {
            return null;
        }
        const v = try _.cursor.readU16();
        _.remaining_count -= 1;
        return v;
    }
}

pub struct CopyInResponseBody {
    pub fmt: u8,
    pub num_cols: u16,
    pub raw_formats: []const u8,

    pub fn format(): u8 {
        return _.fmt;
    }

    pub fn columnFormats(): ColumnFormats {
        return ColumnFormats {
            cursor: ByteCursor.new(_.raw_formats),
            remaining_count: _.num_cols,
        };
    }
}

pub struct CopyOutResponseBody {
    pub fmt: u8,
    pub num_cols: u16,
    pub raw_formats: []const u8,

    pub fn format(): u8 {
        return _.fmt;
    }

    pub fn columnFormats(): ColumnFormats {
        return ColumnFormats {
            cursor: ByteCursor.new(_.raw_formats),
            remaining_count: _.num_cols,
        };
    }
}

/// Iterator over column byte ranges in a `DataRowBody` (`null` represents SQL `NULL`).
pub struct DataRowRanges {
    pub raw: []const u8,
    pub pos: usize,
    pub remaining_cols: u16,

    /// Advances to the next column. Returns `null` when no columns remain.
    /// When a column is present, returns a `ByteRange?` (`null` inside means SQL `NULL`).
    pub fn next(*_): !(ByteRange?)? {
        if (_.remaining_cols == 0) {
            return null;
        }
        if (_.raw.len - _.pos < 4) {
            return error.UnexpectedEof;
        }
        const col_len = std.mem.readInt(i32, _.raw[_.pos..][0..4], .big);
        _.pos += 4;
        _.remaining_cols -= 1;
        if (col_len < 0) {
            return @as(ByteRange?, null);
        }
        const ulen: usize = @intCast(col_len);
        if (_.raw.len - _.pos < ulen) {
            return error.UnexpectedEof;
        }
        const start = _.pos;
        _.pos += ulen;
        return @as(ByteRange?, ByteRange { start: start, end: _.pos });
    }
}

pub struct DataRowBody {
    pub raw: []const u8,
    pub num_cols: u16,

    pub fn ranges(): DataRowRanges {
        return DataRowRanges {
            raw: _.raw,
            pos: 0,
            remaining_cols: _.num_cols,
        };
    }

    pub fn buffer(): []const u8 {
        return _.raw;
    }
}

pub struct ErrorField {
    pub field_type: u8,
    pub field_value: []const u8,

    pub fn typeByte(): u8 {
        return _.field_type;
    }

    pub fn value(): []const u8 {
        return _.field_value;
    }
}

pub struct ErrorFields {
    pub cursor: ByteCursor,

    pub fn next(*_): !ErrorField? {
        const t = try _.cursor.readU8();
        if (t == 0) {
            return null;
        }
        const val = try _.cursor.readCstr();
        return ErrorField { field_type: t, field_value: val };
    }
}

pub struct ErrorResponseBody {
    pub raw: []const u8,

    pub fn fields(): ErrorFields {
        return ErrorFields { cursor: ByteCursor.new(_.raw) };
    }
}

pub struct NoticeResponseBody {
    pub raw: []const u8,

    pub fn fields(): ErrorFields {
        return ErrorFields { cursor: ByteCursor.new(_.raw) };
    }
}

pub struct NotificationResponseBody {
    pub pid: i32,
    pub chan: []const u8,
    pub msg: []const u8,

    pub fn processId(): i32 {
        return _.pid;
    }

    pub fn channel(): []const u8 {
        return _.chan;
    }

    pub fn message(): []const u8 {
        return _.msg;
    }
}

pub struct Parameters {
    pub cursor: ByteCursor,
    pub remaining_count: u16,

    pub fn next(*_): !Oid? {
        if (_.remaining_count == 0) {
            return null;
        }
        const oid = try _.cursor.readU32();
        _.remaining_count -= 1;
        return oid;
    }
}

pub struct ParameterDescriptionBody {
    pub raw: []const u8,
    pub num_params: u16,

    pub fn parameters(): Parameters {
        return Parameters {
            cursor: ByteCursor.new(_.raw),
            remaining_count: _.num_params,
        };
    }
}

pub struct ParameterStatusBody {
    pub param_name: []const u8,
    pub param_value: []const u8,

    pub fn name(): []const u8 {
        return _.param_name;
    }

    pub fn value(): []const u8 {
        return _.param_value;
    }
}

pub struct ReadyForQueryBody {
    pub tx_status: u8,

    /// `'I'` = idle, `'T'` = in transaction block, `'E'` = in failed transaction block.
    pub fn status(): u8 {
        return _.tx_status;
    }
}

pub struct Field {
    pub col_name: []const u8,
    pub table_oid_val: Oid,
    pub column_id_val: i16,
    pub type_oid_val: Oid,
    pub type_size_val: i16,
    pub type_modifier_val: i32,
    pub format_val: i16,

    pub fn name(): []const u8 { return _.col_name; }
    pub fn tableOid(): Oid { return _.table_oid_val; }
    pub fn columnId(): i16 { return _.column_id_val; }
    pub fn typeOid(): Oid { return _.type_oid_val; }
    pub fn typeSize(): i16 { return _.type_size_val; }
    pub fn typeModifier(): i32 { return _.type_modifier_val; }
    pub fn format(): i16 { return _.format_val; }
}

pub struct Fields {
    pub cursor: ByteCursor,
    pub remaining_fields: u16,

    pub fn next(*_): !Field? {
        if (_.remaining_fields == 0) {
            return null;
        }
        const name = try _.cursor.readCstr();
        const table_oid = try _.cursor.readU32();
        const column_id = try _.cursor.readI16();
        const type_oid = try _.cursor.readU32();
        const type_size = try _.cursor.readI16();
        const type_modifier = try _.cursor.readI32();
        const fmt = try _.cursor.readI16();
        _.remaining_fields -= 1;
        return Field {
            col_name: name,
            table_oid_val: table_oid,
            column_id_val: column_id,
            type_oid_val: type_oid,
            type_size_val: type_size,
            type_modifier_val: type_modifier,
            format_val: fmt,
        };
    }
}

pub struct RowDescriptionBody {
    pub raw: []const u8,
    pub num_fields: u16,

    pub fn fields(): Fields {
        return Fields {
            cursor: ByteCursor.new(_.raw),
            remaining_fields: _.num_fields,
        };
    }
}

/// Decoded PostgreSQL backend message union covering all 31 standard v3.0 message variants.
/// Mirrors `postgres_protocol::message::backend::Message`.
pub union Message {
    AuthenticationOk: void,
    AuthenticationKerberosV5: void,
    AuthenticationCleartextPassword: void,
    AuthenticationMd5Password: AuthenticationMd5PasswordBody,
    AuthenticationScmCredential: void,
    AuthenticationGss: void,
    AuthenticationSspi: void,
    AuthenticationGssContinue: AuthenticationGssContinueBody,
    AuthenticationSasl: AuthenticationSaslBody,
    AuthenticationSaslContinue: AuthenticationSaslContinueBody,
    AuthenticationSaslFinal: AuthenticationSaslFinalBody,
    BackendKeyData: BackendKeyDataBody,
    BindComplete: void,
    CloseComplete: void,
    CommandComplete: CommandCompleteBody,
    CopyData: CopyDataBody,
    CopyDone: void,
    CopyInResponse: CopyInResponseBody,
    CopyOutResponse: CopyOutResponseBody,
    DataRow: DataRowBody,
    EmptyQueryResponse: void,
    ErrorResponse: ErrorResponseBody,
    NoData: void,
    NoticeResponse: NoticeResponseBody,
    NotificationResponse: NotificationResponseBody,
    ParameterDescription: ParameterDescriptionBody,
    ParameterStatus: ParameterStatusBody,
    ParseComplete: void,
    PortalSuspended: void,
    ReadyForQuery: ReadyForQueryBody,
    RowDescription: RowDescriptionBody,
}

/// Result of `parseMessage`: the parsed `Message` and total bytes consumed from the input buffer.
pub struct ParsedMessage {
    pub message: Message,
    pub consumed: usize,
}

/// Parses the next complete backend message from `buf`, returning `null` if more bytes are needed.
/// Mirrors `postgres_protocol::message::backend::Message::parse`.
pub fn parseMessage(buf: []const u8): !ParsedMessage? {
    const hdr = (try Header.parse(buf)) orelse return null;
    const total_len: usize = @as(usize, @intCast(hdr.msg_len)) + 1;
    if (buf.len < total_len) {
        return null;
    }

    let cursor = ByteCursor.new(buf[5..total_len]);
    const msg: Message = switch (hdr.msg_tag) {
        PARSE_COMPLETE_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { ParseComplete: {} };
        },
        BIND_COMPLETE_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { BindComplete: {} };
        },
        CLOSE_COMPLETE_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { CloseComplete: {} };
        },
        NOTIFICATION_RESPONSE_TAG => blk: {
            const pid = try cursor.readI32();
            const chan = try cursor.readCstr();
            const payload = try cursor.readCstr();
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message {
                NotificationResponse: NotificationResponseBody {
                    pid: pid,
                    chan: chan,
                    msg: payload,
                },
            };
        },
        COPY_DONE_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { CopyDone: {} };
        },
        COMMAND_COMPLETE_TAG => blk: {
            const tag_s = try cursor.readCstr();
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { CommandComplete: CommandCompleteBody { tag_str: tag_s } };
        },
        COPY_DATA_TAG => Message { CopyData: CopyDataBody { raw: cursor.rest() } },
        DATA_ROW_TAG => blk: {
            const num_cols = try cursor.readU16();
            break :blk Message { DataRow: DataRowBody { raw: cursor.rest(), num_cols: num_cols } };
        },
        ERROR_RESPONSE_TAG => Message { ErrorResponse: ErrorResponseBody { raw: cursor.rest() } },
        COPY_IN_RESPONSE_TAG => blk: {
            const fmt = try cursor.readU8();
            const num_cols = try cursor.readU16();
            break :blk Message {
                CopyInResponse: CopyInResponseBody {
                    fmt: fmt,
                    num_cols: num_cols,
                    raw_formats: cursor.rest(),
                },
            };
        },
        COPY_OUT_RESPONSE_TAG => blk: {
            const fmt = try cursor.readU8();
            const num_cols = try cursor.readU16();
            break :blk Message {
                CopyOutResponse: CopyOutResponseBody {
                    fmt: fmt,
                    num_cols: num_cols,
                    raw_formats: cursor.rest(),
                },
            };
        },
        EMPTY_QUERY_RESPONSE_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { EmptyQueryResponse: {} };
        },
        BACKEND_KEY_DATA_TAG => blk: {
            const pid = try cursor.readI32();
            const key = try cursor.readI32();
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { BackendKeyData: BackendKeyDataBody { pid: pid, key: key } };
        },
        NO_DATA_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { NoData: {} };
        },
        NOTICE_RESPONSE_TAG => Message { NoticeResponse: NoticeResponseBody { raw: cursor.rest() } },
        AUTHENTICATION_TAG => blk: {
            const auth_tag = try cursor.readI32();
            const auth_msg: Message = switch (auth_tag) {
                0 => Message { AuthenticationOk: {} },
                2 => Message { AuthenticationKerberosV5: {} },
                3 => Message { AuthenticationCleartextPassword: {} },
                5 => b5: {
                    const s = try cursor.readBytes(4);
                    if (!cursor.isEmpty()) return error.InvalidMessageLength;
                    const salt4: [4]u8 = [s[0], s[1], s[2], s[3]];
                    break :b5 Message {
                        AuthenticationMd5Password: AuthenticationMd5PasswordBody {
                            salt_bytes: salt4,
                        },
                    };
                },
                6 => Message { AuthenticationScmCredential: {} },
                7 => Message { AuthenticationGss: {} },
                8 => Message { AuthenticationGssContinue: AuthenticationGssContinueBody { raw: cursor.rest() } },
                9 => Message { AuthenticationSspi: {} },
                10 => Message { AuthenticationSasl: AuthenticationSaslBody { raw: cursor.rest() } },
                11 => Message { AuthenticationSaslContinue: AuthenticationSaslContinueBody { raw: cursor.rest() } },
                12 => Message { AuthenticationSaslFinal: AuthenticationSaslFinalBody { raw: cursor.rest() } },
                else => return error.UnknownAuthTag,
            };
            break :blk auth_msg;
        },
        PORTAL_SUSPENDED_TAG => blk: {
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { PortalSuspended: {} };
        },
        PARAMETER_STATUS_TAG => blk: {
            const pname = try cursor.readCstr();
            const pval = try cursor.readCstr();
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message {
                ParameterStatus: ParameterStatusBody {
                    param_name: pname,
                    param_value: pval,
                },
            };
        },
        PARAMETER_DESCRIPTION_TAG => blk: {
            const n = try cursor.readU16();
            break :blk Message {
                ParameterDescription: ParameterDescriptionBody {
                    raw: cursor.rest(),
                    num_params: n,
                },
            };
        },
        ROW_DESCRIPTION_TAG => blk: {
            const n = try cursor.readU16();
            break :blk Message {
                RowDescription: RowDescriptionBody {
                    raw: cursor.rest(),
                    num_fields: n,
                },
            };
        },
        READY_FOR_QUERY_TAG => blk: {
            const status = try cursor.readU8();
            if (!cursor.isEmpty()) return error.InvalidMessageLength;
            break :blk Message { ReadyForQuery: ReadyForQueryBody { tx_status: status } };
        },
        else => return error.UnknownMessageTag,
    };

    return ParsedMessage { message: msg, consumed: total_len };
}
