// Source: crates.io/url (https://github.com/servo/rust-url)
// Mutable path segment manipulation (`PathSegmentsMut`) and read-only segment iterator (`PathSegmentsIter`).
// 1:1 parity with `url-2.5.8/src/path_segments.rs`.

import { bytesEq } from "cap:bin";
import { Context, Input, schemeTypeFrom, to_u32 } from "./parser_types.cp";
import { Url, UrlBuf, Parser } from "./parser.cp";

/// Read-only iterator over the `/`-separated segments of a hierarchical URL path.
///
/// Mirrors `Url::path_segments` (`core::str::Split<'_, char>`).
@[Copy, Clone, Debug]
pub struct PathSegmentsIter {
    pub path: []const u8,
    pub pos: usize,
    pub done: bool,

    /// Creates a `PathSegmentsIter` from a hierarchical path slice (stripping leading `/`).
    pub static fn new(path: []const u8): PathSegmentsIter {
        const start: usize = if (path.len > 0 && path[0] == 0x2F) { 1 } else { 0 };
        return PathSegmentsIter {
            path: path[start..path.len],
            pos: 0,
            done: false,
        };
    }

    /// Returns the next path segment, or `null` when exhausted.
    pub fn next(*_): ([]const u8)? {
        if (_.done) {
            return null;
        }
        const start = _.pos;
        let i = start;
        while (i < _.path.len && _.path[i] != 0x2F) {
            i = i + 1;
        }
        const seg = _.path[start..i];
        if (i < _.path.len) {
            _.pos = i + 1;
        } else {
            _.pos = _.path.len;
            _.done = true;
        }
        return seg;
    }
}

/// Exposes methods to manipulate the path of a URL that is not cannot-be-a-base.
///
/// The path always starts with a `/` slash, and is made of slash-separated segments.
/// There is always at least one segment (which may be the empty string).
///
/// Call `finish()` when done to restore any saved query/fragment tail
/// (mirrors Rust `Drop for PathSegmentsMut`).
///
/// Mirrors `url::PathSegmentsMut` (`url-2.5.8/src/path_segments.rs:41-267`).
@[Copy, Clone, Debug]
pub struct PathSegmentsMut {
    pub url: *Url,
    pub after_first_slash: usize,
    pub after_path: UrlBuf,
    pub old_after_path_position: u32,
    pub finished: bool,

    /// Creates a new `PathSegmentsMut` for a hierarchical `url` (`path_segments::new` parity).
    pub static fn new(url: *Url): PathSegmentsMut {
        let after_path = UrlBuf.new();
        const after_pos = if (q := url.*.query_start) {
            q as usize
        } else if (f := url.*.fragment_start) {
            f as usize
        } else {
            url.*.serialization.len
        };
        if (after_pos < url.*.serialization.len) {
            * = after_path.pushStr(url.*.serialization.sliceRange(after_pos, url.*.serialization.len));
            url.*.serialization.truncate(after_pos);
        }
        const old_pos = to_u32(url.*.serialization.len) ?? 0;
        return PathSegmentsMut {
            url: url,
            after_first_slash: (url.*.path_start as usize) + 1,
            after_path: after_path,
            old_after_path_position: old_pos,
            finished: false,
        };
    }

    /// Restores the saved query/fragment suffix and adjusts `query_start` / `fragment_start`.
    ///
    /// Mirrors `impl Drop for PathSegmentsMut<'_>` (`url-2.5.8/src/path_segments.rs:70-75`).
    pub fn finish(*_) {
        if (_.finished) {
            return;
        }
        _.finished = true;
        const new_after_path_pos = _.url.*.serialization.len as i64;
        const old_pos = _.old_after_path_position as i64;
        const delta = new_after_path_pos - old_pos;

        if (_.after_path.len > 0) {
            * = _.url.*.serialization.pushStr(_.after_path.asStr());
        }
        if (q := _.url.*.query_start) {
            _.url.*.query_start = ((q as i64) + delta) as u32;
        }
        if (f := _.url.*.fragment_start) {
            _.url.*.fragment_start = ((f as i64) + delta) as u32;
        }
    }

    /// Remove all segments in the path, leaving the minimal `url.path() == "/"`.
    ///
    /// Mirrors `PathSegmentsMut::clear` (`url-2.5.8/src/path_segments.rs:101-104`).
    pub fn clear(*_) {
        _.url.*.serialization.truncate(_.after_first_slash);
    }

    /// Remove the last segment of this URL's path if it is empty,
    /// except if there was only one segment to begin with.
    ///
    /// In other words, remove one trailing slash if any, unless it is also
    /// the initial slash (does nothing if `url.path() == "/"`).
    ///
    /// Mirrors `PathSegmentsMut::pop_if_empty` (`url-2.5.8/src/path_segments.rs:138-146`).
    pub fn pop_if_empty(*_) {
        if (_.after_first_slash >= _.url.*.serialization.len) {
            return;
        }
        if (_.url.*.serialization.endsWithByte(0x2F)) {
            * = _.url.*.serialization.pop();
        }
    }

    /// Remove the last segment of this URL's path.
    ///
    /// If the path only has one segment, make it empty such that `url.path() == "/"`.
    ///
    /// Mirrors `PathSegmentsMut::pop` (`url-2.5.8/src/path_segments.rs:153-164`).
    pub fn pop(*_) {
        if (_.after_first_slash >= _.url.*.serialization.len) {
            return;
        }
        const last_slash = _.url.*.serialization.rfindByteFrom(_.after_first_slash, 0x2F) ?? 0;
        _.url.*.serialization.truncate(_.after_first_slash + last_slash);
    }

    /// Append a single segment at the end of this URL's path, percent-encoding `%` and `/`.
    ///
    /// Segments equal to `"."` or `".."` are ignored to maintain round-trip invariants.
    ///
    /// Mirrors `PathSegmentsMut::push` (`url-2.5.8/src/path_segments.rs:171-173`).
    pub fn push(*_, segment: []const u8) {
        if (bytesEq(segment, ".") || bytesEq(segment, "..")) {
            return;
        }
        const scheme_type = schemeTypeFrom(_.url.*.schemeStr());
        const path_start = _.url.*.path_start as usize;
        let parser = Parser.for_setter(_.url.*.serialization);
        parser.context = Context.PathSegmentSetter;

        if (parser.serialization.len > path_start + 1
            || parser.serialization.len == path_start) {
            * = parser.serialization.pushByte(0x2F);
        }
        let has_host = true;
        * = parser.parse_path(
            scheme_type,
            &has_host,
            path_start,
            Input.new_no_trim(segment),
        );
        _.url.*.serialization = parser.serialization;
    }

    /// Append each segment from `segments` at the end of this URL's path.
    ///
    /// Mirrors `PathSegmentsMut::extend` (`url-2.5.8/src/path_segments.rs:236-266`).
    pub fn extend(*_, segments: []const []const u8) {
        let i: usize = 0;
        while (i < segments.len) {
            _.push(segments[i]);
            i = i + 1;
        }
    }
}
