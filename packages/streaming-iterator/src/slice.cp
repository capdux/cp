// Overlapping mutable and immutable slice window streaming iterators (`WindowsMut`, `Windows`).
// 1:1 port of `streaming-iterator/src/slice.rs`.

import { SizeHint } from "./core.cp";

/// Tracks the current cursor position of a `WindowsMut` / `Windows` iterator.
pub enum WindowPosition {
    Init,
    Front,
    Back,
}

/// A streaming iterator returning overlapping mutable subslices of length `size`.
///
/// Mirrors `streaming_iterator::WindowsMut<'a, T>`.
pub fn WindowsMut(comptime T: type): type {
    return struct {
        const Self = @This();

        slice: []T,
        size: usize,
        position: WindowPosition = WindowPosition.Init,

        /// Creates a `WindowsMut` over `slice` with window length `size` (must be >= 1).
        pub static fn init(slice: []T, size: usize): Self {
            return Self {
                slice: slice,
                size: if (size == 0) 1 else size,
                position: WindowPosition.Init,
            };
        }

        fn consume(*_) {
            switch (_.position) {
                WindowPosition.Init => {},
                WindowPosition.Front => {
                    if (_.slice.len > 0) {
                        _.slice = _.slice[1..];
                    }
                },
                WindowPosition.Back => {
                    if (_.slice.len > 0) {
                        _.slice = _.slice[0..(_.slice.len - 1)];
                    }
                },
            }
        }

        fn getFront(): ([]const T)? {
            if (_.slice.len < _.size) return null;
            return _.slice[0.._.size];
        }

        fn getFrontMut(*_): ([]T)? {
            if (_.slice.len < _.size) return null;
            return _.slice[0.._.size];
        }

        fn getBack(): ([]const T)? {
            if (_.slice.len < _.size) return null;
            const start = _.slice.len - _.size;
            return _.slice[start..];
        }

        fn getBackMut(*_): ([]T)? {
            if (_.slice.len < _.size) return null;
            const start = _.slice.len - _.size;
            return _.slice[start..];
        }

        /// Returns the number of remaining windows.
        pub fn len(): usize {
            const avail = switch (_.position) {
                WindowPosition.Init => _.slice.len,
                WindowPosition.Front => _.slice.len -| 1,
                WindowPosition.Back => _.slice.len -| 1,
            };
            return avail -| (_.size - 1);
        }

        /// Advances to the next window from the front.
        pub fn advance(*_) {
            _.consume();
            _.position = WindowPosition.Front;
        }

        /// Advances to the next window from the back.
        pub fn advanceBack(*_) {
            _.consume();
            _.position = WindowPosition.Back;
        }

        /// Returns an immutable view of the current window, or `null`.
        pub fn get(): ([]const T)? {
            return switch (_.position) {
                WindowPosition.Init => null,
                WindowPosition.Front => _.getFront(),
                WindowPosition.Back => _.getBack(),
            };
        }

        /// Returns a mutable view of the current window, or `null`.
        pub fn getMut(*_): ([]T)? {
            return switch (_.position) {
                WindowPosition.Init => null,
                WindowPosition.Front => _.getFrontMut(),
                WindowPosition.Back => _.getBackMut(),
            };
        }

        /// Advances from the front and returns an immutable window slice.
        pub fn next(*_): ([]const T)? {
            _.advance();
            return _.getFront();
        }

        /// Advances from the front and returns a mutable window slice.
        pub fn nextMut(*_): ([]T)? {
            _.advance();
            return _.getFrontMut();
        }

        /// Advances from the back and returns an immutable window slice.
        pub fn nextBack(*_): ([]const T)? {
            _.advanceBack();
            return _.getBack();
        }

        /// Advances from the back and returns a mutable window slice.
        pub fn nextBackMut(*_): ([]T)? {
            _.advanceBack();
            return _.getBackMut();
        }

        /// Returns the exact remaining window count as a `SizeHint`.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.len());
        }

        /// Returns `true` if no further windows can be yielded.
        pub fn isDone(): bool {
            return _.slice.len < _.size;
        }

        /// Returns the total remaining window count.
        pub fn count(): usize {
            return _.len();
        }

        /// Folds over all remaining mutable windows from front to back.
        pub fn foldMut(*_, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (win := _.nextMut()) {
                acc = func(acc, win);
            }
            return acc;
        }

        /// Folds over all remaining mutable windows from back to front.
        pub fn rfoldMut(*_, comptime Acc: type, init_val: Acc, comptime F: type, func: F): Acc {
            let acc = init_val;
            while (win := _.nextBackMut()) {
                acc = func(acc, win);
            }
            return acc;
        }
    };
}

