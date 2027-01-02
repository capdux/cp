// Dynamic runtime diagnostics, diagnostic cause chains, and related iterators.
// Ported from crates.io/miette@7.6.0 (src/miette_diagnostic.rs, src/chain.rs,
// src/diagnostic_chain.rs, src/diagnostic_impls.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Severity,
    SourceSpan,
    LabeledSpan,
    MietteError,
    MietteErrorKind,
} from "./protocol.cp";
import { SourceCode, NamedSource } from "./source.cp";

const EMPTY_MSG_ARRAY: [0][]const u8 = [];

/// Dynamic diagnostic that can be constructed and composed at runtime.
/// Supports code, severity, help, url, labels, source code, cause chains,
/// and related diagnostics.
pub struct MietteDiagnostic {
    /// Displayed diagnostic message.
    pub msg_text: []const u8,
    /// Unique diagnostic code (e.g. `"foo::bar::baz"` or `"E0123"`).
    pub code_text: ([]const u8)?,
    /// Diagnostic severity (defaults to `Severity.Error` when null).
    pub severity_level: Severity?,
    /// Additional help text advising how to resolve the issue.
    pub help_text: ([]const u8)?,
    /// URL for more detailed documentation.
    pub url_text: ([]const u8)?,
    /// Source code associated with this diagnostic.
    pub src_code: SourceCode?,
    /// Labels highlighting spans in `src_code`.
    pub label_list: ManagedVec<LabeledSpan>,
    /// Whether labels were explicitly attached (distinguishes `None` vs `Some([])`).
    pub has_labels: bool,
    /// Optional structured diagnostic cause (owned pointer if allocated).
    pub cause_diag: (*MietteDiagnostic)?,
    /// Optional plain-text cause message chain (for non-diagnostic std errors).
    pub cause_messages: ManagedVec<[]const u8>,
    /// Additional related diagnostics.
    pub related_diags: ManagedVec<MietteDiagnostic>,

    /// Create a new dynamic diagnostic with the given message.
    pub static fn new(message_str: []const u8): MietteDiagnostic {
        return MietteDiagnostic {
            msg_text: message_str,
            code_text: null,
            severity_level: null,
            help_text: null,
            url_text: null,
            src_code: null,
            label_list: ManagedVec<LabeledSpan>.init(std.heap.page_allocator),
            has_labels: false,
            cause_diag: null,
            cause_messages: ManagedVec<[]const u8>.init(std.heap.page_allocator),
            related_diags: ManagedVec<MietteDiagnostic>.init(std.heap.page_allocator),
        };
    }

    /// Create a new diagnostic from a `MietteError`.
    pub static fn fromMietteError(err_val: MietteError): MietteDiagnostic {
        let diag = MietteDiagnostic.new(err_val.message())
            .withCode(err_val.code())
            .withSeverity(err_val.severity())
            .withUrl(err_val.url());
        if (h := err_val.help()) {
            diag = diag.withHelp(h);
        }
        return diag;
    }

