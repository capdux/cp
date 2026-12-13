// packages/io-uring/src/sys_loongarch64_offsets.cp — Linux io_uring loongarch64 C struct field offset table
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/sys/sys_loongarch64.rs)

/// Field byte-offset descriptor for `loongarch64` Linux io_uring ABI.
pub struct Loongarch64FieldOffset {
    pub struct_name: string;
    pub field_name: string;
    pub byte_offset: usize;
}

/// Looks up the exact C ABI byte offset of `struct_name.field_name` on `loongarch64`.
pub fn lookupLoongarch64Offset(struct_name: string, field_name: string): usize? {
    if (struct_name == "__kernel_timespec" && field_name == "tv_sec") { return 0; }
    if (struct_name == "__kernel_timespec" && field_name == "tv_nsec") { return 8; }
    if (struct_name == "open_how" && field_name == "flags") { return 0; }
    if (struct_name == "open_how" && field_name == "mode") { return 8; }
    if (struct_name == "open_how" && field_name == "resolve") { return 16; }
    if (struct_name == "io_uring_sqe__bindgen_ty_1__bindgen_ty_1" && field_name == "cmd_op") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_1__bindgen_ty_1" && field_name == "__pad1") { return 4; }
    if (struct_name == "io_uring_sqe__bindgen_ty_1" && field_name == "off") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_1" && field_name == "addr2") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_2__bindgen_ty_1" && field_name == "level") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_2__bindgen_ty_1" && field_name == "optname") { return 4; }
    if (struct_name == "io_uring_sqe__bindgen_ty_2" && field_name == "addr") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_2" && field_name == "splice_off_in") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "rw_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "fsync_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "poll_events") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "poll32_events") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "sync_range_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "msg_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "timeout_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "accept_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "cancel_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "open_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "statx_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "fadvise_advice") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "splice_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "rename_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "unlink_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "hardlink_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "xattr_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "msg_ring_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "uring_cmd_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "waitid_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "futex_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "install_fd_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "nop_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_3" && field_name == "pipe_flags") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_4" && field_name == "buf_index") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_4" && field_name == "buf_group") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5__bindgen_ty_1" && field_name == "addr_len") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5__bindgen_ty_1" && field_name == "__pad3") { return 2; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5__bindgen_ty_2" && field_name == "write_stream") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5__bindgen_ty_2" && field_name == "__pad4") { return 1; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5" && field_name == "splice_fd_in") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5" && field_name == "file_index") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5" && field_name == "zcrx_ifq_idx") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_5" && field_name == "optlen") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_6__bindgen_ty_1" && field_name == "addr3") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_6__bindgen_ty_1" && field_name == "__pad2") { return 8; }
    if (struct_name == "io_uring_sqe__bindgen_ty_6__bindgen_ty_2" && field_name == "attr_ptr") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_6__bindgen_ty_2" && field_name == "attr_type_mask") { return 8; }
    if (struct_name == "io_uring_sqe__bindgen_ty_6" && field_name == "optval") { return 0; }
    if (struct_name == "io_uring_sqe__bindgen_ty_6" && field_name == "cmd") { return 0; }
    if (struct_name == "io_uring_sqe" && field_name == "opcode") { return 0; }
    if (struct_name == "io_uring_sqe" && field_name == "flags") { return 1; }
    if (struct_name == "io_uring_sqe" && field_name == "ioprio") { return 2; }
    if (struct_name == "io_uring_sqe" && field_name == "fd") { return 4; }
    if (struct_name == "io_uring_sqe" && field_name == "len") { return 24; }
    if (struct_name == "io_uring_sqe" && field_name == "user_data") { return 32; }
    if (struct_name == "io_uring_sqe" && field_name == "personality") { return 42; }
    if (struct_name == "io_uring_attr_pi" && field_name == "flags") { return 0; }
    if (struct_name == "io_uring_attr_pi" && field_name == "app_tag") { return 2; }
    if (struct_name == "io_uring_attr_pi" && field_name == "len") { return 4; }
    if (struct_name == "io_uring_attr_pi" && field_name == "addr") { return 8; }
    if (struct_name == "io_uring_attr_pi" && field_name == "seed") { return 16; }
    if (struct_name == "io_uring_attr_pi" && field_name == "rsvd") { return 24; }
    if (struct_name == "io_uring_cqe" && field_name == "user_data") { return 0; }
    if (struct_name == "io_uring_cqe" && field_name == "res") { return 8; }
    if (struct_name == "io_uring_cqe" && field_name == "flags") { return 12; }
    if (struct_name == "io_uring_cqe" && field_name == "big_cqe") { return 16; }
    if (struct_name == "io_sqring_offsets" && field_name == "head") { return 0; }
    if (struct_name == "io_sqring_offsets" && field_name == "tail") { return 4; }
    if (struct_name == "io_sqring_offsets" && field_name == "ring_mask") { return 8; }
    if (struct_name == "io_sqring_offsets" && field_name == "ring_entries") { return 12; }
    if (struct_name == "io_sqring_offsets" && field_name == "flags") { return 16; }
    if (struct_name == "io_sqring_offsets" && field_name == "dropped") { return 20; }
    if (struct_name == "io_sqring_offsets" && field_name == "array") { return 24; }
    if (struct_name == "io_sqring_offsets" && field_name == "resv1") { return 28; }
    if (struct_name == "io_sqring_offsets" && field_name == "user_addr") { return 32; }
    if (struct_name == "io_cqring_offsets" && field_name == "head") { return 0; }
    if (struct_name == "io_cqring_offsets" && field_name == "tail") { return 4; }
    if (struct_name == "io_cqring_offsets" && field_name == "ring_mask") { return 8; }
    if (struct_name == "io_cqring_offsets" && field_name == "ring_entries") { return 12; }
    if (struct_name == "io_cqring_offsets" && field_name == "overflow") { return 16; }
    if (struct_name == "io_cqring_offsets" && field_name == "cqes") { return 20; }
    if (struct_name == "io_cqring_offsets" && field_name == "flags") { return 24; }
    if (struct_name == "io_cqring_offsets" && field_name == "resv1") { return 28; }
    if (struct_name == "io_cqring_offsets" && field_name == "user_addr") { return 32; }
    if (struct_name == "io_uring_params" && field_name == "sq_entries") { return 0; }
    if (struct_name == "io_uring_params" && field_name == "cq_entries") { return 4; }
    if (struct_name == "io_uring_params" && field_name == "flags") { return 8; }
    if (struct_name == "io_uring_params" && field_name == "sq_thread_cpu") { return 12; }
    if (struct_name == "io_uring_params" && field_name == "sq_thread_idle") { return 16; }
    if (struct_name == "io_uring_params" && field_name == "features") { return 20; }
    if (struct_name == "io_uring_params" && field_name == "wq_fd") { return 24; }
    if (struct_name == "io_uring_params" && field_name == "resv") { return 28; }
    if (struct_name == "io_uring_params" && field_name == "sq_off") { return 40; }
    if (struct_name == "io_uring_params" && field_name == "cq_off") { return 80; }
    if (struct_name == "io_uring_files_update" && field_name == "offset") { return 0; }
    if (struct_name == "io_uring_files_update" && field_name == "resv") { return 4; }
    if (struct_name == "io_uring_files_update" && field_name == "fds") { return 8; }
    if (struct_name == "io_uring_region_desc" && field_name == "user_addr") { return 0; }
    if (struct_name == "io_uring_region_desc" && field_name == "size") { return 8; }
    if (struct_name == "io_uring_region_desc" && field_name == "flags") { return 16; }
    if (struct_name == "io_uring_region_desc" && field_name == "id") { return 20; }
    if (struct_name == "io_uring_region_desc" && field_name == "mmap_offset") { return 24; }
    if (struct_name == "io_uring_region_desc" && field_name == "__resv") { return 32; }
    if (struct_name == "io_uring_mem_region_reg" && field_name == "region_uptr") { return 0; }
    if (struct_name == "io_uring_mem_region_reg" && field_name == "flags") { return 8; }
    if (struct_name == "io_uring_mem_region_reg" && field_name == "__resv") { return 16; }
    if (struct_name == "io_uring_rsrc_register" && field_name == "nr") { return 0; }
    if (struct_name == "io_uring_rsrc_register" && field_name == "flags") { return 4; }
    if (struct_name == "io_uring_rsrc_register" && field_name == "resv2") { return 8; }
    if (struct_name == "io_uring_rsrc_register" && field_name == "data") { return 16; }
    if (struct_name == "io_uring_rsrc_register" && field_name == "tags") { return 24; }
    if (struct_name == "io_uring_rsrc_update" && field_name == "offset") { return 0; }
    if (struct_name == "io_uring_rsrc_update" && field_name == "resv") { return 4; }
    if (struct_name == "io_uring_rsrc_update" && field_name == "data") { return 8; }
    if (struct_name == "io_uring_rsrc_update2" && field_name == "offset") { return 0; }
    if (struct_name == "io_uring_rsrc_update2" && field_name == "resv") { return 4; }
    if (struct_name == "io_uring_rsrc_update2" && field_name == "data") { return 8; }
    if (struct_name == "io_uring_rsrc_update2" && field_name == "tags") { return 16; }
    if (struct_name == "io_uring_rsrc_update2" && field_name == "nr") { return 24; }
    if (struct_name == "io_uring_rsrc_update2" && field_name == "resv2") { return 28; }
    if (struct_name == "io_uring_probe_op" && field_name == "op") { return 0; }
    if (struct_name == "io_uring_probe_op" && field_name == "resv") { return 1; }
    if (struct_name == "io_uring_probe_op" && field_name == "flags") { return 2; }
    if (struct_name == "io_uring_probe_op" && field_name == "resv2") { return 4; }
    if (struct_name == "io_uring_probe" && field_name == "last_op") { return 0; }
    if (struct_name == "io_uring_probe" && field_name == "ops_len") { return 1; }
    if (struct_name == "io_uring_probe" && field_name == "resv") { return 2; }
    if (struct_name == "io_uring_probe" && field_name == "resv2") { return 4; }
    if (struct_name == "io_uring_probe" && field_name == "ops") { return 16; }
    if (struct_name == "io_uring_restriction__bindgen_ty_1" && field_name == "register_op") { return 0; }
    if (struct_name == "io_uring_restriction__bindgen_ty_1" && field_name == "sqe_op") { return 0; }
    if (struct_name == "io_uring_restriction__bindgen_ty_1" && field_name == "sqe_flags") { return 0; }
    if (struct_name == "io_uring_restriction" && field_name == "opcode") { return 0; }
    if (struct_name == "io_uring_restriction" && field_name == "resv") { return 3; }
    if (struct_name == "io_uring_restriction" && field_name == "resv2") { return 4; }
    if (struct_name == "io_uring_clock_register" && field_name == "clockid") { return 0; }
    if (struct_name == "io_uring_clock_register" && field_name == "__resv") { return 4; }
    if (struct_name == "io_uring_clone_buffers" && field_name == "src_fd") { return 0; }
    if (struct_name == "io_uring_clone_buffers" && field_name == "flags") { return 4; }
    if (struct_name == "io_uring_clone_buffers" && field_name == "src_off") { return 8; }
    if (struct_name == "io_uring_clone_buffers" && field_name == "dst_off") { return 12; }
    if (struct_name == "io_uring_clone_buffers" && field_name == "nr") { return 16; }
    if (struct_name == "io_uring_clone_buffers" && field_name == "pad") { return 20; }
    if (struct_name == "io_uring_buf" && field_name == "addr") { return 0; }
    if (struct_name == "io_uring_buf" && field_name == "len") { return 8; }
    if (struct_name == "io_uring_buf" && field_name == "bid") { return 12; }
    if (struct_name == "io_uring_buf" && field_name == "resv") { return 14; }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_1" && field_name == "resv1") { return 0; }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_1" && field_name == "resv2") { return 8; }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_1" && field_name == "resv3") { return 12; }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_1" && field_name == "tail") { return 14; }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_2" && field_name == "__empty_bufs") { return 0; }
    if (struct_name == "io_uring_buf_ring__bindgen_ty_1__bindgen_ty_2" && field_name == "bufs") { return 0; }
    if (struct_name == "io_uring_buf_reg" && field_name == "ring_addr") { return 0; }
    if (struct_name == "io_uring_buf_reg" && field_name == "ring_entries") { return 8; }
    if (struct_name == "io_uring_buf_reg" && field_name == "bgid") { return 12; }
    if (struct_name == "io_uring_buf_reg" && field_name == "flags") { return 14; }
    if (struct_name == "io_uring_buf_reg" && field_name == "resv") { return 16; }
    if (struct_name == "io_uring_buf_status" && field_name == "buf_group") { return 0; }
    if (struct_name == "io_uring_buf_status" && field_name == "head") { return 4; }
    if (struct_name == "io_uring_buf_status" && field_name == "resv") { return 8; }
    if (struct_name == "io_uring_napi" && field_name == "busy_poll_to") { return 0; }
    if (struct_name == "io_uring_napi" && field_name == "prefer_busy_poll") { return 4; }
    if (struct_name == "io_uring_napi" && field_name == "opcode") { return 5; }
    if (struct_name == "io_uring_napi" && field_name == "pad") { return 6; }
    if (struct_name == "io_uring_napi" && field_name == "op_param") { return 8; }
    if (struct_name == "io_uring_napi" && field_name == "resv") { return 12; }
    if (struct_name == "io_uring_reg_wait" && field_name == "ts") { return 0; }
    if (struct_name == "io_uring_reg_wait" && field_name == "min_wait_usec") { return 16; }
    if (struct_name == "io_uring_reg_wait" && field_name == "flags") { return 20; }
    if (struct_name == "io_uring_reg_wait" && field_name == "sigmask") { return 24; }
    if (struct_name == "io_uring_reg_wait" && field_name == "sigmask_sz") { return 32; }
    if (struct_name == "io_uring_reg_wait" && field_name == "pad") { return 36; }
    if (struct_name == "io_uring_reg_wait" && field_name == "pad2") { return 48; }
    if (struct_name == "io_uring_getevents_arg" && field_name == "sigmask") { return 0; }
    if (struct_name == "io_uring_getevents_arg" && field_name == "sigmask_sz") { return 8; }
    if (struct_name == "io_uring_getevents_arg" && field_name == "min_wait_usec") { return 12; }
    if (struct_name == "io_uring_getevents_arg" && field_name == "ts") { return 16; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "addr") { return 0; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "fd") { return 8; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "flags") { return 12; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "timeout") { return 16; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "opcode") { return 32; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "pad") { return 33; }
    if (struct_name == "io_uring_sync_cancel_reg" && field_name == "pad2") { return 40; }
    if (struct_name == "io_uring_file_index_range" && field_name == "off") { return 0; }
    if (struct_name == "io_uring_file_index_range" && field_name == "len") { return 4; }
    if (struct_name == "io_uring_file_index_range" && field_name == "resv") { return 8; }
    if (struct_name == "io_uring_recvmsg_out" && field_name == "namelen") { return 0; }
    if (struct_name == "io_uring_recvmsg_out" && field_name == "controllen") { return 4; }
    if (struct_name == "io_uring_recvmsg_out" && field_name == "payloadlen") { return 8; }
    if (struct_name == "io_uring_recvmsg_out" && field_name == "flags") { return 12; }
    if (struct_name == "io_uring_zcrx_rqe" && field_name == "off") { return 0; }
    if (struct_name == "io_uring_zcrx_rqe" && field_name == "len") { return 8; }
    if (struct_name == "io_uring_zcrx_rqe" && field_name == "__pad") { return 12; }
    if (struct_name == "io_uring_zcrx_cqe" && field_name == "off") { return 0; }
    if (struct_name == "io_uring_zcrx_cqe" && field_name == "__pad") { return 8; }
    if (struct_name == "io_uring_zcrx_offsets" && field_name == "head") { return 0; }
    if (struct_name == "io_uring_zcrx_offsets" && field_name == "tail") { return 4; }
    if (struct_name == "io_uring_zcrx_offsets" && field_name == "rqes") { return 8; }
    if (struct_name == "io_uring_zcrx_offsets" && field_name == "__resv2") { return 12; }
    if (struct_name == "io_uring_zcrx_offsets" && field_name == "__resv") { return 16; }
    if (struct_name == "io_uring_zcrx_area_reg" && field_name == "addr") { return 0; }
    if (struct_name == "io_uring_zcrx_area_reg" && field_name == "len") { return 8; }
    if (struct_name == "io_uring_zcrx_area_reg" && field_name == "rq_area_token") { return 16; }
    if (struct_name == "io_uring_zcrx_area_reg" && field_name == "flags") { return 24; }
    if (struct_name == "io_uring_zcrx_area_reg" && field_name == "dmabuf_fd") { return 28; }
    if (struct_name == "io_uring_zcrx_area_reg" && field_name == "__resv2") { return 32; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "if_idx") { return 0; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "if_rxq") { return 4; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "rq_entries") { return 8; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "flags") { return 12; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "area_ptr") { return 16; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "region_ptr") { return 24; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "offsets") { return 32; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "zcrx_id") { return 64; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "__resv2") { return 68; }
    if (struct_name == "io_uring_zcrx_ifq_reg" && field_name == "__resv") { return 72; }
    if (struct_name == "futex_waitv" && field_name == "val") { return 0; }
    if (struct_name == "futex_waitv" && field_name == "uaddr") { return 8; }
    if (struct_name == "futex_waitv" && field_name == "flags") { return 16; }
    if (struct_name == "futex_waitv" && field_name == "__reserved") { return 20; }
    return null;
}

/// Verifies whether `struct_name.field_name` matches the expected `loongarch64` ABI byte offset.
pub fn verifyLoongarch64Offset(struct_name: string, field_name: string, expected: usize): bool {
    if (actual := lookupLoongarch64Offset(struct_name, field_name)) {
        return actual == expected;
    }
    return false;
}

/// Total number of verified `loongarch64` struct field offsets.
pub const LOONGARCH64_OFFSET_COUNT: usize = 226;

