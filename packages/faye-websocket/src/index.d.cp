// Type definitions for CP

import { CAPTURING_PHASE, AT_TARGET, BUBBLING_PHASE, WsEvent, EventHandlerFn, EventListener, EventTarget } from "./event.cp";
import { CONNECTING, OPEN, CLOSING, CLOSED, CLOSE_TIMEOUT, WebSocketError, WebSocketOptions, validateCloseCode, isWebSocket, WebSocket } from "./api.cp";
import { DEFAULT_HTTP_PORT, DEFAULT_HTTPS_PORT, ParsedEndpoint, parseEndpoint, ClientOptions, Client } from "./client.cp";
import { DEFAULT_PING, DEFAULT_RETRY, HeaderPair, EventSourceOptions, SendOptions, findHeader, isEventSource, EventSource } from "./eventsource.cp";
