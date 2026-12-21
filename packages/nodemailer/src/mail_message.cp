// packages/nodemailer/src/mail_message.cp
// MailMessage normalization, attachment data-URI resolution, envelope builder,
// and message size estimator migrated from nodemailer@10.6.4 (`mailer/mail-message.js`).

import { MailOptions, MailAttachment, MailComposer } from "./mail_composer.cp";
import { MimeEnvelope, generateMessageId } from "./mime_node.cp";
import { parseDataUri } from "./shared.cp";
import { sanitizeFilename } from "./mime_advanced.cp";
import { extractUniqueRecipients, normalizeEmailAddress } from "./addressparser_ext.cp";
import { parseAddresses } from "./addressparser.cp";

const std = @import("std");

pub const ResolvedAttachment = struct {
    filename: []u8,
    content_type: []u8,
    content: []u8,
    cid: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.filename); }
        unsafe { alloc.free(_.content_type); }
        unsafe { alloc.free(_.content); }
        if (c := _.cid) unsafe { alloc.free(c); }
    }
};

pub fn resolveAttachmentFromDataUri(
    alloc: std.mem.Allocator,
    filename_opt: ([]const u8)?,
    data_uri: []const u8,
    cid_opt: ([]const u8)?,
): !ResolvedAttachment {
    let parsed = try parseDataUri(alloc, data_uri);
    defer parsed.deinit(alloc);

    const fname = if (f := filename_opt) try sanitizeFilename(alloc, f) else try unsafe { alloc.dupe(u8, "attachment.bin") };
    errdefer { unsafe { alloc.free(fname); } }
    const ct = try unsafe { alloc.dupe(u8, parsed.mime_type) };
    errdefer { unsafe { alloc.free(ct); } }
    const body = try unsafe { alloc.dupe(u8, parsed.data) };
    errdefer { unsafe { alloc.free(body); } }
    const cid: ([]u8)? = if (c := cid_opt) try unsafe { alloc.dupe(u8, c) } else null;

    return .{
        filename: fname,
        content_type: ct,
        content: body,
        cid: cid,
    };
}

pub struct MailMessage {
    alloc: std.mem.Allocator,
    data: MailOptions,
    message_id: ([]u8)? = null,
    normalized_from: ([]u8)? = null,
    normalized_to: std.ArrayList([]u8),
    compiled_mime: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, data: MailOptions): MailMessage {
        return .{
            alloc: alloc,
            data: data,
            message_id: null,
            normalized_from: null,
            normalized_to: .empty,
            compiled_mime: null,
        };
    }

    pub fn deinit(*_) {
        if (m := _.message_id) unsafe { _.alloc.free(m); }
        if (f := _.normalized_from) unsafe { _.alloc.free(f); }
        for (r of _.normalized_to.items) unsafe { _.alloc.free(r); }
        _.normalized_to.deinit(_.alloc);
        if (c := _.compiled_mime) unsafe { _.alloc.free(c); }
    }

    pub fn resolveEnvelope(*_): !void {
        if (old := _.normalized_from) {
            unsafe { _.alloc.free(old); }
            _.normalized_from = null;
        }
        for (r of _.normalized_to.items) unsafe { _.alloc.free(r); }
        _.normalized_to.clearRetainingCapacity();

        if (s := _.data.sender) {
            let parsed = try parseAddresses(_.alloc, s, true);
            defer {
                for (*a of parsed.items) a.deinit(_.alloc);
                parsed.deinit(_.alloc);
            }
            if (parsed.items.len > 0 and parsed.items[0].address.len > 0) {
                _.normalized_from = try normalizeEmailAddress(_.alloc, parsed.items[0].address);
            }
        }

        let unique = try extractUniqueRecipients(_.alloc, _.data.to, _.data.cc, _.data.bcc);
        _.normalized_to = unique;
    }

    pub fn ensureMessageId(*_, domain: []const u8, seed: u64): ![]const u8 {
        if (m := _.message_id) return m;
        if (opt_mid := _.data.messageId) {
            _.message_id = try unsafe { _.alloc.dupe(u8, opt_mid) };
        } else {
            _.message_id = try generateMessageId(_.alloc, domain, seed);
        }
        return _.message_id.?;
    }

    pub fn compileMime(*_): ![]const u8 {
        if (c := _.compiled_mime) return c;
        let opts = _.data;
        if (_.message_id != null and opts.messageId == null) {
            opts.messageId = _.message_id;
        }
        let composer = MailComposer.init(_.alloc, opts);
        const built = try composer.buildMessage(_.alloc);
        _.compiled_mime = built;
        return built;
    }

    pub fn estimateRawSize(): usize {
        let total: usize = 512; // headers overhead
        if (t := _.data.text) total += t.len;
        if (h := _.data.html) total += h.len;
        if (a := _.data.amp) total += a.len;
        if (w := _.data.watchHtml) total += w.len;
        if (ic := _.data.icalEvent) total += ic.content.len + 128;
        for (att of _.data.attachments) {
            // Base64 expands attachments by ~4/3
            total += (att.content.len * 4) / 3 + 256;
        }
        return total;
    }

    pub fn recipientCount(): usize {
        return _.normalized_to.items.len;
    }
}
