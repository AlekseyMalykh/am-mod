use crate::model::Peaks;
use mpc_sample_sdk::platform::wav;
use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::os::fd::AsRawFd;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering};

pub fn read(
    path: &Path,
    frames: u32,
    channels: u16,
    rate: u32,
    cancelled: &AtomicBool,
) -> Option<Vec<[f32; 2]>> {
    let mut file = File::open(path).ok()?;
    // Check the same open inode that supplies the PCM, even if the path is replaced.
    let handle = std::path::PathBuf::from(format!("/proc/self/fd/{}", file.as_raw_fd()));
    let info = wav::Info::read(&handle)?;
    if !info.matches(frames, channels, rate) || !(1..=8).contains(&info.width) {
        return None;
    }
    let width = usize::from(info.width);
    let mut peaks = Peaks::new(frames, channels)?;
    let total = usize::try_from(frames)
        .ok()?
        .checked_mul(usize::from(channels))?;
    file.seek(SeekFrom::Start(info.data_offset)).ok()?;
    let mut bytes = [0; 4096 * 8];
    let mut floats = [0f32; 4096];
    while peaks.cells() < total {
        if cancelled.load(Ordering::Relaxed) {
            return None;
        }
        let n = (total - peaks.cells()).min(floats.len());
        let block = &mut bytes[..n * width];
        file.read_exact(block).ok()?;
        for (value, raw) in floats[..n].iter_mut().zip(block.chunks_exact(width)) {
            *value = wav::scaled_sample(raw, info.width, info.encoding) as f32 / 32768.;
        }
        if !peaks.push(&floats[..n]) {
            return None;
        }
    }
    peaks.finish()
}

pub fn window(path: &Path, frames: u32, channels: u16, rate: u32, request: crate::wave::Request) {
    let load = || -> Option<crate::wave::Detail> {
        let mut file = File::open(path).ok()?;
        let info = wav::Info::read(&std::path::PathBuf::from(format!(
            "/proc/self/fd/{}",
            file.as_raw_fd()
        )))?;
        if !info.matches(frames, channels, rate) || !(1..=8).contains(&info.width) {
            return None;
        }
        let stride = usize::from(channels) * usize::from(info.width);
        file.seek(SeekFrom::Start(
            info.data_offset
                .checked_add(u64::from(request.start) * stride as u64)?,
        ))
        .ok()?;
        let mut detail = crate::wave::Detail::for_request(&request, channels);
        let mut bytes = [0u8; 32768];
        let mut at = 0;
        while at < request.end - request.start {
            if std::time::Instant::now() > request.deadline {
                return None;
            }
            let n = ((request.end - request.start - at) as usize).min(bytes.len() / stride);
            let chunk = &mut bytes[..n * stride];
            file.read_exact(chunk).ok()?;
            detail.push(
                at,
                chunk
                    .chunks_exact(usize::from(info.width))
                    .map(|raw| wav::scaled_sample(raw, info.width, info.encoding) as f32 / 32768.),
            );
            at += n as u32;
        }
        Some(detail)
    };
    let _ = request.send.try_send(load().ok_or("wav_unavailable"));
}