/// Creates a `WindowsMut` streaming iterator over all contiguous mutable windows
/// of length `size` in `slice`.
/// Mirrors `streaming_iterator::windows_mut`.
pub fn windowsMut(comptime T: type, slice: []T, size: usize): WindowsMut(T) {
    return WindowsMut(T).init(slice, size);
}

/// A read-only streaming iterator returning overlapping immutable subslices of length `size`.
pub fn Windows(comptime T: type): type {
    return struct {
        const Self = @This();

        slice: []const T,
        size: usize,
        position: WindowPosition = WindowPosition.Init,

        /// Creates a `Windows` iterator over `slice` with window length `size`.
        pub static fn init(slice: []const T, size: usize): Self {
            return Self {
                slice: slice,
                size: if (size == 0) 1 else size,
                position: WindowPosition.Init,
            };
        }

        fn consume(*_) {
            switch (_.position) {
                WindowPosition.Init => {},
                WindowPosition.Front => {
                    if (_.slice.len > 0) {
                        _.slice = _.slice[1..];
                    }
                },
                WindowPosition.Back => {
                    if (_.slice.len > 0) {
                        _.slice = _.slice[0..(_.slice.len - 1)];
                    }
                },
            }
        }

        fn getFront(): ([]const T)? {
            if (_.slice.len < _.size) return null;
            return _.slice[0.._.size];
        }

        fn getBack(): ([]const T)? {
            if (_.slice.len < _.size) return null;
            const start = _.slice.len - _.size;
            return _.slice[start..];
        }

        /// Returns the number of remaining windows.
        pub fn len(): usize {
            const avail = switch (_.position) {
                WindowPosition.Init => _.slice.len,
                WindowPosition.Front => _.slice.len -| 1,
                WindowPosition.Back => _.slice.len -| 1,
            };
            return avail -| (_.size - 1);
        }

        /// Advances from the front.
        pub fn advance(*_) {
            _.consume();
            _.position = WindowPosition.Front;
        }

        /// Advances from the back.
        pub fn advanceBack(*_) {
            _.consume();
            _.position = WindowPosition.Back;
        }

        /// Gets the current window.
        pub fn get(): ([]const T)? {
            return switch (_.position) {
                WindowPosition.Init => null,
                WindowPosition.Front => _.getFront(),
                WindowPosition.Back => _.getBack(),
            };
        }

        /// Advances and returns the next window from the front.
        pub fn next(*_): ([]const T)? {
            _.advance();
            return _.getFront();
        }

        /// Advances and returns the next window from the back.
        pub fn nextBack(*_): ([]const T)? {
            _.advanceBack();
            return _.getBack();
        }

        /// Returns exact `SizeHint`.
        pub fn sizeHint(): SizeHint {
            return SizeHint.exact(_.len());
        }

        /// Returns `true` if exhausted.
        pub fn isDone(): bool {
            return _.slice.len < _.size;
        }

        /// Returns remaining window count.
        pub fn count(): usize {
            return _.len();
        }
    };
}

/// Creates a read-only `Windows` streaming iterator over `slice`.
pub fn windows(comptime T: type, slice: []const T, size: usize): Windows(T) {
    return Windows(T).init(slice, size);
}
