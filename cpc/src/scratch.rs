// Reusable scratch buffers and one-shot fast exit helpers (#4).

pub const DEFAULT_SCRATCH_STRING_CAP: usize = 256;
pub const DEFAULT_SCRATCH_STRING_MAX_RETAIN: usize = 64 * 1024;
pub const DEFAULT_SCRATCH_VEC_MAX_RETAIN: usize = 4096;

/// Reusable `String` scratch buffer that clears content while retaining allocated capacity,
/// shrinking back down if a temporary spike exceeds `max_retain`.
#[derive(Debug, Clone)]
pub struct ScratchString {
    buf: String,
    max_retain: usize,
}

impl Default for ScratchString {
    fn default() -> Self {
        Self::new()
    }
}

impl ScratchString {
    pub fn new() -> Self {
        Self {
            buf: String::with_capacity(DEFAULT_SCRATCH_STRING_CAP),
            max_retain: DEFAULT_SCRATCH_STRING_MAX_RETAIN,
        }
    }

    pub fn with_capacity(cap: usize) -> Self {
        Self {
            buf: String::with_capacity(cap),
            max_retain: cap.max(DEFAULT_SCRATCH_STRING_MAX_RETAIN),
        }
    }

    pub fn with_limits(initial_cap: usize, max_retain: usize) -> Self {
        let cap = initial_cap.min(max_retain);
        Self {
            buf: String::with_capacity(cap),
            max_retain,
        }
    }

    pub fn capacity(&self) -> usize {
        self.buf.capacity()
    }

    pub fn max_retain(&self) -> usize {
        self.max_retain
    }

    /// Takes the underlying empty `String` buffer out for temporary use.
    pub fn take_buf(&mut self) -> String {
        let mut buf = std::mem::take(&mut self.buf);
        buf.clear();
        buf
    }

    /// Recycles a `String` buffer back into this scratch slot, clearing its contents and
    /// shrinking it if its capacity exceeds `max_retain`.
    pub fn recycle(&mut self, mut buf: String) {
        buf.clear();
        if buf.capacity() > self.max_retain {
            buf.shrink_to(self.max_retain);
        }
        if buf.capacity() >= self.buf.capacity() {
            self.buf = buf;
        }
    }

    /// Borrows the reusable `String` buffer for the duration of `f`, clearing and
    /// shrinking (if oversized) when `f` returns.
    pub fn scoped<R>(&mut self, f: impl FnOnce(&mut String) -> R) -> R {
        let mut buf = self.take_buf();
        let res = f(&mut buf);
        self.recycle(buf);
        res
    }
}

/// Reusable `Vec<T>` scratch buffer that clears elements while retaining allocated capacity,
/// shrinking back down if a temporary spike exceeds `max_retain`.
#[derive(Debug, Clone)]
pub struct ScratchVec<T> {
    buf: Vec<T>,
    max_retain: usize,
}

impl<T> Default for ScratchVec<T> {
    fn default() -> Self {
        Self::new()
    }
}

impl<T> ScratchVec<T> {
    pub fn new() -> Self {
        Self {
            buf: Vec::new(),
            max_retain: DEFAULT_SCRATCH_VEC_MAX_RETAIN,
        }
    }

    pub fn with_capacity(cap: usize) -> Self {
        Self {
            buf: Vec::with_capacity(cap),
            max_retain: cap.max(DEFAULT_SCRATCH_VEC_MAX_RETAIN),
        }
    }

    pub fn with_limits(initial_cap: usize, max_retain: usize) -> Self {
        let cap = initial_cap.min(max_retain);
        Self {
            buf: Vec::with_capacity(cap),
            max_retain,
        }
    }

    pub fn capacity(&self) -> usize {
        self.buf.capacity()
    }

    pub fn max_retain(&self) -> usize {
        self.max_retain
    }

    /// Takes the underlying empty `Vec<T>` out for temporary use.
    pub fn take(&mut self) -> Vec<T> {
        let mut buf = std::mem::take(&mut self.buf);
        buf.clear();
        buf
    }

    /// Recycles a `Vec<T>` back into this scratch slot, clearing its elements and
    /// shrinking if its capacity exceeds `max_retain`.
    pub fn recycle(&mut self, mut buf: Vec<T>) {
        buf.clear();
        if buf.capacity() > self.max_retain {
            buf.shrink_to(self.max_retain);
        }
        if buf.capacity() >= self.buf.capacity() {
            self.buf = buf;
        }
    }

    /// Borrows the reusable `Vec<T>` for the duration of `f`, automatically recycling it on return.
    pub fn with_vec<R>(&mut self, f: impl FnOnce(&mut Vec<T>) -> R) -> R {
        let mut buf = self.take();
        let res = f(&mut buf);
        self.recycle(buf);
        res
    }
}

