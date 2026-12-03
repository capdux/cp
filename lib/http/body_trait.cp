// Source: crates.io/http-body v1.1.0 (https://github.com/hyperium/http-body)
// 1:1 CP port of Rust `http-body` v1.1.0 (`Body` trait, `Frame`, `SizeHint`,
// `reciprocal_add_eq!` macro, `@cfg(...)` gate, and full `///` documentation).

/// Asynchronous HTTP request or response body.
///
/// See `Body` for more details.
///
/// ## Migrated Rust Items from `http-body` v1.1.0
///
/// - `pub trait Body` (`lib.rs:38`): `pollFrame`, `isEndStream`, `sizeHint`
/// - `pub struct Frame<T>` (`frame.rs:5`): `BodyFrame` (`data`, `trailers`, `isData`,
///   `intoData`, `dataRef`, `dataMut`, `isTrailers`, `intoTrailers`, `trailersRef`, `trailersMut`)
/// - `pub struct SizeHint` (`size_hint.rs:8`): `new`, `withExact`, `lower`, `setLower`,
///   `upper`, `setUpper`, `exact`, `setExact`, `add`
/// - `macro_rules! reciprocal_add_eq!` (`size_hint.rs:129`) -> `reciprocalAddEq`
/// - `#[cfg(test)]` (`lib.rs:229`) -> `@cfg(FEATURE_HTTP_BODY_TEST)`

// ============================================================================
// Compile-Time Feature Gate (Mirroring `#[cfg(test)]` in http-body-1.1.0)
// ============================================================================

/// Compile-time feature flag mirroring `#[cfg(test)]` in `http-body-1.1.0/src/lib.rs:229`.
pub const FEATURE_HTTP_BODY_TEST: bool = true;

// ============================================================================
// `SizeHint` (`http-body-1.1.0/src/size_hint.rs`)
// ============================================================================

/// A `Body` size hint.
///
/// The default implementation returns:
///
/// * `0` for `lower`
/// * `null` for `upper`
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeHint {
    lower_bound: u64 = 0,
    upper_bound: u64? = null,

    /// Returns a new `SizeHint` with default values (`lower = 0`, `upper = null`).
    pub static fn new(): SizeHint {
        return SizeHint{
            lower_bound: 0,
            upper_bound: null,
        };
    }

    /// Returns a new `SizeHint` with both upper and lower bounds set to the
    /// given value (`SizeHint::with_exact`).
    pub static fn withExact(value: u64): SizeHint {
        return SizeHint{
            lower_bound: value,
            upper_bound: value,
        };
    }

    /// Returns the lower bound of data that the `Body` will yield before
    /// completing (`SizeHint::lower`).
    pub fn lower(): u64 {
        return _.lower_bound;
    }

    /// Set the value of the `lower` hint (`SizeHint::set_lower`).
    ///
    /// Asserts that `value` is not greater than `upper` (when `upper` is set).
    pub fn setLower(*_, value: u64) {
        if (u := _.upper_bound) {
            if (value > u) {
                @panic("SizeHint.setLower: value is greater than upper");
            }
        }
        _.lower_bound = value;
    }

    /// Returns the upper bound of data that the `Body` will yield before
    /// completing, or `null` if the value is unknown (`SizeHint::upper`).
    pub fn upper(): u64? {
        return _.upper_bound;
    }

    /// Set the value of the `upper` hint value (`SizeHint::set_upper`).
    ///
    /// Asserts that `value` is not less than `lower`.
    pub fn setUpper(*_, value: u64) {
        if (value < _.lower_bound) {
            @panic("SizeHint.setUpper: value is less than lower");
        }
        _.upper_bound = value;
    }

    /// Returns the exact size of data that will be yielded **if** the
    /// `lower` and `upper` bounds are equal (`SizeHint::exact`).
    pub fn exact(): u64? {
        if (u := _.upper_bound) {
            if (_.lower_bound == u) {
                return u;
            }
        }
        return null;
    }

    /// Set the value of the `lower` and `upper` bounds to exactly the same
    /// (`SizeHint::set_exact`).
    pub fn setExact(*_, value: u64) {
        _.lower_bound = value;
        _.upper_bound = value;
    }

    /// Perfectly adds two `SizeHint` values (`core::ops::Add for SizeHint`).
    ///
    /// - `lower = self.lower + rhs.lower`
    /// - `upper = Some(a + b)` if both bounds are known, else `null`.
    pub fn add(rhs: SizeHint): SizeHint {
        let combined_upper: u64? = null;
        if (a := _.upper_bound) {
            if (b := rhs.upper_bound) {
                combined_upper = a + b;
            }
        }
        return SizeHint{
            lower_bound: _.lower_bound + rhs.lower_bound,
            upper_bound: combined_upper,
        };
    }

    /// Returns `true` if two `SizeHint` values have identical `lower` and `upper` bounds.
    pub fn eqHint(other: SizeHint): bool {
        if (_.lower_bound != other.lower_bound) return false;
        if (a := _.upper_bound) {
            if (b := other.upper_bound) {
                return a == b;
            }
            return false;
        }
        return other.upper_bound == null;
    }
}

