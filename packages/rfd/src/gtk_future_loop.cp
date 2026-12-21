// GTK3/GTK4 GMainContext, GCancellable, GtkFuture, GFile, and GListStore filter model
// Ported from crates.io/rfd@0.18.0/src/backend/{gtk3/gtk_future.rs,gtk3/utils.rs,gtk4.rs}
const std = @import("std");
import { ManagedVec } from "cap:col";

import { RfdError, FileFilter, MessageLevel } from "./common.cp";
import { MessageDialogConfig } from "./message_dialog.cp";

pub struct GCancellable {
    pub cancelled: bool,
    pub cancel_count: usize,

    pub static fn init(): GCancellable {
        return GCancellable { cancelled: false, cancel_count: 0 };
    }

    pub fn cancel(*_) {
        if (!_.cancelled) {
            _.cancelled = true;
            _.cancel_count += 1;
        }
    }

    pub fn isCancelled(): bool {
        return _.cancelled;
    }

    pub fn reset(*_) {
        _.cancelled = false;
    }
}

pub enum GtkFutureState: u8 {
    Pending,
    ScheduledOnMain,
    RunningDialog,
    Completed,
    Cancelled,
}

/// Models `rfd::backend::gtk3::gtk_future::GtkFuture` dispatching dialog execution onto GLib MainContext.
pub struct GtkFuture {
    pub state: GtkFutureState,
    pub cancellable: GCancellable,
    pub main_context_dispatches: usize,
    pub selected_paths: std.ArrayList([]u8),
    pub response_code: i32,

    pub static fn init(): GtkFuture {
        return GtkFuture {
            state: GtkFutureState.Pending,
            cancellable: GCancellable.init(),
            main_context_dispatches: 0,
            selected_paths: .empty,
            response_code: -1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.selected_paths.items) unsafe { allocator.free(p); }
        _.selected_paths.deinit(allocator);
    }

    pub fn scheduleOnMainContext(*_) {
        if (_.state == GtkFutureState.Pending) {
            _.state = GtkFutureState.ScheduledOnMain;
            _.main_context_dispatches += 1;
        }
    }

    pub fn beginDialog(*_): !void {
        if (_.cancellable.isCancelled()) {
            _.state = GtkFutureState.Cancelled;
            return RfdError.Cancelled;
        }
        _.state = GtkFutureState.RunningDialog;
    }

    pub fn finishWithPaths(*_, allocator: std.mem.Allocator, paths: []const []const u8, response: i32): !void {
        for (p of paths) {
            try _.selected_paths.append(allocator, try unsafe { allocator.dupe(u8, p) });
        }
        _.response_code = response;
        _.state = GtkFutureState.Completed;
    }

    pub fn cancel(*_) {
        _.cancellable.cancel();
        _.state = GtkFutureState.Cancelled;
    }

    pub fn isDone(): bool {
        return _.state == GtkFutureState.Completed or _.state == GtkFutureState.Cancelled;
    }
}

/// GLib `GFile` abstraction for GTK4 `GtkFileDialog` initial folder and result handling.
pub struct GFileHandle {
    pub path: []u8,
    pub uri: []u8,

    pub static fn fromPath(allocator: std.mem.Allocator, path: []const u8): !GFileHandle {
        if (path.len == 0) return RfdError.InvalidPath;
        const p = try unsafe { allocator.dupe(u8, path) };
        errdefer { unsafe { allocator.free(p); } }
        const u = try std.fmt.allocPrint(allocator, "file://{s}", .{path});
        return GFileHandle { path: p, uri: u };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.uri); }
    }

    pub fn basename(): []const u8 {
        let end = _.path.len;
        while (end > 1 and _.path[end - 1] == '/') end -= 1;
        let i = end;
        while (i > 0) {
            i -= 1;
            if (_.path[i] == '/') return _.path[i + 1 .. end];
        }
        return _.path[0..end];
    }

    pub fn parentPath(): ([]const u8)? {
        let end = _.path.len;
        while (end > 1 and _.path[end - 1] == '/') end -= 1;
        let i = end;
        while (i > 0) {
            i -= 1;
            if (_.path[i] == '/') {
                if (i == 0) return "/";
                return _.path[0..i];
            }
        }
        return null;
    }
}

/// GTK4 `GtkAlertDialog` specification (replaces deprecated GtkMessageDialog in GTK 4.10+).
pub struct Gtk4AlertDialogSpec {
    pub message: []u8,
    pub detail: []u8,
    pub modal: bool,
    pub buttons: std.ArrayList([]u8),
    pub default_button: i32,
    pub cancel_button: i32,

    pub static fn fromMessageConfig(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !Gtk4AlertDialogSpec {
        const msg = try unsafe { allocator.dupe(u8, cfg.title) };
        errdefer { unsafe { allocator.free(msg); } }
        const det = try unsafe { allocator.dupe(u8, cfg.description) };
        errdefer { unsafe { allocator.free(det); } }
        let btns = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (b of btns.items) unsafe { allocator.free(b); }
            btns.deinit();
        }
        try btns.push(try unsafe { allocator.dupe(u8, cfg.buttons.primaryLabel()) });
        if (sec := cfg.buttons.secondaryLabel()) {
            try btns.push(try unsafe { allocator.dupe(u8, sec) });
        }
        let cancel_idx: i32 = -1;
        if (can := cfg.buttons.cancelLabel()) {
            cancel_idx = @intCast(btns.items.len);
            try btns.push(try unsafe { allocator.dupe(u8, can) });
        }
        return Gtk4AlertDialogSpec {
            message: msg,
            detail: det,
            modal: true,
            buttons: btns,
            default_button: 0,
            cancel_button: cancel_idx,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
        unsafe { allocator.free(_.detail); }
        for (b of _.buttons.items) unsafe { allocator.free(b); }
        _.buttons.deinit(allocator);
    }

    pub fn buttonCount(): usize {
        return _.buttons.items.len;
    }
}
