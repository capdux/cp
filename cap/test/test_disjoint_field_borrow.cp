import { print } from "cap:io";

class Header {
    content_type: string;
    content_len: i32;
}

class HTTPContext {
    header: Header;
    status_code: i32;
    body_read: i32;
    active_timer: i32;

    fn update_fields(*_) {
        // Disjoint borrows on `_` fields
        let status_ref = &mut _.status_code;
        let timer_ref = &mut _.active_timer;
        status_ref.* = 200;
        timer_ref.* = 999;
    }
}

class InternalLoopData {
    q_len: i32;
    active_timer: i32;
    max_batch: i32;
}

fn process_internal_loop(data: *InternalLoopData) {
    // 1. Simultaneous mutable borrows to disjoint fields
    let q = &mut data.q_len;
    let t = &mut data.active_timer;
    let b = &mut data.max_batch;

    q.* = 42;
    t.* = 100;
    b.* = 1024;
}

fn process_nested(ctx: *HTTPContext) {
    // 2. Disjoint borrows on nested struct fields
    let h_len = &mut ctx.header.content_len;
    let b_read = &mut ctx.body_read;

    h_len.* = 4096;
    b_read.* = 128;
}

pub fn main() {
    let loop_data = new InternalLoopData(0, 0, 0);
    process_internal_loop(&loop_data);
    if (loop_data.q_len != 42) {
        @panic("q_len mismatch");
    }
    if (loop_data.active_timer != 100) {
        @panic("active_timer mismatch");
    }
    if (loop_data.max_batch != 1024) {
        @panic("max_batch mismatch");
    }

    let hdr = new Header("application/json", 0);
    let http_ctx = new HTTPContext(hdr, 0, 0, 0);
    http_ctx.update_fields();
    if (http_ctx.status_code != 200 || http_ctx.active_timer != 999) {
        @panic("ctx field update failed");
    }

    process_nested(&http_ctx);
    if (http_ctx.header.content_len != 4096 || http_ctx.body_read != 128) {
        @panic("nested field update failed");
    }

    print("Disjoint field borrowing test passed! ✓");
}