    /// Release all heap memory owned by this diagnostic (including nested causes and related).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.label_list.deinit();
        _.cause_messages.deinit();
        if (c := _.cause_diag) {
            c.deinit(alloc);
            unsafe { alloc.destroy(c); }
            _.cause_diag = null;
        }
        for (i of 0.._.related_diags.items.len) {
            _.related_diags.items[i].deinit(alloc);
        }
        _.related_diags.deinit();
    }

    /// Deep clone this diagnostic using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): MietteDiagnostic! {
        let out = MietteDiagnostic.new(_.msg_text);
        out.label_list.alloc = alloc;
        out.cause_messages.alloc = alloc;
        out.related_diags.alloc = alloc;
        out.code_text = _.code_text;
        out.severity_level = _.severity_level;
        out.help_text = _.help_text;
        out.url_text = _.url_text;
        out.src_code = _.src_code;
        out.has_labels = _.has_labels;
        for (i of 0.._.label_list.items.len) {
            try out.label_list.push(_.label_list.items[i]);
        }
        for (i of 0.._.cause_messages.items.len) {
            try out.cause_messages.push(_.cause_messages.items[i]);
        }
        if (c := _.cause_diag) {
            let cloned_ptr = try unsafe { alloc.create(MietteDiagnostic) };
            cloned_ptr.* = try c.clone(alloc);
            out.cause_diag = cloned_ptr;
        }
        for (i of 0.._.related_diags.items.len) {
            const cloned_rel = try _.related_diags.items[i].clone(alloc);
            try out.related_diags.push(cloned_rel);
        }
        return out;
    }

    // -------------------------------------------------------------------------
    // Fluent builder methods
    // -------------------------------------------------------------------------

    /// Return diagnostic with the given error code.
    pub fn withCode(code_str: []const u8): MietteDiagnostic {
        let res = _.*;
        res.code_text = code_str;
        return res;
    }

    /// Return diagnostic with the given severity.
    pub fn withSeverity(sev: Severity): MietteDiagnostic {
        let res = _.*;
        res.severity_level = sev;
        return res;
    }

    /// Return diagnostic with the given help text.
    pub fn withHelp(help_str: []const u8): MietteDiagnostic {
        let res = _.*;
        res.help_text = help_str;
        return res;
    }

    /// Return diagnostic with the given documentation URL.
    pub fn withUrl(url_str: []const u8): MietteDiagnostic {
        let res = _.*;
        res.url_text = url_str;
        return res;
    }

    /// Return diagnostic with the given `SourceCode`.
    pub fn withSourceCode(source: SourceCode): MietteDiagnostic {
        let res = _.*;
        res.src_code = source;
        return res;
    }

    /// Return diagnostic with a `NamedSource`.
    pub fn withNamedSource(named_src: NamedSource): MietteDiagnostic {
        let res = _.*;
        res.src_code = SourceCode.fromNamed(named_src);
        return res;
    }

    /// Return diagnostic with a plain UTF-8 source string.
    pub fn withSourceStr(source_text: []const u8): MietteDiagnostic {
        let res = _.*;
        res.src_code = SourceCode.fromStr(source_text);
        return res;
    }

    /// Replace any previous labels with a single label.
    pub fn setLabel(*_, alloc: std.mem.Allocator, lbl: LabeledSpan): !void {
        if (_.label_list.capacity() == 0) { _.label_list.alloc = alloc; }
        _.label_list.clearRetainingCapacity();
        try _.label_list.push(lbl);
        _.has_labels = true;
    }

    /// Replace any previous labels with the provided slice of labels.
    pub fn setLabels(*_, alloc: std.mem.Allocator, lbls: []const LabeledSpan): !void {
        if (_.label_list.capacity() == 0) { _.label_list.alloc = alloc; }
        _.label_list.clearRetainingCapacity();
        for (i of 0..lbls.len) {
            try _.label_list.push(lbls[i]);
        }
        _.has_labels = true;
    }

    /// Append a single `LabeledSpan` to existing labels.
    pub fn addLabel(*_, alloc: std.mem.Allocator, lbl: LabeledSpan): !void {
        if (_.label_list.capacity() == 0) { _.label_list.alloc = alloc; }
        try _.label_list.push(lbl);
        _.has_labels = true;
    }

    /// Append a slice of `LabeledSpan` values to existing labels.
    pub fn addLabels(*_, alloc: std.mem.Allocator, lbls: []const LabeledSpan): !void {
        if (_.label_list.capacity() == 0) { _.label_list.alloc = alloc; }
        for (i of 0..lbls.len) {
            try _.label_list.push(lbls[i]);
        }
        _.has_labels = true;
    }

    /// Functional builder: discard previous labels and set a single label.
    pub fn withLabel(alloc: std.mem.Allocator, lbl: LabeledSpan): MietteDiagnostic! {
        let res = _.*;
        if (res.label_list.capacity() == 0) { res.label_list.alloc = alloc; }
        res.label_list.clearRetainingCapacity();
        try res.label_list.push(lbl);
        res.has_labels = true;
        return res;
    }

    /// Functional builder: discard previous labels and set a slice of labels.
    pub fn withLabels(alloc: std.mem.Allocator, lbls: []const LabeledSpan): MietteDiagnostic! {
        let res = _.*;
        if (res.label_list.capacity() == 0) { res.label_list.alloc = alloc; }
        res.label_list.clearRetainingCapacity();
        for (i of 0..lbls.len) {
            try res.label_list.push(lbls[i]);
        }
        res.has_labels = true;
        return res;
    }

    /// Functional builder: append a label to existing labels.
    pub fn andLabel(alloc: std.mem.Allocator, lbl: LabeledSpan): MietteDiagnostic! {
        let res = _.*;
        if (res.label_list.capacity() == 0) { res.label_list.alloc = alloc; }
        try res.label_list.push(lbl);
        res.has_labels = true;
        return res;
    }

    /// Functional builder: append multiple labels to existing labels.
    pub fn andLabels(alloc: std.mem.Allocator, lbls: []const LabeledSpan): MietteDiagnostic! {
        let res = _.*;
        if (res.label_list.capacity() == 0) { res.label_list.alloc = alloc; }
        for (i of 0..lbls.len) {
            try res.label_list.push(lbls[i]);
        }
        res.has_labels = true;
        return res;
    }

    /// Attach a structured diagnostic as the immediate cause (`diagnostic_source`).
    pub fn setCause(*_, alloc: std.mem.Allocator, cause_val: MietteDiagnostic): !void {
        if (old := _.cause_diag) {
            old.deinit(alloc);
            unsafe { alloc.destroy(old); }
        }
        let ptr = try unsafe { alloc.create(MietteDiagnostic) };
        ptr.* = cause_val;
        _.cause_diag = ptr;
    }

    /// Functional builder: attach a structured diagnostic cause.
    pub fn withCause(alloc: std.mem.Allocator, cause_val: MietteDiagnostic): MietteDiagnostic! {
        let res = _.*;
        try res.setCause(alloc, cause_val);
        return res;
    }

    /// Append a plain-text error cause message (for standard non-diagnostic errors).
    pub fn addCauseMessage(*_, alloc: std.mem.Allocator, cause_msg: []const u8): !void {
        if (_.cause_messages.capacity() == 0) { _.cause_messages.alloc = alloc; }
        try _.cause_messages.push(cause_msg);
    }

    /// Functional builder: append a plain-text error cause message.
    pub fn withCauseMessage(alloc: std.mem.Allocator, cause_msg: []const u8): MietteDiagnostic! {
        let res = _.*;
        if (res.cause_messages.capacity() == 0) { res.cause_messages.alloc = alloc; }
        try res.cause_messages.push(cause_msg);
        return res;
    }

    /// Append a related diagnostic.
    pub fn addRelated(*_, alloc: std.mem.Allocator, rel: MietteDiagnostic): !void {
        if (_.related_diags.capacity() == 0) { _.related_diags.alloc = alloc; }
        try _.related_diags.push(rel);
    }

    /// Functional builder: append a related diagnostic.
    pub fn withRelated(alloc: std.mem.Allocator, rel: MietteDiagnostic): MietteDiagnostic! {
        let res = _.*;
        if (res.related_diags.capacity() == 0) { res.related_diags.alloc = alloc; }
        try res.related_diags.push(rel);
        return res;
    }

    /// Functional builder: append multiple related diagnostics.
    pub fn andRelated(alloc: std.mem.Allocator, rels: []const MietteDiagnostic): MietteDiagnostic! {
        let res = _.*;
        if (res.related_diags.capacity() == 0) { res.related_diags.alloc = alloc; }
        for (i of 0..rels.len) {
            const cloned = try rels[i].clone(alloc);
            try res.related_diags.push(cloned);
        }
        return res;
    }

    // -------------------------------------------------------------------------
    // Protocol accessors
    // -------------------------------------------------------------------------

    /// Diagnostic message text.
    pub fn message(): []const u8 {
        return _.msg_text;
    }

    /// Optional diagnostic code.
    pub fn code(): ([]const u8)? {
        return _.code_text;
    }

    /// Optional severity (`null` means default `Severity.Error`).
    pub fn severity(): Severity? {
        return _.severity_level;
    }

    /// Effective severity (resolves `null` to `Severity.Error`).
    pub fn effectiveSeverity(): Severity {
        return _.severity_level orelse Severity.Error;
    }

    /// Optional help text.
    pub fn help(): ([]const u8)? {
        return _.help_text;
    }

    /// Optional documentation URL.
    pub fn url(): ([]const u8)? {
        return _.url_text;
    }

    /// Optional associated `SourceCode`.
    pub fn sourceCode(): SourceCode? {
        return _.src_code;
    }

    /// Slice of attached `LabeledSpan`s (empty slice if none).
    pub fn labels(): []const LabeledSpan {
        return _.label_list.items;
    }

    /// Returns true if any labels are attached.
    pub fn hasLabels(): bool {
        return _.has_labels && _.label_list.items.len > 0;
    }

    /// Optional structured diagnostic cause.
    pub fn diagnosticSource(): (*const MietteDiagnostic)? {
        if (c := _.cause_diag) {
            return c;
        }
        return null;
    }

    /// Plain-text cause messages attached to this diagnostic.
    pub fn causeMessages(): []const []const u8 {
        return _.cause_messages.items;
    }

    /// Slice of related diagnostics.
    pub fn related(): []const MietteDiagnostic {
        return _.related_diags.items;
    }

    /// Returns true if this diagnostic has either a diagnostic cause or cause messages.
    pub fn hasCauses(): bool {
        return _.cause_diag != null || _.cause_messages.items.len > 0;
    }

    /// Returns true if this diagnostic has related diagnostics.
    pub fn hasRelated(): bool {
        return _.related_diags.items.len > 0;
    }

    /// Create a `DiagnosticChain` starting from this diagnostic's immediate cause.
    pub fn causes(): DiagnosticChain {
        if (c := _.cause_diag) {
            return DiagnosticChain.fromDiagnostic(c);
        }
        if (_.cause_messages.items.len > 0) {
            return DiagnosticChain.fromMessages(_.cause_messages.items);
        }
        return DiagnosticChain.empty();
    }

    /// Create a `Chain` starting at this diagnostic itself (including itself as first item).
    pub fn chain(*_): Chain {
        return Chain.new(_);
    }

    /// Create a `RelatedIter` over this diagnostic's related diagnostics.
    pub fn relatedIter(): RelatedIter {
        return RelatedIter.new(_.related_diags.items);
    }

    /// Structural equality comparison for message, code, severity, help, url, and labels.
    pub fn equals(other: *const MietteDiagnostic): bool {
        if (!std.mem.eql(u8, _.msg_text, other.msg_text)) return false;
        if (!optStrEql(_.code_text, other.code_text)) return false;
        if (!optStrEql(_.help_text, other.help_text)) return false;
        if (!optStrEql(_.url_text, other.url_text)) return false;
        if (a_sev := _.severity_level) {
            if (b_sev := other.severity_level) {
                if (!a_sev.equals(b_sev)) return false;
            } else {
                return false;
            }
        } else if (other.severity_level != null) {
            return false;
        }
        if (_.label_list.items.len != other.label_list.items.len) return false;
        for (i of 0.._.label_list.items.len) {
            if (!_.label_list.items[i].equals(other.label_list.items[i])) return false;
        }
        return true;
    }
}