// ============================================================================
// Migrated Rust `macro_rules! reciprocal_add_eq!` (`http-body-1.1.0/src/size_hint.rs:129`)
// ============================================================================

/// Verifies commutative `SizeHint` addition: `a + b == b + a == expected`.
///
/// Migrated from `macro_rules! reciprocal_add_eq!` in
/// `http-body-1.1.0/src/size_hint.rs:129-134`.
pub fn reciprocalAddEq(a: SizeHint, b: SizeHint, expected_lower: u64, expected_upper: u64?): bool {
    const ab = a.add(b);
    const ba = b.add(a);
    const expected = SizeHint{
        lower_bound: expected_lower,
        upper_bound: expected_upper,
    };
    return ab.eqHint(expected) && ba.eqHint(expected);
}

// ============================================================================
// `BodyFrame` (`http-body-1.1.0/src/frame.rs`)
// ============================================================================

/// Discriminant for `BodyFrame` (`http_body::frame::Kind`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BodyFrameKind {
    /// A DATA frame carrying payload bytes.
    Data,
    /// A TRAILERS frame carrying trailing HTTP header fields.
    Trailers,
}

/// Single HTTP trailer name-value entry carried inside a trailers `BodyFrame`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BodyTrailerEntry {
    /// Lowercase trailer header name.
    pub name: []const u8;
    /// Trailer header value.
    pub value: []const u8;
}

const EMPTY_TRAILERS: [0]BodyTrailerEntry = [];

/// Error set for `BodyFrame` extraction helpers (`intoData` / `intoTrailers`).
pub err BodyFrameError {
    /// Frame was not a DATA frame.
    NotData,
    /// Frame was not a TRAILERS frame.
    NotTrailers,
}

/// A frame of any kind related to an HTTP stream (`http_body::Frame`).
///
/// Frames can contain a data buffer (`BodyFrameKind.Data`) or a slice of
/// trailing headers (`BodyFrameKind.Trailers`) used to finalize the
/// request/response exchange (primarily in HTTP/2 and HTTP/3).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BodyFrame {
    /// Frame kind discriminant (`Data` or `Trailers`).
    pub kind: BodyFrameKind;
    /// Payload byte slice when `kind == .Data`.
    pub payload: []const u8 = "";
    /// Trailer entries slice when `kind == .Trailers`.
    pub trailer_entries: []const BodyTrailerEntry = EMPTY_TRAILERS[0..];

    /// Create a DATA frame with the provided byte buffer (`Frame::data`).
    pub static fn data(buf: []const u8): BodyFrame {
        return BodyFrame{
            kind: .Data,
            payload: buf,
            trailer_entries: EMPTY_TRAILERS[0..],
        };
    }

    /// Create a trailers frame (`Frame::trailers`).
    pub static fn trailers(entries: []const BodyTrailerEntry): BodyFrame {
        return BodyFrame{
            kind: .Trailers,
            payload: "",
            trailer_entries: entries,
        };
    }

    /// Returns whether this is a DATA frame (`Frame::is_data`).
    pub fn isData(): bool {
        return _.kind == .Data;
    }

    /// Consumes self into the buf of the DATA frame (`Frame::into_data`).
    ///
    /// Returns `BodyFrameError.NotData` when frame is not a DATA frame.
    pub fn intoData(): BodyFrameError![]const u8 {
        if (_.kind == .Data) {
            return _.payload;
        }
        return BodyFrameError.NotData;
    }

    /// If this is a DATA frame, returns its byte slice, or `null` otherwise (`Frame::data_ref`).
    pub fn dataRef(): ([]const u8)? {
        if (_.kind == .Data) {
            return _.payload;
        }
        return null;
    }

    /// If this is a DATA frame, returns a mutable pointer to its payload field (`Frame::data_mut`).
    pub fn dataMut(*_): (*[]const u8)? {
        if (_.kind == .Data) {
            return &_.payload;
        }
        return null;
    }

    /// Returns whether this is a trailers frame (`Frame::is_trailers`).
    pub fn isTrailers(): bool {
        return _.kind == .Trailers;
    }

    /// Consumes self into the trailers slice (`Frame::into_trailers`).
    ///
    /// Returns `BodyFrameError.NotTrailers` when frame is not a trailers frame.
    pub fn intoTrailers(): BodyFrameError![]const BodyTrailerEntry {
        if (_.kind == .Trailers) {
            return _.trailer_entries;
        }
        return BodyFrameError.NotTrailers;
    }

    /// If this is a trailers frame, returns its entries slice, or `null` otherwise (`Frame::trailers_ref`).
    pub fn trailersRef(): ([]const BodyTrailerEntry)? {
        if (_.kind == .Trailers) {
            return _.trailer_entries;
        }
        return null;
    }

    /// If this is a trailers frame, returns a mutable pointer to its entries field (`Frame::trailers_mut`).
    pub fn trailersMut(*_): (*[]const BodyTrailerEntry)? {
        if (_.kind == .Trailers) {
            return &_.trailer_entries;
        }
        return null;
    }
}

