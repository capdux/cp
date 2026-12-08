// packages/nodemailer/src/mail_composer.cp
// High-level MailComposer (text/html/amp/watchHtml/icalEvent/alternatives/
// attachments/inline CID/priority/list headers -> MimeNode tree) migrated
// from nodemailer@10.6.4 (`mail-composer/index.js`).

import { MimeNode, TransferEncoding } from "./mime_node.cp";
import { detectMimeType } from "./mime_types.cp";

const std = @import("std");

pub const MailPriority = enum(u8) {
    normal = 0,
    high = 1,
    low = 2,
};

pub const MailAttachment = struct {
    filename: ([]const u8)? = null,
    content: []const u8 = "",
    contentType: ([]const u8)? = null,
    cid: ([]const u8)? = null,
    contentDisposition: ([]const u8)? = null,
};

pub const IcalEvent = struct {
    method: []const u8 = "PUBLISH",
    filename: []const u8 = "invite.ics",
    content: []const u8 = "",
};

pub const ListHeaders = struct {
    help: ([]const u8)? = null,
    unsubscribe: ([]const u8)? = null,
    subscribe: ([]const u8)? = null,
    post: ([]const u8)? = null,
    owner: ([]const u8)? = null,
    archive: ([]const u8)? = null,
};

pub const CustomHeader = struct {
    key: []const u8,
    value: []const u8,
};

pub const MailOptions = struct {
    sender: ([]const u8)? = null,
    to: ([]const u8)? = null,
    cc: ([]const u8)? = null,
    bcc: ([]const u8)? = null,
    replyTo: ([]const u8)? = null,
    inReplyTo: ([]const u8)? = null,
    references: ([]const u8)? = null,
    subject: ([]const u8)? = null,
    text: ([]const u8)? = null,
    html: ([]const u8)? = null,
    watchHtml: ([]const u8)? = null,
    amp: ([]const u8)? = null,
    icalEvent: IcalEvent? = null,
    messageId: ([]const u8)? = null,
    date: ([]const u8)? = null,
    priority: MailPriority = .normal,
    attachments: []const MailAttachment = &.{},
    headers: []const CustomHeader = &.{},
    list: ListHeaders? = null,
    textEncoding: TransferEncoding? = null,
};

pub struct MailComposer {
    alloc: std.mem.Allocator,
    mail: MailOptions,

    pub static fn init(alloc: std.mem.Allocator, mail: MailOptions): MailComposer {
        return .{ alloc: alloc, mail: mail };
    }