/// Discriminant for entries yielded by `DiagnosticChain`.
pub enum CauseEntryKind {
    /// A full nested `MietteDiagnostic`.
    Diagnostic,
    /// A plain-text standard error message.
    StdError,
}

/// Single entry in a diagnostic cause chain.
pub struct CauseEntry {
    pub kind: CauseEntryKind,
    pub diag: (*const MietteDiagnostic)?,
    pub text: []const u8,

    pub static fn fromDiagnostic(d: *const MietteDiagnostic): CauseEntry {
        return CauseEntry {
            kind: CauseEntryKind.Diagnostic,
            diag: d,
            text: d.message(),
        };
    }

    pub static fn fromStdError(msg_str: []const u8): CauseEntry {
        return CauseEntry {
            kind: CauseEntryKind.StdError,
            diag: null,
            text: msg_str,
        };
    }

    pub fn message(): []const u8 {
        return _.text;
    }

    pub fn isDiagnostic(): bool {
        return _.kind == CauseEntryKind.Diagnostic;
    }

    pub fn asDiagnostic(): (*const MietteDiagnostic)? {
        return _.diag;
    }
}

/// Iterator over `.diagnostic_source()` and plain-text `.source()` cause chains.
/// Ported from `miette/src/diagnostic_chain.rs`.
pub struct DiagnosticChain {
    pub current_diag: (*const MietteDiagnostic)?,
    pub pending_messages: []const []const u8,
    pub msg_index: usize,