// ============================================================================
// `Body` Trait & Implementations (`http-body-1.1.0/src/lib.rs:38-227`)
// ============================================================================

/// Poll state returned by `Body.pollFrame` (`std::task::Poll<Option<Frame>>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BodyPollState {
    /// The next frame is not ready yet (`Poll::Pending`).
    Pending,
    /// A frame is ready (`Poll::Ready(Some(Ok(frame)))`).
    ReadyFrame,
    /// All frames have been yielded (`Poll::Ready(None)`).
    EndOfStream,
    /// Stream encountered a fatal error (`Poll::Ready(Some(Err(e)))`).
    Error,
}

/// Result of calling `Body.pollFrame`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BodyPollResult {
    /// Poll status discriminant.
    pub state: BodyPollState;
    /// Yielded frame when `state == .ReadyFrame`.
    pub frame: BodyFrame? = null;
    /// Optional error message when `state == .Error`.
    pub error_msg: []const u8 = "";

    /// Construct a `Pending` poll result.
    pub static fn pending(): BodyPollResult {
        return BodyPollResult{ state: .Pending, frame: null, error_msg: "" };
    }

    /// Construct a `ReadyFrame` poll result carrying `frame`.
    pub static fn ready(frame: BodyFrame): BodyPollResult {
        return BodyPollResult{ state: .ReadyFrame, frame: frame, error_msg: "" };
    }

    /// Construct an `EndOfStream` poll result (`Poll::Ready(None)`).
    pub static fn end(): BodyPollResult {
        return BodyPollResult{ state: .EndOfStream, frame: null, error_msg: "" };
    }

    /// Construct an `Error` poll result.
    pub static fn failed(msg: []const u8): BodyPollResult {
        return BodyPollResult{ state: .Error, frame: null, error_msg: msg };
    }
}

/// Trait representing a streaming body of a Request or Response (`http_body::Body`).
///
/// Individual frames are streamed via the `pollFrame` function, which yields
/// instances of `BodyFrame`.
///
/// Frames can contain a data buffer or an optional set of trailers used to
/// finalize the request/response exchange (primarily for HTTP/2 and HTTP/3).
///
/// The `sizeHint` function provides insight into the total number of bytes
/// that will be streamed.
pub trait Body {
    /// Attempt to pull out the next frame of this stream (`Body::poll_frame`).
    ///
    /// - `BodyPollState.Pending` if the next frame is not ready yet.
    /// - `BodyPollState.ReadyFrame` when the next frame is available.
    /// - `BodyPollState.Error` when an error has been reached.
    /// - `BodyPollState.EndOfStream` once all frames have been returned.
    fn pollFrame(*_): BodyPollResult;

    /// A hint that may return `true` when the end of stream has been reached
    /// (`Body::is_end_stream`).
    ///
    /// Returning `true` allows consumers of this body to optimize, such as not
    /// calling `pollFrame` again.
    fn isEndStream(): bool;

    /// A hint that returns the bounds on the remaining length of the stream
    /// (`Body::size_hint`).
    ///
    /// When the **exact** remaining length of the stream is known, the upper
    /// bound will be set and will equal the lower bound.
    fn sizeHint(): SizeHint;
}