    pub fn compile(): !MimeNode {
        // Count alternatives and attachments
        let alt_count: usize = 0;
        if (_.mail.text != null) alt_count += 1;
        if (_.mail.watchHtml != null) alt_count += 1;
        if (_.mail.amp != null) alt_count += 1;
        if (_.mail.html != null) alt_count += 1;
        if (_.mail.icalEvent != null) alt_count += 1;

        let inline_count: usize = 0;
        let attached_count: usize = 0;
        for (att of _.mail.attachments) {
            if (att.cid != null) {
                inline_count += 1;
            } else {
                attached_count += 1;
            }
        }

        let root_ct: []const u8 = "text/plain";
        if (attached_count > 0) {
            root_ct = "multipart/mixed";
        } else if (inline_count > 0) {
            root_ct = "multipart/related";
        } else if (alt_count > 1) {
            root_ct = "multipart/alternative";
        } else if (_.mail.html != null) {
            root_ct = "text/html";
        } else if (_.mail.amp != null) {
            root_ct = "text/x-amp-html";
        } else if (_.mail.watchHtml != null) {
            root_ct = "text/watch-html";
        }

        let root = try MimeNode.init(_.alloc, root_ct, null);
        errdefer root.deinit();

        try _.applyRootHeaders(&root);

        if (!root.is_multipart) {
            root.text_encoding = _.mail.textEncoding;
            if (t := _.mail.text) {
                try root.setContent(t);
            } else if (h := _.mail.html) {
                try root.setContent(h);
            } else if (a := _.mail.amp) {
                try root.setContent(a);
            } else if (w := _.mail.watchHtml) {
                try root.setContent(w);
            }
            return root;
        }

        // Build multipart hierarchy: mixed -> related -> alternative
        {
            const content_parent: *MimeNode = if (attached_count > 0 and inline_count > 0)
                try root.createChild("multipart/related", null)
            else
                &root;
            const alt_parent: *MimeNode = if (alt_count > 1 and !std.mem.eql(u8, content_parent.content_type, "multipart/alternative"))
                try content_parent.createChild("multipart/alternative", null)
            else
                content_parent;

            if (t := _.mail.text) {
                const n = try alt_parent.createChild("text/plain", null);
                n.text_encoding = _.mail.textEncoding;
                try n.setContent(t);
            }
            if (w := _.mail.watchHtml) {
                const n = try alt_parent.createChild("text/watch-html", null);
                n.text_encoding = _.mail.textEncoding;
                try n.setContent(w);
            }
            if (a := _.mail.amp) {
                const n = try alt_parent.createChild("text/x-amp-html", null);
                n.text_encoding = _.mail.textEncoding;
                try n.setContent(a);
            }
            if (h := _.mail.html) {
                const n = try alt_parent.createChild("text/html", null);
                n.text_encoding = _.mail.textEncoding;
                try n.setContent(h);
            }
            if (ic := _.mail.icalEvent) {
                let ct_buf: std.ArrayList(u8) = .empty;
                defer ct_buf.deinit(_.alloc);
                try ct_buf.appendSlice(_.alloc, "text/calendar; charset=utf-8; method=");
                try ct_buf.appendSlice(_.alloc, ic.method);
                const n = try alt_parent.createChild(ct_buf.items, ic.filename);
                try n.setContent(ic.content);
            }

            // Add inline CID attachments under content_parent
            for (att of _.mail.attachments) {
                if (cid := att.cid) {
                    const ct = att.contentType orelse (if (f := att.filename) detectMimeType(f) else "application/octet-stream");
                    const child = try content_parent.createChild(ct, att.filename);
                    try child.setContent(att.content);
                    let cid_hdr: std.ArrayList(u8) = .empty;
                    defer cid_hdr.deinit(_.alloc);
                    try cid_hdr.append(_.alloc, '<');
                    try cid_hdr.appendSlice(_.alloc, cid);
                    try cid_hdr.append(_.alloc, '>');
                    try child.setHeader("Content-ID", cid_hdr.items);
                    try child.setHeader("Content-Disposition", att.contentDisposition orelse "inline");
                }
            }
        }

        // Add regular attachments under root
        for (att of _.mail.attachments) {
            if (att.cid == null) {
                const ct = att.contentType orelse (if (f := att.filename) detectMimeType(f) else "application/octet-stream");
                const child = try root.createChild(ct, att.filename);
                try child.setContent(att.content);
                if (disp := att.contentDisposition) {
                    try child.setHeader("Content-Disposition", disp);
                }
            }
        }

        return root;
    }

    fn applyRootHeaders(root: *MimeNode): !void {
        if (s := _.mail.sender) try root.setHeader("From", s);
        if (t := _.mail.to) try root.setHeader("To", t);
        if (c := _.mail.cc) try root.setHeader("Cc", c);
        if (b := _.mail.bcc) try root.setHeader("Bcc", b);
        if (rt := _.mail.replyTo) try root.setHeader("Reply-To", rt);
        if (irt := _.mail.inReplyTo) try root.setHeader("In-Reply-To", irt);
        if (refs := _.mail.references) try root.setHeader("References", refs);
        if (sub := _.mail.subject) try root.setHeader("Subject", sub);
        if (mid := _.mail.messageId) try root.setHeader("Message-ID", mid);
        if (d := _.mail.date) try root.setHeader("Date", d);

        switch (_.mail.priority) {
            .high => {
                try root.setHeader("X-Priority", "1 (Highest)");
                try root.setHeader("X-MSMail-Priority", "High");
                try root.setHeader("Importance", "High");
            },
            .low => {
                try root.setHeader("X-Priority", "5 (Lowest)");
                try root.setHeader("X-MSMail-Priority", "Low");
                try root.setHeader("Importance", "Low");
            },
            .normal => {},
        }

        if (lh := _.mail.list) {
            if (v := lh.help) try root.setHeader("List-Help", v);
            if (v := lh.unsubscribe) try root.setHeader("List-Unsubscribe", v);
            if (v := lh.subscribe) try root.setHeader("List-Subscribe", v);
            if (v := lh.post) try root.setHeader("List-Post", v);
            if (v := lh.owner) try root.setHeader("List-Owner", v);
            if (v := lh.archive) try root.setHeader("List-Archive", v);
        }

        for (ch of _.mail.headers) {
            try root.addHeader(ch.key, ch.value);
        }
    }

    pub fn buildMessage(alloc: std.mem.Allocator): ![]u8 {
        let tree = try _.compile();
        defer tree.deinit();
        return try tree.build(alloc);
    }
}
