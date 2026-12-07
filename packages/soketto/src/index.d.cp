// Type definitions for CP

import { TWO_EXT, EIGHT_EXT, MAX_CONTROL_PAYLOAD, DEFAULT_MAX_DATA_SIZE, BaseError, OpCode, Header, applyMaskInPlace, applyMaskU32, DecodedHeader, DecodedFrame, BaseCodec } from "./base.cp";
import { DataError, CLOSE_NORMAL, CLOSE_GOING_AWAY, CLOSE_PROTOCOL_ERROR, CLOSE_UNSUPPORTED_DATA, CLOSE_NO_STATUS, CLOSE_ABNORMAL, CLOSE_INVALID_PAYLOAD, CLOSE_POLICY_VIOLATION, CLOSE_MESSAGE_TOO_BIG, CLOSE_MANDATORY_EXTENSION, CLOSE_INTERNAL_ERROR, CLOSE_SERVICE_RESTART, CLOSE_TRY_AGAIN_LATER, CLOSE_BAD_GATEWAY, CLOSE_TLS_HANDSHAKE, isValidCloseCode, CloseReason, ByteSlice125, DataKind, Data, IncomingKind, Incoming } from "./data.cp";
import { SERVER_NO_CONTEXT_TAKEOVER, SERVER_MAX_WINDOW_BITS, CLIENT_NO_CONTEXT_TAKEOVER, CLIENT_MAX_WINDOW_BITS, PERMESSAGE_DEFLATE_NAME, ExtensionError, Param, ParsedExtension, parseExtensionEntry, formatExtensionEntry, DeflateMode, Deflate } from "./extension.cp";
import { WEBSOCKET_GUID, MAX_NUM_HEADERS, MAX_HEADERS_SIZE, SEC_WEBSOCKET_EXTENSIONS, SEC_WEBSOCKET_PROTOCOL, SEC_WEBSOCKET_KEY, SEC_WEBSOCKET_ACCEPT, SEC_WEBSOCKET_VERSION, HandshakeError, HttpHeader, generateAcceptKey, generateClientKey, headerValueContainsToken, findHeader, expectHeaderToken, ParsedHttpRequest, ParsedHttpResponse, parseHttpRequest, parseHttpResponse, statusReasonPhrase, ServerResponseKind, ServerResponse, ClientHandshake, ClientRequest, isUpgradeRequest, ServerHandshake } from "./handshake.cp";
import { MAX_MESSAGE_SIZE, MAX_FRAME_SIZE, Mode, ConnectionError, ConnectionConfig, Sender, CloseAnswer, closeAnswer, Receiver, ConnectionPair, ConnectionBuilder } from "./connection.cp";
import { HeaderMap, negotiateSubprotocol, ExtensionList, parseExtensionList, HttpUpgradeRequest, HttpUpgradeResponse, HttpHandshakeServer } from "./handshake_http.cp";
import { StorageKind, Storage, IncrementalUtf8Validator, BufferedReceiver, sendTextFragmented, flushPendingPong } from "./stream.cp";
export enum ParsingStatus {
    Done,
    NeedMore
}