    /// Create an empty `DiagnosticChain`.
    pub static fn empty(): DiagnosticChain {
        return DiagnosticChain {
            current_diag: null,
            pending_messages: &EMPTY_MSG_ARRAY,
            msg_index: 0,
        };
    }

    /// Create a `DiagnosticChain` starting at `head`.
    pub static fn fromDiagnostic(head: *const MietteDiagnostic): DiagnosticChain {
        return DiagnosticChain {
            current_diag: head,
            pending_messages: &EMPTY_MSG_ARRAY,
            msg_index: 0,
        };
    }

    /// Create a `DiagnosticChain` over a slice of plain-text error messages.
    pub static fn fromMessages(msgs: []const []const u8): DiagnosticChain {
        return DiagnosticChain {
            current_diag: null,
            pending_messages: msgs,
            msg_index: 0,
        };
    }

    /// Peek at the next `CauseEntry` without advancing the iterator.
    pub fn peek(): CauseEntry? {
        if (d := _.current_diag) {
            return CauseEntry.fromDiagnostic(d);
        }
        if (_.msg_index < _.pending_messages.len) {
            return CauseEntry.fromStdError(_.pending_messages[_.msg_index]);
        }
        return null;
    }

    /// Advance the iterator and return the next `CauseEntry`, or `null` if exhausted.
    pub fn next(*_): CauseEntry? {
        if (d := _.current_diag) {
            if (nested := d.cause_diag) {
                _.current_diag = nested;
            } else {
                _.current_diag = null;
                if (d.cause_messages.items.len > 0) {
                    _.pending_messages = d.cause_messages.items;
                    _.msg_index = 0;
                }
            }
            return CauseEntry.fromDiagnostic(d);
        }
        if (_.msg_index < _.pending_messages.len) {
            const msg_str = _.pending_messages[_.msg_index];
            _.msg_index += 1;
            return CauseEntry.fromStdError(msg_str);
        }
        return null;
    }

