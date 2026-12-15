// @cap/ffmpeg — Lightweight C-ABI shim over LGPL-2.1-or-later FFmpeg 7.1.1 shared libraries
// Exposes: version, probe, extractFrameRgba, encodeFramesRgba, decodeAudioF32, remux, free.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

static void set_err(char *err_buf, size_t err_cap, const char *msg) {
    if (!err_buf || err_cap == 0) return;
    if (!msg) msg = "unknown ffmpeg error";
    size_t n = strlen(msg);
    if (n >= err_cap) n = err_cap - 1;
    memcpy(err_buf, msg, n);
    err_buf[n] = '\0';
}

static void set_av_err(char *err_buf, size_t err_cap, const char *prefix, int errnum) {
    if (!err_buf || err_cap == 0) return;
    char avmsg[128];
    av_strerror(errnum, avmsg, sizeof(avmsg));
    snprintf(err_buf, err_cap, "%s: %s", prefix, avmsg);
}

static void copy_cstr(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

void cp_ffmpeg_version(const uint8_t **out_ptr, size_t *out_len) {
    const char *v = av_version_info();
    if (!v) v = "7.1.1";
    if (out_ptr) *out_ptr = (const uint8_t *)v;
    if (out_len) *out_len = strlen(v);
}

void cp_ffmpeg_free(void *ptr) {
    free(ptr);
}

int32_t cp_ffmpeg_probe_file(
    const char *path,
    int64_t *out_duration_ms,
    int64_t *out_bit_rate,
    uint32_t *out_nb_streams,
    int32_t *out_video_width,
    int32_t *out_video_height,
    char *out_video_codec,
    size_t out_video_codec_cap,
    int32_t *out_audio_sample_rate,
    int32_t *out_audio_channels,
    char *out_audio_codec,
    size_t out_audio_codec_cap,
    char *out_err,
    size_t out_err_cap
) {
    if (!path || !path[0]) {
        set_err(out_err, out_err_cap, "empty path");
        return -1;
    }
    av_log_set_level(AV_LOG_ERROR);

    AVFormatContext *fmt = NULL;
    int rc = avformat_open_input(&fmt, path, NULL, NULL);
    if (rc < 0) {
        set_av_err(out_err, out_err_cap, "avformat_open_input", rc);
        return -1;
    }
    rc = avformat_find_stream_info(fmt, NULL);
    if (rc < 0) {
        avformat_close_input(&fmt);
        set_av_err(out_err, out_err_cap, "avformat_find_stream_info", rc);
        return -1;
    }

    if (out_duration_ms) {
        *out_duration_ms = (fmt->duration != AV_NOPTS_VALUE) ? (fmt->duration / 1000) : 0;
    }
    if (out_bit_rate) *out_bit_rate = fmt->bit_rate;
    if (out_nb_streams) *out_nb_streams = fmt->nb_streams;
    if (out_video_width) *out_video_width = 0;
    if (out_video_height) *out_video_height = 0;
    if (out_audio_sample_rate) *out_audio_sample_rate = 0;
    if (out_audio_channels) *out_audio_channels = 0;
    copy_cstr(out_video_codec, out_video_codec_cap, "");
    copy_cstr(out_audio_codec, out_audio_codec_cap, "");

    for (unsigned i = 0; i < fmt->nb_streams; i++) {
        AVCodecParameters *par = fmt->streams[i]->codecpar;
        if (par->codec_type == AVMEDIA_TYPE_VIDEO && out_video_width && *out_video_width == 0) {
            *out_video_width = par->width;
            if (out_video_height) *out_video_height = par->height;
            copy_cstr(out_video_codec, out_video_codec_cap, avcodec_get_name(par->codec_id));
        } else if (par->codec_type == AVMEDIA_TYPE_AUDIO && out_audio_sample_rate && *out_audio_sample_rate == 0) {
            *out_audio_sample_rate = par->sample_rate;
            if (out_audio_channels) *out_audio_channels = par->ch_layout.nb_channels;
            copy_cstr(out_audio_codec, out_audio_codec_cap, avcodec_get_name(par->codec_id));
        }
    }

    avformat_close_input(&fmt);
    return 0;
}

int32_t cp_ffmpeg_extract_frame_rgba(
    const char *path,
    int64_t target_ms,
    int32_t *out_width,
    int32_t *out_height,
    uint8_t **out_rgba_ptr,
    size_t *out_rgba_len,
    char *out_err,
    size_t out_err_cap
) {
    if (!path || !path[0]) {
        set_err(out_err, out_err_cap, "empty path");
        return -1;
    }
    av_log_set_level(AV_LOG_ERROR);

    AVFormatContext *fmt = NULL;
    int rc = avformat_open_input(&fmt, path, NULL, NULL);
    if (rc < 0) {
        set_av_err(out_err, out_err_cap, "avformat_open_input", rc);
        return -1;
    }
    if ((rc = avformat_find_stream_info(fmt, NULL)) < 0) {
        avformat_close_input(&fmt);
        set_av_err(out_err, out_err_cap, "avformat_find_stream_info", rc);
        return -1;
    }

    int vidx = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (vidx < 0) {
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "no video stream found");
        return -1;
    }

    AVStream *st = fmt->streams[vidx];
    const AVCodec *codec = avcodec_find_decoder(st->codecpar->codec_id);
    if (!codec) {
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "video decoder not found");
        return -1;
    }

    AVCodecContext *dec = avcodec_alloc_context3(codec);
    if (!dec) {
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "avcodec_alloc_context3 failed");
        return -1;
    }
    if ((rc = avcodec_parameters_to_context(dec, st->codecpar)) < 0) {
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
        set_av_err(out_err, out_err_cap, "open video decoder", rc);
        return -1;
    }
    dec->thread_count = 1;
    if ((rc = avcodec_open2(dec, codec, NULL)) < 0) {
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
        set_av_err(out_err, out_err_cap, "open video decoder", rc);
        return -1;
    }

    if (target_ms > 0) {
        int64_t ts = av_rescale_q(target_ms, (AVRational){1, 1000}, st->time_base);
        av_seek_frame(fmt, vidx, ts, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(dec);
    }

    AVPacket *pkt = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    int got_frame = 0;

    while (av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == vidx) {
            if (avcodec_send_packet(dec, pkt) >= 0) {
                if (avcodec_receive_frame(dec, frame) == 0) {
                    got_frame = 1;
                    av_packet_unref(pkt);
                    break;
                }
            }
        }
        av_packet_unref(pkt);
    }
    if (!got_frame) {
        avcodec_send_packet(dec, NULL);
        if (avcodec_receive_frame(dec, frame) == 0) {
            got_frame = 1;
        }
    }

    int32_t ret = -1;
    if (!got_frame) {
        set_err(out_err, out_err_cap, "no decodable video frame found");
    } else {
        int w = frame->width;
        int h = frame->height;
        size_t rgba_size = (size_t)w * (size_t)h * 4;
        uint8_t *rgba = (uint8_t *)malloc(rgba_size);
        if (!rgba) {
            set_err(out_err, out_err_cap, "out of memory");
        } else {
            struct SwsContext *sws = sws_getContext(
                w, h, (enum AVPixelFormat)frame->format,
                w, h, AV_PIX_FMT_RGBA,
                SWS_BILINEAR | SWS_ACCURATE_RND | SWS_BITEXACT, NULL, NULL, NULL
            );
            if (!sws) {
                free(rgba);
                set_err(out_err, out_err_cap, "sws_getContext failed");
            } else {
                uint8_t *dst_data[4] = { rgba, NULL, NULL, NULL };
                int dst_linesize[4] = { w * 4, 0, 0, 0 };
                sws_scale(sws, (const uint8_t *const *)frame->data, frame->linesize, 0, h, dst_data, dst_linesize);
                sws_freeContext(sws);
                if (out_width) *out_width = w;
                if (out_height) *out_height = h;
                if (out_rgba_ptr) *out_rgba_ptr = rgba;
                if (out_rgba_len) *out_rgba_len = rgba_size;
                ret = 0;
            }
        }
    }

    av_frame_free(&frame);
    av_packet_free(&pkt);
    avcodec_free_context(&dec);
    avformat_close_input(&fmt);
    return ret;
}

