use std::fs::File;
use std::io::Cursor;
use std::path::Path;
use std::slice;

use symphonia::core::audio::SampleBuffer;
use symphonia::core::codecs::{
    CodecType, Decoder, DecoderOptions, CODEC_TYPE_AAC, CODEC_TYPE_ALAC, CODEC_TYPE_FLAC,
    CODEC_TYPE_MP1, CODEC_TYPE_MP2, CODEC_TYPE_MP3, CODEC_TYPE_NULL, CODEC_TYPE_VORBIS,
};
use symphonia::core::errors::Error as SymError;
use symphonia::core::formats::{FormatOptions, FormatReader, SeekMode, SeekTo};
use symphonia::core::io::MediaSourceStream;
use symphonia::core::meta::MetadataOptions;
use symphonia::core::probe::Hint;
use symphonia::core::units::Time;

const VERSION_STR: &str = "symphonia-0.5.5";

fn alloc_u8_buf(mut v: Vec<u8>) -> (*mut u8, usize) {
    v.shrink_to_fit();
    let len = v.len();
    if len == 0 {
        return (std::ptr::null_mut(), 0);
    }
    let ptr = v.as_mut_ptr();
    std::mem::forget(v);
    (ptr, len)
}

fn alloc_f32_buf(mut v: Vec<f32>) -> (*mut f32, usize) {
    v.shrink_to_fit();
    let len = v.len();
    if len == 0 {
        return (std::ptr::null_mut(), 0);
    }
    let ptr = v.as_mut_ptr();
    std::mem::forget(v);
    (ptr, len)
}

fn alloc_i16_buf(mut v: Vec<i16>) -> (*mut i16, usize) {
    v.shrink_to_fit();
    let len = v.len();
    if len == 0 {
        return (std::ptr::null_mut(), 0);
    }
    let ptr = v.as_mut_ptr();
    std::mem::forget(v);
    (ptr, len)
}

unsafe fn write_err(msg: &str, out_err_ptr: *mut *mut u8, out_err_len: *mut usize) {
    if out_err_ptr.is_null() || out_err_len.is_null() {
        return;
    }
    let (p, l) = alloc_u8_buf(msg.as_bytes().to_vec());
    *out_err_ptr = p;
    *out_err_len = l;
}

fn codec_name(ct: CodecType) -> &'static str {
    match ct {
        CODEC_TYPE_MP1 => "mp1",
        CODEC_TYPE_MP2 => "mp2",
        CODEC_TYPE_MP3 => "mp3",
        CODEC_TYPE_AAC => "aac",
        CODEC_TYPE_FLAC => "flac",
        CODEC_TYPE_VORBIS => "vorbis",
        CODEC_TYPE_ALAC => "alac",
        _ => "pcm",
    }
}

fn build_hint(hint_ext_ptr: *const u8, hint_ext_len: usize) -> Hint {
    let mut hint = Hint::new();
    if !hint_ext_ptr.is_null() && hint_ext_len > 0 {
        let bytes = unsafe { slice::from_raw_parts(hint_ext_ptr, hint_ext_len) };
        if let Ok(ext) = std::str::from_utf8(bytes) {
            let trimmed = ext.trim().trim_start_matches('.');
            if !trimmed.is_empty() {
                hint.with_extension(trimmed);
            }
        }
    }
    hint
}