/// An empty HTTP `Body` that immediately yields `EndOfStream` with exact size 0.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EmptyBody {
    _unused: u8 = 0,

    /// Construct a new `EmptyBody`.
    pub static fn new(): EmptyBody {
        return EmptyBody{};
    }
}

impl Body for EmptyBody {
    pub fn pollFrame(*_): BodyPollResult {
        return BodyPollResult.end();
    }

    pub fn isEndStream(): bool {
        return true;
    }

    pub fn sizeHint(): SizeHint {
        return SizeHint.withExact(0);
    }
}

/// A `Body` backed by a UTF-8 string slice (mirrors `impl Body for String` in
/// `http-body-1.1.0/src/lib.rs:204-227`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StringBody {
    /// Remaining unconsumed string bytes.
    pub data: []const u8 = "",

    /// Construct a `StringBody` from a string slice.
    pub static fn fromStr(s: []const u8): StringBody {
        return StringBody{ data: s };
    }
}

impl Body for StringBody {
    pub fn pollFrame(*_): BodyPollResult {
        if (_.data.len > 0) {
            const s = _.data;
            _.data = "";
            return BodyPollResult.ready(BodyFrame.data(s));
        }
        return BodyPollResult.end();
    }

    pub fn isEndStream(): bool {
        return _.data.len == 0;
    }

    pub fn sizeHint(): SizeHint {
        return SizeHint.withExact(_.data.len as u64);
    }
}

/// A `Body` backed by a raw byte slice plus optional trailing headers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FullBytesBody {
    /// Remaining unconsumed payload bytes.
    pub bytes: []const u8 = "",
    /// Optional trailing headers emitted after payload bytes.
    pub trailers: []const BodyTrailerEntry = EMPTY_TRAILERS[0..],
    /// Whether trailing headers have already been yielded.
    pub trailers_sent: bool = false,

    /// Construct a `FullBytesBody` from raw bytes (no trailers).
    pub static fn fromBytes(b: []const u8): FullBytesBody {
        return FullBytesBody{
            bytes: b,
            trailers: EMPTY_TRAILERS[0..],
            trailers_sent: true,
        };
    }

    /// Construct a `FullBytesBody` with both payload bytes and trailing headers.
    pub static fn withTrailers(b: []const u8, t: []const BodyTrailerEntry): FullBytesBody {
        return FullBytesBody{
            bytes: b,
            trailers: t,
            trailers_sent: t.len == 0,
        };
    }
}

impl Body for FullBytesBody {
    pub fn pollFrame(*_): BodyPollResult {
        if (_.bytes.len > 0) {
            const chunk = _.bytes;
            _.bytes = "";
            return BodyPollResult.ready(BodyFrame.data(chunk));
        }
        if (!_.trailers_sent && _.trailers.len > 0) {
            _.trailers_sent = true;
            return BodyPollResult.ready(BodyFrame.trailers(_.trailers));
        }
        return BodyPollResult.end();
    }

    pub fn isEndStream(): bool {
        return _.bytes.len == 0 && (_.trailers_sent || _.trailers.len == 0);
    }

    pub fn sizeHint(): SizeHint {
        return SizeHint.withExact(_.bytes.len as u64);
    }
}

// ============================================================================
// Compile-Time Gated Self-Checks (`#[cfg(test)]` in http-body-1.1.0)
// ============================================================================

/// Verifies `SizeHint` addition proof using `reciprocalAddEq`.
///
/// Mirrors `#[test] fn size_hint_addition_proof` (`size_hint.rs:101`) and
/// `#[cfg(test)] fn _assert_bounds` (`lib.rs:229`).
@cfg(FEATURE_HTTP_BODY_TEST)
pub fn verifySizeHintAddition(): bool {
    const exact_1 = SizeHint.withExact(1);
    const exact_2 = SizeHint.withExact(2);
    if (!reciprocalAddEq(exact_1, exact_2, 3, 3)) return false;

    const some_lhs = SizeHint{ lower_bound: 4, upper_bound: 8 };
    const some_rhs = SizeHint{ lower_bound: 16, upper_bound: 32 };
    if (!reciprocalAddEq(some_lhs, some_rhs, 20, 40)) return false;

    const none_lhs = SizeHint{ lower_bound: 64, upper_bound: null };
    const none_rhs = SizeHint{ lower_bound: 128, upper_bound: null };
    if (!reciprocalAddEq(none_lhs, none_rhs, 192, null)) return false;
    if (!reciprocalAddEq(some_lhs, none_rhs, 132, null)) return false;

    return true;
}