int32_t cp_ffmpeg_encode_frames_rgba(
    const char *out_path,
    int32_t width,
    int32_t height,
    int32_t fps,
    const uint8_t *rgba_frames,
    uint32_t num_frames,
    char *out_err,
    size_t out_err_cap
) {
    if (!out_path || !out_path[0] || width <= 0 || height <= 0 || fps <= 0 || !rgba_frames || num_frames == 0) {
        set_err(out_err, out_err_cap, "invalid encode arguments");
        return -1;
    }
    av_log_set_level(AV_LOG_ERROR);

    AVFormatContext *fmt = NULL;
    int rc = avformat_alloc_output_context2(&fmt, NULL, NULL, out_path);
    if (rc < 0 || !fmt) {
        set_av_err(out_err, out_err_cap, "avformat_alloc_output_context2", rc);
        return -1;
    }

    const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_MPEG4);
    if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_MJPEG);
    if (!codec) {
        avformat_free_context(fmt);
        set_err(out_err, out_err_cap, "no LGPL video encoder found");
        return -1;
    }

    AVStream *st = avformat_new_stream(fmt, codec);
    if (!st) {
        avformat_free_context(fmt);
        set_err(out_err, out_err_cap, "avformat_new_stream failed");
        return -1;
    }

    AVCodecContext *enc = avcodec_alloc_context3(codec);
    if (!enc) {
        avformat_free_context(fmt);
        set_err(out_err, out_err_cap, "avcodec_alloc_context3 failed");
        return -1;
    }
    enc->width = width;
    enc->height = height;
    enc->time_base = (AVRational){1, fps};
    enc->framerate = (AVRational){fps, 1};
    enc->pix_fmt = AV_PIX_FMT_YUV420P;
    enc->bit_rate = 400000;
    enc->gop_size = 10;
    enc->thread_count = 1;
    if (fmt->oformat->flags & AVFMT_GLOBALHEADER) {
        enc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    if ((rc = avcodec_open2(enc, codec, NULL)) < 0) {
        avcodec_free_context(&enc);
        avformat_free_context(fmt);
        set_av_err(out_err, out_err_cap, "avcodec_open2", rc);
        return -1;
    }
    if ((rc = avcodec_parameters_from_context(st->codecpar, enc)) < 0) {
        avcodec_free_context(&enc);
        avformat_free_context(fmt);
        set_av_err(out_err, out_err_cap, "avcodec_parameters_from_context", rc);
        return -1;
    }
    st->time_base = enc->time_base;

    if (!(fmt->oformat->flags & AVFMT_NOFILE)) {
        if ((rc = avio_open(&fmt->pb, out_path, AVIO_FLAG_WRITE)) < 0) {
            avcodec_free_context(&enc);
            avformat_free_context(fmt);
            set_av_err(out_err, out_err_cap, "avio_open", rc);
            return -1;
        }
    }
    if ((rc = avformat_write_header(fmt, NULL)) < 0) {
        if (!(fmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&fmt->pb);
        avcodec_free_context(&enc);
        avformat_free_context(fmt);
        set_av_err(out_err, out_err_cap, "avformat_write_header", rc);
        return -1;
    }

    AVFrame *yuv = av_frame_alloc();
    if (!yuv) {
        if (!(fmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&fmt->pb);
        avcodec_free_context(&enc);
        avformat_free_context(fmt);
        set_err(out_err, out_err_cap, "av_frame_alloc failed");
        return -1;
    }
    yuv->format = enc->pix_fmt;
    yuv->width = width;
    yuv->height = height;
    if ((rc = av_frame_get_buffer(yuv, 0)) < 0) {
        av_frame_free(&yuv);
        if (!(fmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&fmt->pb);
        avcodec_free_context(&enc);
        avformat_free_context(fmt);
        set_av_err(out_err, out_err_cap, "av_frame_get_buffer", rc);
        return -1;
    }

    AVPacket *pkt = av_packet_alloc();
    // Use SWS_ACCURATE_RND | SWS_BITEXACT to avoid non-deterministic chroma corruption
    // in libswscale's unrounded SIMD bilinear fast-path when converting RGBA -> YUV420P.
    struct SwsContext *sws = sws_getContext(
        width, height, AV_PIX_FMT_RGBA,
        width, height, AV_PIX_FMT_YUV420P,
        SWS_BILINEAR | SWS_ACCURATE_RND | SWS_BITEXACT, NULL, NULL, NULL
    );
    if (!pkt || !sws) {
        if (sws) sws_freeContext(sws);
        if (pkt) av_packet_free(&pkt);
        av_frame_free(&yuv);
        if (!(fmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&fmt->pb);
        avcodec_free_context(&enc);
        avformat_free_context(fmt);
        set_err(out_err, out_err_cap, "sws_getContext or av_packet_alloc failed");
        return -1;
    }

    size_t frame_stride = (size_t)width * (size_t)height * 4;
    for (uint32_t i = 0; i < num_frames; i++) {
        if ((rc = av_frame_make_writable(yuv)) < 0) {
            sws_freeContext(sws);
            av_packet_free(&pkt);
            av_frame_free(&yuv);
            if (!(fmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&fmt->pb);
            avcodec_free_context(&enc);
            avformat_free_context(fmt);
            set_av_err(out_err, out_err_cap, "av_frame_make_writable", rc);
            return -1;
        }
        const uint8_t *src_data[4] = { rgba_frames + (size_t)i * frame_stride, NULL, NULL, NULL };
        int src_linesize[4] = { width * 4, 0, 0, 0 };
        sws_scale(sws, src_data, src_linesize, 0, height, yuv->data, yuv->linesize);
        yuv->pts = i;
        if (avcodec_send_frame(enc, yuv) == 0) {
            while (avcodec_receive_packet(enc, pkt) == 0) {
                av_packet_rescale_ts(pkt, enc->time_base, st->time_base);
                pkt->stream_index = st->index;
                av_interleaved_write_frame(fmt, pkt);
                av_packet_unref(pkt);
            }
        }
    }

    avcodec_send_frame(enc, NULL);
    while (avcodec_receive_packet(enc, pkt) == 0) {
        av_packet_rescale_ts(pkt, enc->time_base, st->time_base);
        pkt->stream_index = st->index;
        av_interleaved_write_frame(fmt, pkt);
        av_packet_unref(pkt);
    }

    av_write_trailer(fmt);
    sws_freeContext(sws);
    av_packet_free(&pkt);
    av_frame_free(&yuv);
    if (!(fmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&fmt->pb);
    avcodec_free_context(&enc);
    avformat_free_context(fmt);
    return 0;
}

int32_t cp_ffmpeg_decode_audio_f32(
    const char *path,
    int32_t target_sample_rate,
    int32_t target_channels,
    int32_t *out_sample_rate,
    int32_t *out_channels,
    float **out_samples_ptr,
    size_t *out_samples_len,
    char *out_err,
    size_t out_err_cap
) {
    if (!path || !path[0]) {
        set_err(out_err, out_err_cap, "empty path");
        return -1;
    }
    av_log_set_level(AV_LOG_ERROR);

    AVFormatContext *fmt = NULL;
    int rc = avformat_open_input(&fmt, path, NULL, NULL);
    if (rc < 0) {
        set_av_err(out_err, out_err_cap, "avformat_open_input", rc);
        return -1;
    }
    if ((rc = avformat_find_stream_info(fmt, NULL)) < 0) {
        avformat_close_input(&fmt);
        set_av_err(out_err, out_err_cap, "avformat_find_stream_info", rc);
        return -1;
    }

    int aidx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    if (aidx < 0) {
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "no audio stream found");
        return -1;
    }

    AVStream *st = fmt->streams[aidx];
    const AVCodec *codec = avcodec_find_decoder(st->codecpar->codec_id);
    if (!codec) {
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "audio decoder not found");
        return -1;
    }

    AVCodecContext *dec = avcodec_alloc_context3(codec);
    if (!dec || avcodec_parameters_to_context(dec, st->codecpar) < 0 || avcodec_open2(dec, codec, NULL) < 0) {
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "open audio decoder failed");
        return -1;
    }

    int dst_sr = (target_sample_rate > 0) ? target_sample_rate : dec->sample_rate;
    int dst_ch = (target_channels > 0) ? target_channels : dec->ch_layout.nb_channels;
    AVChannelLayout dst_layout;
    av_channel_layout_default(&dst_layout, dst_ch);

    SwrContext *swr = NULL;
    rc = swr_alloc_set_opts2(
        &swr,
        &dst_layout, AV_SAMPLE_FMT_FLT, dst_sr,
        &dec->ch_layout, dec->sample_fmt, dec->sample_rate,
        0, NULL
    );
    if (rc < 0 || !swr || swr_init(swr) < 0) {
        if (swr) swr_free(&swr);
        av_channel_layout_uninit(&dst_layout);
        avcodec_free_context(&dec);
        avformat_close_input(&fmt);
        set_err(out_err, out_err_cap, "swr_init failed");
        return -1;
    }

    float *buf = NULL;
    size_t len = 0;
    size_t cap = 0;

    AVPacket *pkt = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();

    while (av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == aidx && avcodec_send_packet(dec, pkt) >= 0) {
            while (avcodec_receive_frame(dec, frame) == 0) {
                int max_out = av_rescale_rnd(
                    swr_get_delay(swr, dec->sample_rate) + frame->nb_samples,
                    dst_sr, dec->sample_rate, AV_ROUND_UP
                );
                size_t need = len + (size_t)max_out * (size_t)dst_ch;
                if (need > cap) {
                    size_t new_cap = (cap == 0) ? 16384 : cap * 2;
                    while (new_cap < need) new_cap *= 2;
                    float *nb = (float *)realloc(buf, new_cap * sizeof(float));
                    if (!nb) {
                        free(buf);
                        buf = NULL;
                        len = 0;
                        goto cleanup;
                    }
                    buf = nb;
                    cap = new_cap;
                }
                uint8_t *out_ptr = (uint8_t *)(buf + len);
                int got = swr_convert(swr, &out_ptr, max_out, (const uint8_t **)frame->extended_data, frame->nb_samples);
                if (got > 0) {
                    len += (size_t)got * (size_t)dst_ch;
                }
            }
        }
        av_packet_unref(pkt);
    }

cleanup:
    av_frame_free(&frame);
    av_packet_free(&pkt);
    swr_free(&swr);
    av_channel_layout_uninit(&dst_layout);
    avcodec_free_context(&dec);
    avformat_close_input(&fmt);

    if (out_sample_rate) *out_sample_rate = dst_sr;
    if (out_channels) *out_channels = dst_ch;
    if (out_samples_ptr) *out_samples_ptr = buf;
    if (out_samples_len) *out_samples_len = len;
    return 0;
}

int32_t cp_ffmpeg_remux_file(
    const char *in_path,
    const char *out_path,
    char *out_err,
    size_t out_err_cap
) {
    if (!in_path || !in_path[0] || !out_path || !out_path[0]) {
        set_err(out_err, out_err_cap, "empty input or output path");
        return -1;
    }
    av_log_set_level(AV_LOG_ERROR);

    AVFormatContext *ifmt = NULL;
    AVFormatContext *ofmt = NULL;
    int rc = avformat_open_input(&ifmt, in_path, NULL, NULL);
    if (rc < 0) {
        set_av_err(out_err, out_err_cap, "open input", rc);
        return -1;
    }
    if ((rc = avformat_find_stream_info(ifmt, NULL)) < 0) {
        avformat_close_input(&ifmt);
        set_av_err(out_err, out_err_cap, "find_stream_info", rc);
        return -1;
    }
    if ((rc = avformat_alloc_output_context2(&ofmt, NULL, NULL, out_path)) < 0 || !ofmt) {
        avformat_close_input(&ifmt);
        set_av_err(out_err, out_err_cap, "alloc output context", rc);
        return -1;
    }

    for (unsigned i = 0; i < ifmt->nb_streams; i++) {
        AVStream *in_st = ifmt->streams[i];
        AVStream *out_st = avformat_new_stream(ofmt, NULL);
        if (!out_st || avcodec_parameters_copy(out_st->codecpar, in_st->codecpar) < 0) {
            avformat_free_context(ofmt);
            avformat_close_input(&ifmt);
            set_err(out_err, out_err_cap, "copy stream parameters failed");
            return -1;
        }
        out_st->codecpar->codec_tag = 0;
    }

    if (!(ofmt->oformat->flags & AVFMT_NOFILE)) {
        if ((rc = avio_open(&ofmt->pb, out_path, AVIO_FLAG_WRITE)) < 0) {
            avformat_free_context(ofmt);
            avformat_close_input(&ifmt);
            set_av_err(out_err, out_err_cap, "avio_open", rc);
            return -1;
        }
    }
    if ((rc = avformat_write_header(ofmt, NULL)) < 0) {
        if (!(ofmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&ofmt->pb);
        avformat_free_context(ofmt);
        avformat_close_input(&ifmt);
        set_av_err(out_err, out_err_cap, "write_header", rc);
        return -1;
    }

    AVPacket *pkt = av_packet_alloc();
    while (av_read_frame(ifmt, pkt) >= 0) {
        AVStream *in_st = ifmt->streams[pkt->stream_index];
        AVStream *out_st = ofmt->streams[pkt->stream_index];
        av_packet_rescale_ts(pkt, in_st->time_base, out_st->time_base);
        pkt->pos = -1;
        av_interleaved_write_frame(ofmt, pkt);
        av_packet_unref(pkt);
    }
    av_write_trailer(ofmt);

    av_packet_free(&pkt);
    if (!(ofmt->oformat->flags & AVFMT_NOFILE)) avio_closep(&ofmt->pb);
    avformat_free_context(ofmt);
    avformat_close_input(&ifmt);
    return 0;
}
