const std = @import("std");

pub struct WebURL {
    pub href: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned && _.href.len > 0) unsafe { allocator.free(_.href); }
    }
}

pub struct WebURLSearchParams {
    pub query: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned && _.query.len > 0) unsafe { allocator.free(_.query); }
    }
}

pub struct WebHeaderPair {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct WebHeaders {
    pub entries: std.ArrayList(WebHeaderPair) = .empty,
    pub owned: bool = false,

    pub fn append(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        try _.entries.append(allocator, WebHeaderPair{
            name: try unsafe { allocator.dupe(u8, name) },
            value: try unsafe { allocator.dupe(u8, value) },
        });
        _.owned = true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            for (e of _.entries.items) {
                if (e.name.len > 0) unsafe { allocator.free(e.name); }
                if (e.value.len > 0) unsafe { allocator.free(e.value); }
            }
        }
        _.entries.deinit(allocator);
    }
}

pub struct WebDOMException {
    pub name: []const u8 = "Error",
    pub message: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            if (_.name.len > 0) unsafe { allocator.free(_.name); }
            if (_.message.len > 0) unsafe { allocator.free(_.message); }
        }
    }
}

pub struct WebEvent {
    pub event_type: []const u8 = "",
    pub bubbles: bool = false,
    pub cancelable: bool = false,
    pub composed: bool = false,
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned && _.event_type.len > 0) unsafe { allocator.free(_.event_type); }
    }
}

pub struct WebCustomEvent {
    pub event_type: []const u8 = "",
    pub bubbles: bool = false,
    pub cancelable: bool = false,
    pub composed: bool = false,
    pub detail: []const u8 = "",
    pub has_detail: bool = false,
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            if (_.event_type.len > 0) unsafe { allocator.free(_.event_type); }
            if (_.detail.len > 0) unsafe { allocator.free(_.detail); }
        }
    }
}

pub struct WebAbortSignal {
    pub aborted: bool = false,
    pub reason: []const u8 = "",
    pub has_reason: bool = false,
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned && _.reason.len > 0) unsafe { allocator.free(_.reason); }
    }
}

pub struct WebBlob {
    pub mime_type: []const u8 = "",
    pub bytes: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            if (_.mime_type.len > 0) unsafe { allocator.free(_.mime_type); }
            if (_.bytes.len > 0) unsafe { allocator.free(_.bytes); }
        }
    }
}

pub struct WebFile {
    pub name: []const u8 = "",
    pub mime_type: []const u8 = "",
    pub last_modified: i64 = 0,
    pub bytes: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            if (_.name.len > 0) unsafe { allocator.free(_.name); }
            if (_.mime_type.len > 0) unsafe { allocator.free(_.mime_type); }
            if (_.bytes.len > 0) unsafe { allocator.free(_.bytes); }
        }
    }
}

pub struct WebFormDataEntry {
    pub key: []const u8 = "",
    pub is_file: bool = false,
    pub text_value: []const u8 = "",
    pub file_value: WebFile = WebFile{},
}

pub struct WebFormData {
    pub entries: std.ArrayList(WebFormDataEntry) = .empty,
    pub owned: bool = false,

    pub fn appendText(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        try _.entries.append(allocator, WebFormDataEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            is_file: false,
            text_value: try unsafe { allocator.dupe(u8, value) },
        });
        _.owned = true;
    }

    pub fn appendFile(*_, allocator: std.mem.Allocator, key: []const u8, file: WebFile): !void {
        try _.entries.append(allocator, WebFormDataEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            is_file: true,
            file_value: WebFile{
                name: try unsafe { allocator.dupe(u8, file.name) },
                mime_type: try unsafe { allocator.dupe(u8, file.mime_type) },
                last_modified: file.last_modified,
                bytes: try unsafe { allocator.dupe(u8, file.bytes) },
                owned: true,
            },
        });
        _.owned = true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            for (*e of _.entries.items) {
                if (e.key.len > 0) unsafe { allocator.free(e.key); }
                if (e.is_file) {
                    e.file_value.deinit(allocator);
                } else if (e.text_value.len > 0) {
                    unsafe { allocator.free(e.text_value); }
                }
            }
        }
        _.entries.deinit(allocator);
    }
}

pub struct WebImageData {
    pub width: u32 = 0,
    pub height: u32 = 0,
    pub color_space: []const u8 = "srgb",
    pub data: []const u8 = "",
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            if (_.color_space.len > 0) unsafe { allocator.free(_.color_space); }
            if (_.data.len > 0) unsafe { allocator.free(_.data); }
        }
    }
}

pub struct WebReadableStream {
    pub chunks: std.ArrayList([]const u8) = .empty,
    pub closed: bool = true,
    pub errored: bool = false,
    pub error_message: []const u8 = "",
    pub owned: bool = false,

    pub fn pushChunk(*_, allocator: std.mem.Allocator, chunk: []const u8): !void {
        try _.chunks.append(allocator, try unsafe { allocator.dupe(u8, chunk) });
        _.owned = true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            for (c of _.chunks.items) {
                if (c.len > 0) unsafe { allocator.free(c); }
            }
            if (_.error_message.len > 0) unsafe { allocator.free(_.error_message); }
        }
        _.chunks.deinit(allocator);
    }
}

pub struct WebRequest {
    pub url: []const u8 = "",
    pub method: []const u8 = "GET",
    pub mode: []const u8 = "cors",
    pub credentials: []const u8 = "same-origin",
    pub cache: []const u8 = "default",
    pub redirect: []const u8 = "follow",
    pub referrer: []const u8 = "about:client",
    pub referrer_policy: []const u8 = "",
    pub integrity: []const u8 = "",
    pub keepalive: bool = false,
    pub headers: WebHeaders = WebHeaders{},
    pub body: ([]const u8)? = null,
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
        if (_.owned) {
            if (_.url.len > 0) unsafe { allocator.free(_.url); }
            if (_.method.len > 0) unsafe { allocator.free(_.method); }
            if (_.mode.len > 0) unsafe { allocator.free(_.mode); }
            if (_.credentials.len > 0) unsafe { allocator.free(_.credentials); }
            if (_.cache.len > 0) unsafe { allocator.free(_.cache); }
            if (_.redirect.len > 0) unsafe { allocator.free(_.redirect); }
            if (_.referrer.len > 0) unsafe { allocator.free(_.referrer); }
            if (_.referrer_policy.len > 0) unsafe { allocator.free(_.referrer_policy); }
            if (_.integrity.len > 0) unsafe { allocator.free(_.integrity); }
            if (b := _.body) {
                if (b.len > 0) unsafe { allocator.free(b); }
            }
        }
    }
}

pub struct WebResponse {
    pub status: u16 = 200,
    pub status_text: []const u8 = "",
    pub headers: WebHeaders = WebHeaders{},
    pub body: ([]const u8)? = null,
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
        if (_.owned) {
            if (_.status_text.len > 0) unsafe { allocator.free(_.status_text); }
            if (b := _.body) {
                if (b.len > 0) unsafe { allocator.free(b); }
            }
        }
    }
}