/// Controls whether short-lived one-shot CLI invocations skip deep AST/Codegen drop trees on exit.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BriefExitMode {
    Enabled,
    Disabled,
}

impl BriefExitMode {
    pub fn current() -> Self {
        if is_brief_exit_enabled() {
            BriefExitMode::Enabled
        } else {
            BriefExitMode::Disabled
        }
    }

    pub fn is_enabled(self) -> bool {
        matches!(self, BriefExitMode::Enabled)
    }
}

/// Returns `true` unless `CPC_NO_FAST_EXIT=1` is set in the environment.
pub fn is_brief_exit_enabled() -> bool {
    std::env::var("CPC_NO_FAST_EXIT")
        .map(|v| v.trim() != "1")
        .unwrap_or(true)
}

/// Forgets `val` without running recursive destructors when brief-exit mode is enabled.
/// Intended exclusively for short-lived one-shot CLI exit paths (never call in daemon/LSP/tests).
#[inline]
pub fn forget_on_brief_exit<T>(val: T) {
    forget_if_enabled(BriefExitMode::current(), val);
}

/// Explicit-mode helper for `forget_on_brief_exit`.
#[inline]
pub fn forget_if_enabled<T>(mode: BriefExitMode, val: T) {
    if mode.is_enabled() {
        std::mem::forget(val);
    } else {
        drop(val);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::Cell;
    use std::rc::Rc;

    #[test]
    fn test_scratch_string_capacity_reuse() {
        let mut scratch = ScratchString::with_capacity(128);
        assert!(scratch.capacity() >= 128);

        let first_len = scratch.scoped(|buf| {
            assert!(buf.is_empty());
            buf.push_str("hello world from scratch buffer");
            buf.len()
        });
        assert_eq!(first_len, 31);
        let cap_after_first = scratch.capacity();
        assert!(cap_after_first >= 128);

        let mut taken = scratch.take_buf();
        assert!(taken.is_empty());
        assert!(taken.capacity() >= cap_after_first);
        taken.push_str(&"x".repeat(512));
        let expanded_cap = taken.capacity();
        scratch.recycle(taken);

        assert!(scratch.capacity() >= expanded_cap);
        scratch.scoped(|buf| {
            assert!(buf.is_empty(), "recycled buffer must be cleared");
            assert!(buf.capacity() >= expanded_cap);
        });
    }

    #[test]
    fn test_scratch_string_shrinks_after_spike() {
        let mut scratch = ScratchString::with_limits(64, 256);
        let mut peak_cap = 0;
        scratch.scoped(|buf| {
            buf.push_str(&"a".repeat(8192));
            peak_cap = buf.capacity();
        });
        assert!(peak_cap >= 8192);
        assert!(
            scratch.capacity() < peak_cap,
            "oversized scratch string should shrink after spike: cap={}, peak={}",
            scratch.capacity(),
            peak_cap
        );
        assert!(scratch.capacity() <= 512);
    }

    #[test]
    fn test_scratch_vec_reuse_and_shrink() {
        let mut scratch: ScratchVec<usize> = ScratchVec::with_limits(16, 64);
        assert!(scratch.capacity() >= 16);

        let sum = scratch.with_vec(|v| {
            assert!(v.is_empty());
            for i in 0..32 {
                v.push(i);
            }
            v.iter().sum::<usize>()
        });
        assert_eq!(sum, (0..32).sum::<usize>());
        let retained_cap = scratch.capacity();
        assert!(retained_cap >= 32);

        let mut v = scratch.take();
        assert!(v.is_empty());
        assert!(v.capacity() >= retained_cap);
        for i in 0..2048 {
            v.push(i);
        }
        let peak_cap = v.capacity();
        scratch.recycle(v);

        assert!(
            scratch.capacity() < peak_cap,
            "oversized scratch vec should shrink after spike: cap={}, peak={}",
            scratch.capacity(),
            peak_cap
        );
        scratch.with_vec(|v| {
            assert!(v.is_empty());
        });
    }

    #[test]
    fn test_brief_exit_mode_helper() {
        struct DropCounter(Rc<Cell<usize>>);
        impl Drop for DropCounter {
            fn drop(&mut self) {
                self.0.set(self.0.get() + 1);
            }
        }

        let drops = Rc::new(Cell::new(0));
        forget_if_enabled(BriefExitMode::Disabled, DropCounter(drops.clone()));
        assert_eq!(drops.get(), 1);

        forget_if_enabled(BriefExitMode::Enabled, DropCounter(drops.clone()));
        assert_eq!(drops.get(), 1);
    }
}