    /// Returns true if there are no more entries in this chain.
    pub fn isEmpty(): bool {
        return _.peek() == null;
    }

    /// Count remaining entries in this chain without mutating state.
    pub fn len(): usize {
        let clone_it = DiagnosticChain {
            current_diag: _.current_diag,
            pending_messages: _.pending_messages,
            msg_index: _.msg_index,
        };
        let count: usize = 0;
        while (clone_it.next() != null) {
            count += 1;
        }
        return count;
    }

    /// Collect all remaining entries into a caller-allocated `ManagedVec`.
    pub fn collectAll(*_, alloc: std.mem.Allocator): ManagedVec<CauseEntry>! {
        let out = ManagedVec<CauseEntry>.init(alloc);
        while (entry := _.next()) {
            try out.push(entry);
        }
        return out;
    }
}

/// Alias for `DiagnosticChain` when used as a cause iterator.
pub type CauseIter = DiagnosticChain;

/// Double-ended iterator over a chain of source errors starting from a root diagnostic.
/// Ported from `miette/src/chain.rs` (`eyre::Chain`).
pub struct Chain {
    pub inner: DiagnosticChain,
    pub buffered: ManagedVec<CauseEntry>,
    pub buf_front: usize,
    pub buf_back: usize,
    pub is_buffered: bool,

