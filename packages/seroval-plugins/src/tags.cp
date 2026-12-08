const std = @import("std");
import { PluginInfo, PluginRegistry } from "../../seroval/src/index.cp";

pub err SerovalPluginError {
    InvalidTag,
    InvalidPayload,
    MissingField,
    UnsupportedPlugin,
    InvalidUrl,
    OutOfMemory,
}

pub const TAG_ABORT_SIGNAL: []const u8 = "seroval-plugins/web/AbortSignal";
pub const TAG_ABORT_CONTROLLER_FACTORY: []const u8 = "seroval-plugins/web/AbortControllerFactoryPlugin";
pub const TAG_BLOB: []const u8 = "seroval-plugins/web/Blob";
pub const TAG_CUSTOM_EVENT: []const u8 = "seroval-plugins/web/CustomEvent";
pub const TAG_DOM_EXCEPTION: []const u8 = "seroval-plugins/web/DOMException";
pub const TAG_EVENT: []const u8 = "seroval-plugins/web/Event";
pub const TAG_FILE: []const u8 = "seroval-plugins/web/File";
pub const TAG_FORM_DATA: []const u8 = "seroval-plugins/web/FormData";
pub const TAG_FORM_DATA_FACTORY: []const u8 = "seroval-plugins/web/FormDataFactory";
pub const TAG_HEADERS: []const u8 = "seroval-plugins/web/Headers";
pub const TAG_IMAGE_DATA: []const u8 = "seroval-plugins/web/ImageData";
pub const TAG_READABLE_STREAM_FACTORY: []const u8 = "seroval-plugins/web/ReadableStreamFactory";
pub const TAG_READABLE_STREAM: []const u8 = "seroval/plugins/web/ReadableStream";
pub const TAG_REQUEST: []const u8 = "seroval-plugins/web/Request";
pub const TAG_RESPONSE: []const u8 = "seroval-plugins/web/Response";
pub const TAG_URL: []const u8 = "seroval-plugins/web/URL";
pub const TAG_URL_SEARCH_PARAMS: []const u8 = "seroval-plugins/web/URLSearchParams";

pub enum WebPluginKind: u8 {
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
    URLSearchParams,
}

pub struct WebPluginDescriptor {
    pub kind: WebPluginKind,
    pub name: []const u8,
    pub tag: []const u8,
    pub factory_tag: ([]const u8)? = null,
    pub extends_tag: ([]const u8)? = null,
    pub supports_sync: bool = true,
    pub supports_async: bool = true,
    pub supports_binary: bool = true,
}

pub const ALL_WEB_PLUGINS: [14]WebPluginDescriptor = [
    WebPluginDescriptor{ kind: WebPluginKind.AbortSignal, name: "AbortSignalPlugin", tag: TAG_ABORT_SIGNAL, factory_tag: TAG_ABORT_CONTROLLER_FACTORY, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.Blob, name: "BlobPlugin", tag: TAG_BLOB, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.CustomEvent, name: "CustomEventPlugin", tag: TAG_CUSTOM_EVENT },
    WebPluginDescriptor{ kind: WebPluginKind.DOMException, name: "DOMExceptionPlugin", tag: TAG_DOM_EXCEPTION },
    WebPluginDescriptor{ kind: WebPluginKind.Event, name: "EventPlugin", tag: TAG_EVENT },
    WebPluginDescriptor{ kind: WebPluginKind.File, name: "FilePlugin", tag: TAG_FILE, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.FormData, name: "FormDataPlugin", tag: TAG_FORM_DATA, factory_tag: TAG_FORM_DATA_FACTORY, extends_tag: TAG_FILE, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.Headers, name: "HeadersPlugin", tag: TAG_HEADERS },
    WebPluginDescriptor{ kind: WebPluginKind.ImageData, name: "ImageDataPlugin", tag: TAG_IMAGE_DATA },
    WebPluginDescriptor{ kind: WebPluginKind.ReadableStream, name: "ReadableStreamPlugin", tag: TAG_READABLE_STREAM, factory_tag: TAG_READABLE_STREAM_FACTORY, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.Request, name: "RequestPlugin", tag: TAG_REQUEST, extends_tag: TAG_HEADERS, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.Response, name: "ResponsePlugin", tag: TAG_RESPONSE, extends_tag: TAG_HEADERS, supports_sync: false },
    WebPluginDescriptor{ kind: WebPluginKind.URL, name: "URLPlugin", tag: TAG_URL },
    WebPluginDescriptor{ kind: WebPluginKind.URLSearchParams, name: "URLSearchParamsPlugin", tag: TAG_URL_SEARCH_PARAMS },
];

pub fn findWebPluginByTag(tag: []const u8): WebPluginDescriptor? {
    for (desc of ALL_WEB_PLUGINS) {
        if (std.mem.eql(u8, desc.tag, tag)) return desc;
    }
    return null;
}

pub fn findWebPluginByKind(kind: WebPluginKind): WebPluginDescriptor {
    for (desc of ALL_WEB_PLUGINS) {
        if (desc.kind == kind) return desc;
    }
    return ALL_WEB_PLUGINS[0];
}

pub fn registerWebPlugin(
    allocator: std.mem.Allocator,
    registry: *PluginRegistry,
    kind: WebPluginKind,
): !void {
    const desc = findWebPluginByKind(kind);
    if (ftag := desc.factory_tag) {
        try registry.register(allocator, PluginInfo{ tag: ftag });
    }
    if (etag := desc.extends_tag) {
        if (parent := findWebPluginByTag(etag)) {
            try registerWebPlugin(allocator, registry, parent.kind);
        }
    }
    try registry.register(allocator, PluginInfo{ tag: desc.tag, extends_tag: desc.extends_tag });
}

pub fn registerAllWebPlugins(allocator: std.mem.Allocator, registry: *PluginRegistry): !void {
    for (desc of ALL_WEB_PLUGINS) {
        try registerWebPlugin(allocator, registry, desc.kind);
    }
}
