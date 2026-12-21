// impl_more::async_io_forward — Code generators for Future, std::io::Read/Write/BufRead & fmt::Write forwarding
const std = @import("std");
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Generate `impl core::future::Future for Wrapper` forwarding `poll` to an `Unpin` inner future field.
pub fn genForwardFuture(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    output_type: []const u8,
): ![]u8 {
    if (output_type.len == 0) return ImplMoreError.EmptyTypeName;
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    type Output = {s};
        \\
        \\    fn poll(
        \\        self: ::core::pin::Pin<&mut Self>,
        \\        cx: &mut ::core::task::Context<'_>,
        \\    ) -> ::core::task::Poll<Self::Output> {{
        \\        ::core::future::Future::poll(::core::pin::Pin::new(&mut self.get_mut().{s}), cx)
        \\    }}
        \\
        ,
        .{ output_type, member },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::future::Future", body);
}

/// Generate `impl std::io::Read for Wrapper` forwarding `read` and `read_vectored` to `field`.
pub fn genForwardIoRead(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn read(&mut self, buf: &mut [u8]) -> ::std::io::Result<usize> {{
        \\        ::std::io::Read::read(&mut {s}, buf)
        \\    }}
        \\
        \\    fn read_vectored(&mut self, bufs: &mut [::std::io::IoSliceMut<'_>]) -> ::std::io::Result<usize> {{
        \\        ::std::io::Read::read_vectored(&mut {s}, bufs)
        \\    }}
        \\
        ,
        .{ access, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::std::io::Read", body);
}

/// Generate `impl std::io::Write for Wrapper` forwarding `write`, `write_vectored`, and `flush` to `field`.
pub fn genForwardIoWrite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn write(&mut self, buf: &[u8]) -> ::std::io::Result<usize> {{
        \\        ::std::io::Write::write(&mut {s}, buf)
        \\    }}
        \\
        \\    fn write_vectored(&mut self, bufs: &[::std::io::IoSlice<'_>]) -> ::std::io::Result<usize> {{
        \\        ::std::io::Write::write_vectored(&mut {s}, bufs)
        \\    }}
        \\
        \\    fn flush(&mut self) -> ::std::io::Result<()> {{
        \\        ::std::io::Write::flush(&mut {s})
        \\    }}
        \\
        ,
        .{ access, access, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::std::io::Write", body);
}

/// Generate `impl std::io::BufRead for Wrapper` forwarding `fill_buf` and `consume`.
pub fn genForwardIoBufRead(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn fill_buf(&mut self) -> ::std::io::Result<&[u8]> {{
        \\        ::std::io::BufRead::fill_buf(&mut {s})
        \\    }}
        \\
        \\    fn consume(&mut self, amt: usize) {{
        \\        ::std::io::BufRead::consume(&mut {s}, amt);
        \\    }}
        \\
        ,
        .{ access, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::std::io::BufRead", body);
}

/// Generate `impl core::fmt::Write for Wrapper` forwarding `write_str` and `write_char`.
pub fn genForwardFmtWrite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn write_str(&mut self, s: &str) -> ::core::fmt::Result {{
        \\        ::core::fmt::Write::write_str(&mut {s}, s)
        \\    }}
        \\
        \\    fn write_char(&mut self, c: char) -> ::core::fmt::Result {{
        \\        ::core::fmt::Write::write_char(&mut {s}, c)
        \\    }}
        \\
        ,
        .{ access, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::fmt::Write", body);
}

/// Generate both `std::io::Read` and `std::io::Write` forwarding impls for a stream wrapper.
pub fn genForwardIoReadWrite(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const r = try genForwardIoRead(allocator, ty, field);
    defer { unsafe { allocator.free(r); } }
    const w = try genForwardIoWrite(allocator, ty, field);
    defer { unsafe { allocator.free(w); } }
    return try std.fmt.allocPrint(allocator, "{s}\n{s}", .{ r, w });
}