    /// Create a new `Chain` starting at `head`.
    pub static fn new(head: *const MietteDiagnostic): Chain {
        return Chain {
            inner: DiagnosticChain.fromDiagnostic(head),
            buffered: ManagedVec<CauseEntry>.init(std.heap.page_allocator),
            buf_front: 0,
            buf_back: 0,
            is_buffered: false,
        };
    }

    /// Create an empty `Chain`.
    pub static fn empty(): Chain {
        return Chain {
            inner: DiagnosticChain.empty(),
            buffered: ManagedVec<CauseEntry>.init(std.heap.page_allocator),
            buf_front: 0,
            buf_back: 0,
            is_buffered: false,
        };
    }

    /// Release buffer memory if `nextBack` materialized the chain.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buffered.deinit();
    }

    /// Yield the next entry from the front of the chain.
    pub fn next(*_): CauseEntry? {
        if (_.is_buffered) {
            if (_.buf_front < _.buf_back) {
                const entry = _.buffered.items[_.buf_front];
                _.buf_front += 1;
                return entry;
            }
            return null;
        }
        return _.inner.next();
    }

    /// Yield the next entry from the back of the chain (materializes the chain on first call).
    pub fn nextBack(*_, alloc: std.mem.Allocator): CauseEntry?! {
        if (!_.is_buffered) {
            if (_.buffered.capacity() == 0) { _.buffered.alloc = alloc; }
            while (entry := _.inner.next()) {
                try _.buffered.push(entry);
            }
            _.buf_front = 0;
            _.buf_back = _.buffered.items.len;
            _.is_buffered = true;
        }
        if (_.buf_front < _.buf_back) {
            _.buf_back -= 1;
            return _.buffered.items[_.buf_back];
        }
        return null;
    }

    /// Number of remaining entries in the chain.
    pub fn len(): usize {
        if (_.is_buffered) {
            return if (_.buf_back >= _.buf_front) _.buf_back - _.buf_front else 0;
        }
        return _.inner.len();
    }

    /// Returns true if no entries remain.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Iterator over related diagnostics on a `MietteDiagnostic`.
pub struct RelatedIter {
    pub items: []const MietteDiagnostic,
    pub index: usize,

    pub static fn new(items: []const MietteDiagnostic): RelatedIter {
        return RelatedIter {
            items: items,
            index: 0,
        };
    }

    pub fn peek(*_): (*const MietteDiagnostic)? {
        if (_.index < _.items.len) {
            return &_.items[_.index];
        }
        return null;
    }

    pub fn next(*_): (*const MietteDiagnostic)? {
        if (_.index < _.items.len) {
            const ptr = &_.items[_.index];
            _.index += 1;
            return ptr;
        }
        return null;
    }

    pub fn len(): usize {
        return if (_.items.len >= _.index) _.items.len - _.index else 0;
    }

    pub fn isEmpty(): bool {
        return _.index >= _.items.len;
    }
}

/// Helper: compare two optional byte slices for equality.
fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (sa := a) {
        if (sb := b) {
            return std.mem.eql(u8, sa, sb);
        }
        return false;
    }
    return b == null;
}

/// Convenience constructor matching `miette::diagnostic!("...")`.
pub fn diagnostic(message_str: []const u8): MietteDiagnostic {
    return MietteDiagnostic.new(message_str);
}

/// Convenience constructor for an error-severity diagnostic.
pub fn errorDiagnostic(message_str: []const u8): MietteDiagnostic {
    return MietteDiagnostic.new(message_str).withSeverity(Severity.Error);
}

/// Convenience constructor for a warning-severity diagnostic.
pub fn warningDiagnostic(message_str: []const u8): MietteDiagnostic {
    return MietteDiagnostic.new(message_str).withSeverity(Severity.Warning);
}

/// Convenience constructor for an advice-severity diagnostic.
pub fn adviceDiagnostic(message_str: []const u8): MietteDiagnostic {
    return MietteDiagnostic.new(message_str).withSeverity(Severity.Advice);
}
