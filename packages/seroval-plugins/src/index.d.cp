// Type definitions for CP

export error SerovalPluginError { InvalidTag, InvalidPayload, MissingField, UnsupportedPlugin, InvalidUrl, OutOfMemory }

export enum WebPluginKind {
    AbortSignal,
    Blob,
    CustomEvent,
    DOMException,
    Event,
    File,
    FormData,
    Headers,
    ImageData,
    ReadableStream,
    Request,
    Response,
    URL,
    URLSearchParams
}

export class WebPluginDescriptor {
    kind: WebPluginKind,
    name: &[]u8,
    tag: &[]u8,
    factory_tag: (&[]u8)?,
    extends_tag: (&[]u8)?,
    supports_sync: bool,
    supports_async: bool,
    supports_binary: bool,
}

export fn findWebPluginByTag(tag: &[]u8): WebPluginDescriptor?;
export fn findWebPluginByKind(kind: WebPluginKind): WebPluginDescriptor;
export fn registerWebPlugin(allocator: std.mem.Allocator, registry: &mut PluginRegistry, kind: WebPluginKind): !void;
export fn registerAllWebPlugins(allocator: std.mem.Allocator, registry: &mut PluginRegistry): !void;
export class WebURL {
    href: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebURLSearchParams {
    query: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebHeaderPair {
    name: &[]u8,
    value: &[]u8,
}

export class WebHeaders {
    entries: std.ArrayList(WebHeaderPair),
    owned: bool,
    fn append(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebDOMException {
    name: &[]u8,
    message: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebEvent {
    event_type: &[]u8,
    bubbles: bool,
    cancelable: bool,
    composed: bool,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebCustomEvent {
    event_type: &[]u8,
    bubbles: bool,
    cancelable: bool,
    composed: bool,
    detail: &[]u8,
    has_detail: bool,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebAbortSignal {
    aborted: bool,
    reason: &[]u8,
    has_reason: bool,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebBlob {
    mime_type: &[]u8,
    bytes: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebFile {
    name: &[]u8,
    mime_type: &[]u8,
    last_modified: i64,
    bytes: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebFormDataEntry {
    key: &[]u8,
    is_file: bool,
    text_value: &[]u8,
    file_value: WebFile,
}

export class WebFormData {
    entries: std.ArrayList(WebFormDataEntry),
    owned: bool,
    fn appendText(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn appendFile(_: auto, allocator: std.mem.Allocator, key: &[]u8, file: WebFile): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebImageData {
    width: u32,
    height: u32,
    color_space: &[]u8,
    data: &[]u8,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebReadableStream {
    chunks: std.ArrayList([]const u8),
    closed: bool,
    errored: bool,
    error_message: &[]u8,
    owned: bool,
    fn pushChunk(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebRequest {
    url: &[]u8,
    method: &[]u8,
    mode: &[]u8,
    credentials: &[]u8,
    cache: &[]u8,
    redirect: &[]u8,
    referrer: &[]u8,
    referrer_policy: &[]u8,
    integrity: &[]u8,
    keepalive: bool,
    headers: WebHeaders,
    body: (&[]u8)?,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WebResponse {
    status: u16,
    status_text: &[]u8,
    headers: WebHeaders,
    body: (&[]u8)?,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodeURL(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebURL): !usize;
export fn decodeURL(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebURL;
export fn serializeURL(allocator: std.mem.Allocator, value: WebURL): ![]u8;
export fn encodeURLSearchParams(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebURLSearchParams): !usize;
export fn decodeURLSearchParams(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebURLSearchParams;
export fn serializeURLSearchParams(allocator: std.mem.Allocator, value: WebURLSearchParams): ![]u8;
export fn encodeHeaders(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebHeaders): !usize;
export fn decodeHeaders(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebHeaders;
export fn serializeHeaders(allocator: std.mem.Allocator, value: WebHeaders): ![]u8;
export fn encodeDOMException(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebDOMException): !usize;
export fn decodeDOMException(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebDOMException;
export fn serializeDOMException(allocator: std.mem.Allocator, value: WebDOMException): ![]u8;
export fn encodeEvent(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebEvent): !usize;
export fn decodeEvent(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebEvent;
export fn serializeEvent(allocator: std.mem.Allocator, value: WebEvent): ![]u8;
export fn encodeCustomEvent(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebCustomEvent): !usize;
export fn decodeCustomEvent(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebCustomEvent;
export fn serializeCustomEvent(allocator: std.mem.Allocator, value: WebCustomEvent): ![]u8;
export fn encodeAbortSignal(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebAbortSignal): !usize;
export fn decodeAbortSignal(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebAbortSignal;
export fn serializeAbortSignal(allocator: std.mem.Allocator, value: WebAbortSignal): ![]u8;
export fn encodeBlob(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebBlob): !usize;
export fn decodeBlob(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebBlob;
export fn serializeBlob(allocator: std.mem.Allocator, value: WebBlob): ![]u8;
export fn encodeFile(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebFile): !usize;
export fn decodeFile(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebFile;
export fn serializeFile(allocator: std.mem.Allocator, value: WebFile): ![]u8;
export fn encodeFormData(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebFormData): !usize;
export fn decodeFormData(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebFormData;
export fn serializeFormData(allocator: std.mem.Allocator, value: WebFormData): ![]u8;
export fn encodeImageData(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebImageData): !usize;
export fn decodeImageData(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebImageData;
export fn serializeImageData(allocator: std.mem.Allocator, value: WebImageData): ![]u8;
export fn encodeReadableStream(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebReadableStream): !usize;
export fn decodeReadableStream(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebReadableStream;
export fn encodeRequest(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebRequest): !usize;
export fn decodeRequest(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebRequest;
export fn serializeRequest(allocator: std.mem.Allocator, value: WebRequest): ![]u8;
export fn encodeResponse(allocator: std.mem.Allocator, pool: &mut ValuePool, value: WebResponse): !usize;
export fn decodeResponse(allocator: std.mem.Allocator, pool: &ValuePool, custom_id: usize): !WebResponse;
export fn serializeResponse(allocator: std.mem.Allocator, value: WebResponse): ![]u8;
