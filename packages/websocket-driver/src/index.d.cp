// Type definitions for CP

import { HeaderEntry, Headers, StreamReader } from "./headers.cp";
import { HttpParserMode, HttpParseError, HttpParser, headerContainsToken } from "./http_parser.cp";
import { WS_GUID, OPCODE_CONTINUATION, OPCODE_TEXT, OPCODE_BINARY, OPCODE_CLOSE, OPCODE_PING, OPCODE_PONG, CLOSE_NORMAL, CLOSE_GOING_AWAY, CLOSE_PROTOCOL_ERROR, CLOSE_UNACCEPTABLE, CLOSE_INVALID_ENCODING, CLOSE_POLICY_VIOLATION, CLOSE_TOO_LARGE, CLOSE_EXTENSION_ERROR, CLOSE_UNEXPECTED_ERROR, isValidOpcode, isControlOpcode, isValidCloseCode, WsFrame, WsMessage, applyMask, generateAccept, generateKey } from "./frame.cp";
import { DriverState, DriverEventKind, DriverEvent, DriverOptions, HybiDriver } from "./hybi.cp";
import { spacesInKey, numberFromKey, computeDraft76Digest, Draft75Driver, Draft76Driver } from "./draft.cp";
import { WsUrlError, ParsedWsUrl, parseWsUrl, isWebSocket, isSecureRequest, ClientDriver, ServerDriver, ProxyDriver } from "./client_server.cp";