fn open_from_mss(
    mss: MediaSourceStream,
    hint: Hint,
) -> Result<(Box<dyn FormatReader>, Box<dyn Decoder>, u32, u32, u32, u32, u64, u64, &'static str), String>
{
    let probed = symphonia::default::get_probe()
        .format(&hint, mss, &FormatOptions::default(), &MetadataOptions::default())
        .map_err(|e| format!("probe failed: {}", e))?;

    let format = probed.format;
    let track = format
        .tracks()
        .iter()
        .find(|t| t.codec_params.codec != CODEC_TYPE_NULL)
        .ok_or_else(|| "no supported audio track found".to_string())?;

    let track_id = track.id;
    let params = &track.codec_params;
    let sample_rate = params.sample_rate.unwrap_or(0);
    let channels = params.channels.map(|c| c.count() as u32).unwrap_or(0);
    let bits_per_sample = params
        .bits_per_sample
        .or(params.bits_per_coded_sample)
        .unwrap_or(0);
    let n_frames = params.n_frames.unwrap_or(0);
    let duration_ms = if sample_rate > 0 && n_frames > 0 {
        (n_frames.saturating_mul(1000)) / (sample_rate as u64)
    } else {
        0
    };
    let cname = codec_name(params.codec);

    let decoder = symphonia::default::get_codecs()
        .make(params, &DecoderOptions::default())
        .map_err(|e| format!("decoder init failed: {}", e))?;

    Ok((
        format,
        decoder,
        track_id,
        sample_rate,
        channels,
        bits_per_sample,
        n_frames,
        duration_ms,
        cname,
    ))
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    if !out_ptr.is_null() {
        *out_ptr = VERSION_STR.as_ptr();
    }
    if !out_len.is_null() {
        *out_len = VERSION_STR.len();
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_probe(
    data_ptr: *const u8,
    data_len: usize,
    hint_ext_ptr: *const u8,
    hint_ext_len: usize,
    out_sample_rate: *mut u32,
    out_channels: *mut u32,
    out_bits_per_sample: *mut u32,
    out_n_frames: *mut u64,
    out_duration_ms: *mut u64,
    out_codec_ptr: *mut *mut u8,
    out_codec_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    if data_ptr.is_null() || data_len == 0 {
        write_err("empty audio buffer", out_err_ptr, out_err_len);
        return -1;
    }
    let bytes = slice::from_raw_parts(data_ptr, data_len).to_vec();
    let mss = MediaSourceStream::new(Box::new(Cursor::new(bytes)), Default::default());
    let hint = build_hint(hint_ext_ptr, hint_ext_len);

    match open_from_mss(mss, hint) {
        Ok((_, _, _, sr, ch, bps, n_frames, dur_ms, cname)) => {
            if !out_sample_rate.is_null() {
                *out_sample_rate = sr;
            }
            if !out_channels.is_null() {
                *out_channels = ch;
            }
            if !out_bits_per_sample.is_null() {
                *out_bits_per_sample = bps;
            }
            if !out_n_frames.is_null() {
                *out_n_frames = n_frames;
            }
            if !out_duration_ms.is_null() {
                *out_duration_ms = dur_ms;
            }
            if !out_codec_ptr.is_null() && !out_codec_len.is_null() {
                let (p, l) = alloc_u8_buf(cname.as_bytes().to_vec());
                *out_codec_ptr = p;
                *out_codec_len = l;
            }
            0
        }
        Err(e) => {
            write_err(&e, out_err_ptr, out_err_len);
            -1
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decode_f32(
    data_ptr: *const u8,
    data_len: usize,
    hint_ext_ptr: *const u8,
    hint_ext_len: usize,
    out_samples_ptr: *mut *mut f32,
    out_samples_len: *mut usize,
    out_sample_rate: *mut u32,
    out_channels: *mut u32,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    if data_ptr.is_null() || data_len == 0 {
        write_err("empty audio buffer", out_err_ptr, out_err_len);
        return -1;
    }
    let bytes = slice::from_raw_parts(data_ptr, data_len).to_vec();
    let mss = MediaSourceStream::new(Box::new(Cursor::new(bytes)), Default::default());
    let hint = build_hint(hint_ext_ptr, hint_ext_len);

    let (mut format, mut decoder, track_id, mut sr, mut ch, _, _, _, _) =
        match open_from_mss(mss, hint) {
            Ok(v) => v,
            Err(e) => {
                write_err(&e, out_err_ptr, out_err_len);
                return -1;
            }
        };

    let mut samples: Vec<f32> = Vec::new();
    let mut sample_buf: Option<SampleBuffer<f32>> = None;

    loop {
        let packet = match format.next_packet() {
            Ok(p) => p,
            Err(SymError::IoError(ref e))
                if e.kind() == std::io::ErrorKind::UnexpectedEof =>
            {
                break;
            }
            Err(SymError::ResetRequired) => {
                decoder.reset();
                continue;
            }
            Err(_) => break,
        };

        if packet.track_id() != track_id {
            continue;
        }

        match decoder.decode(&packet) {
            Ok(decoded) => {
                let spec = *decoded.spec();
                if sr == 0 {
                    sr = spec.rate;
                }
                if ch == 0 {
                    ch = spec.channels.count() as u32;
                }
                let duration = decoded.capacity() as u64;
                let sbuf = sample_buf.get_or_insert_with(|| SampleBuffer::<f32>::new(duration, spec));
                if sbuf.capacity() < decoded.frames() * spec.channels.count() {
                    *sbuf = SampleBuffer::<f32>::new(duration, spec);
                }
                sbuf.copy_interleaved_ref(decoded);
                samples.extend_from_slice(sbuf.samples());
            }
            Err(SymError::DecodeError(_)) => continue,
            Err(SymError::IoError(_)) => break,
            Err(e) => {
                write_err(&format!("decode failed: {}", e), out_err_ptr, out_err_len);
                return -1;
            }
        }
    }

    if !out_sample_rate.is_null() {
        *out_sample_rate = sr;
    }
    if !out_channels.is_null() {
        *out_channels = ch;
    }
    if !out_samples_ptr.is_null() && !out_samples_len.is_null() {
        let (p, l) = alloc_f32_buf(samples);
        *out_samples_ptr = p;
        *out_samples_len = l;
    }
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decode_i16(
    data_ptr: *const u8,
    data_len: usize,
    hint_ext_ptr: *const u8,
    hint_ext_len: usize,
    out_samples_ptr: *mut *mut i16,
    out_samples_len: *mut usize,
    out_sample_rate: *mut u32,
    out_channels: *mut u32,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    if data_ptr.is_null() || data_len == 0 {
        write_err("empty audio buffer", out_err_ptr, out_err_len);
        return -1;
    }
    let bytes = slice::from_raw_parts(data_ptr, data_len).to_vec();
    let mss = MediaSourceStream::new(Box::new(Cursor::new(bytes)), Default::default());
    let hint = build_hint(hint_ext_ptr, hint_ext_len);

    let (mut format, mut decoder, track_id, mut sr, mut ch, _, _, _, _) =
        match open_from_mss(mss, hint) {
            Ok(v) => v,
            Err(e) => {
                write_err(&e, out_err_ptr, out_err_len);
                return -1;
            }
        };

    let mut samples: Vec<i16> = Vec::new();
    let mut sample_buf: Option<SampleBuffer<i16>> = None;

    loop {
        let packet = match format.next_packet() {
            Ok(p) => p,
            Err(SymError::IoError(ref e))
                if e.kind() == std::io::ErrorKind::UnexpectedEof =>
            {
                break;
            }
            Err(SymError::ResetRequired) => {
                decoder.reset();
                continue;
            }
            Err(_) => break,
        };

        if packet.track_id() != track_id {
            continue;
        }

        match decoder.decode(&packet) {
            Ok(decoded) => {
                let spec = *decoded.spec();
                if sr == 0 {
                    sr = spec.rate;
                }
                if ch == 0 {
                    ch = spec.channels.count() as u32;
                }
                let duration = decoded.capacity() as u64;
                let sbuf = sample_buf.get_or_insert_with(|| SampleBuffer::<i16>::new(duration, spec));
                if sbuf.capacity() < decoded.frames() * spec.channels.count() {
                    *sbuf = SampleBuffer::<i16>::new(duration, spec);
                }
                sbuf.copy_interleaved_ref(decoded);
                samples.extend_from_slice(sbuf.samples());
            }
            Err(SymError::DecodeError(_)) => continue,
            Err(SymError::IoError(_)) => break,
            Err(e) => {
                write_err(&format!("decode failed: {}", e), out_err_ptr, out_err_len);
                return -1;
            }
        }
    }

    if !out_sample_rate.is_null() {
        *out_sample_rate = sr;
    }
    if !out_channels.is_null() {
        *out_channels = ch;
    }
    if !out_samples_ptr.is_null() && !out_samples_len.is_null() {
        let (p, l) = alloc_i16_buf(samples);
        *out_samples_ptr = p;
        *out_samples_len = l;
    }
    0
}

struct StreamDecoder {
    format: Box<dyn FormatReader>,
    decoder: Box<dyn Decoder>,
    track_id: u32,
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decoder_open(
    data_ptr: *const u8,
    data_len: usize,
    hint_ext_ptr: *const u8,
    hint_ext_len: usize,
    out_sample_rate: *mut u32,
    out_channels: *mut u32,
    out_n_frames: *mut u64,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> usize {
    if data_ptr.is_null() || data_len == 0 {
        write_err("empty audio buffer", out_err_ptr, out_err_len);
        return 0;
    }
    let bytes = slice::from_raw_parts(data_ptr, data_len).to_vec();
    let mss = MediaSourceStream::new(Box::new(Cursor::new(bytes)), Default::default());
    let hint = build_hint(hint_ext_ptr, hint_ext_len);

    match open_from_mss(mss, hint) {
        Ok((format, decoder, track_id, sr, ch, _, n_frames, _, _)) => {
            if !out_sample_rate.is_null() {
                *out_sample_rate = sr;
            }
            if !out_channels.is_null() {
                *out_channels = ch;
            }
            if !out_n_frames.is_null() {
                *out_n_frames = n_frames;
            }
            Box::into_raw(Box::new(StreamDecoder {
                format,
                decoder,
                track_id,
            })) as usize
        }
        Err(e) => {
            write_err(&e, out_err_ptr, out_err_len);
            0
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decoder_open_file(
    path_ptr: *const u8,
    path_len: usize,
    out_sample_rate: *mut u32,
    out_channels: *mut u32,
    out_n_frames: *mut u64,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> usize {
    if path_ptr.is_null() || path_len == 0 {
        write_err("empty file path", out_err_ptr, out_err_len);
        return 0;
    }
    let path_str = match std::str::from_utf8(slice::from_raw_parts(path_ptr, path_len)) {
        Ok(s) => s,
        Err(_) => {
            write_err("invalid UTF-8 file path", out_err_ptr, out_err_len);
            return 0;
        }
    };
    let file = match File::open(path_str) {
        Ok(f) => f,
        Err(e) => {
            write_err(&format!("open file failed: {}", e), out_err_ptr, out_err_len);
            return 0;
        }
    };
    let mut hint = Hint::new();
    if let Some(ext) = Path::new(path_str).extension().and_then(|s| s.to_str()) {
        hint.with_extension(ext);
    }
    let mss = MediaSourceStream::new(Box::new(file), Default::default());

    match open_from_mss(mss, hint) {
        Ok((format, decoder, track_id, sr, ch, _, n_frames, _, _)) => {
            if !out_sample_rate.is_null() {
                *out_sample_rate = sr;
            }
            if !out_channels.is_null() {
                *out_channels = ch;
            }
            if !out_n_frames.is_null() {
                *out_n_frames = n_frames;
            }
            Box::into_raw(Box::new(StreamDecoder {
                format,
                decoder,
                track_id,
            })) as usize
        }
        Err(e) => {
            write_err(&e, out_err_ptr, out_err_len);
            0
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decoder_next_f32(
    handle: usize,
    out_samples_ptr: *mut *mut f32,
    out_samples_len: *mut usize,
    out_eof: *mut u8,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    if handle == 0 {
        write_err("null decoder handle", out_err_ptr, out_err_len);
        return -1;
    }
    if !out_eof.is_null() {
        *out_eof = 0;
    }
    let st = &mut *(handle as *mut StreamDecoder);

    loop {
        let packet = match st.format.next_packet() {
            Ok(p) => p,
            Err(SymError::IoError(ref e))
                if e.kind() == std::io::ErrorKind::UnexpectedEof =>
            {
                if !out_eof.is_null() {
                    *out_eof = 1;
                }
                return 0;
            }
            Err(SymError::ResetRequired) => {
                st.decoder.reset();
                continue;
            }
            Err(_) => {
                if !out_eof.is_null() {
                    *out_eof = 1;
                }
                return 0;
            }
        };

        if packet.track_id() != st.track_id {
            continue;
        }

        match st.decoder.decode(&packet) {
            Ok(decoded) => {
                let spec = *decoded.spec();
                let mut sbuf = SampleBuffer::<f32>::new(decoded.capacity() as u64, spec);
                sbuf.copy_interleaved_ref(decoded);
                let vec = sbuf.samples().to_vec();
                if !out_samples_ptr.is_null() && !out_samples_len.is_null() {
                    let (p, l) = alloc_f32_buf(vec);
                    *out_samples_ptr = p;
                    *out_samples_len = l;
                }
                return 0;
            }
            Err(SymError::DecodeError(_)) => continue,
            Err(SymError::IoError(_)) => {
                if !out_eof.is_null() {
                    *out_eof = 1;
                }
                return 0;
            }
            Err(e) => {
                write_err(&format!("decode failed: {}", e), out_err_ptr, out_err_len);
                return -1;
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decoder_seek_ms(
    handle: usize,
    target_ms: u64,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    if handle == 0 {
        write_err("null decoder handle", out_err_ptr, out_err_len);
        return -1;
    }
    let st = &mut *(handle as *mut StreamDecoder);
    let secs = target_ms / 1000;
    let frac = ((target_ms % 1000) as f64) / 1000.0;
    match st.format.seek(
        SeekMode::Coarse,
        SeekTo::Time {
            time: Time::new(secs, frac),
            track_id: Some(st.track_id),
        },
    ) {
        Ok(_) => {
            st.decoder.reset();
            0
        }
        Err(e) => {
            write_err(&format!("seek failed: {}", e), out_err_ptr, out_err_len);
            -1
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_decoder_close(handle: usize) {
    if handle != 0 {
        drop(Box::from_raw(handle as *mut StreamDecoder));
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_free_u8(ptr: *mut u8, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Vec::from_raw_parts(ptr, len, len);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_free_f32(ptr: *mut f32, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Vec::from_raw_parts(ptr, len, len);
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_symphonia_free_i16(ptr: *mut i16, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Vec::from_raw_parts(ptr, len, len);
    }
}
